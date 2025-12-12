#include "modules/stream.hpp"
#include "core/server.hpp"
#include <algorithm>

Stream::Stream(Server* server) 
    : m_server(server), m_running(false), pSource(nullptr), pReader(nullptr),
      m_device(nullptr), m_ctx(nullptr), m_dupl(nullptr), m_stagingTex(nullptr),
      m_screenWidth(0), m_screenHeight(0), m_dxgiInitialized(false), webcam_token(0) {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
}
Stream::~Stream() {
    stop("", {});
    CleanupDXGI();
    CoUninitialize();
}

void Stream::start(const std::string& sub_action, const std::vector<std::string>& args) {
    if (sub_action.empty()) return;
    
    if (sub_action == "webcam") {
        Gdiplus::GdiplusStartup(&webcam_token, &webcam_start, NULL);
        if (!ActivateWebcam()) {
            m_server->send_text((uint8_t*)("Webcam activation failed"), 24);
            return;
        }
    }
    
    m_running = true;
    while (m_running) {
        if (sub_action == "screen")   screenshot();
        else                          webcamshot();
    }
    
    if (sub_action == "webcam") {
        DeactivateWebcam();
        Gdiplus::GdiplusShutdown(webcam_token);
        webcam_token = 0;
    }
}

void Stream::stop(const std::string& sub_action, const std::vector<std::string>& args) {
    m_running = false;
}

void Stream::run(const std::string& sub_action, const std::vector<std::string>& args) {
    if (sub_action.empty()) return;

    if (sub_action == "screenshot") {
        screenshot();
    }
    else if (sub_action == "webcamshot") {
        Gdiplus::GdiplusStartup(&webcam_token, &webcam_start, NULL);
        if (!ActivateWebcam()) {
            m_server->send_text((uint8_t*)("Webcam activation failed"), 24);
            return;
        }
        webcamshot();
        DeactivateWebcam();
        Gdiplus::GdiplusShutdown(webcam_token);
        webcam_token = 0;
    }
}


// ------------------------ SCREENSHOT USING DXGI -----------------------

void Stream::screenshot() {
    if (!m_dxgiInitialized && !InitializeDXGI()) {
        return;
    }
    
    std::vector<uint8_t> bgraData;
    UINT32 width, height, stride;
    
    if (!CaptureFrame(bgraData, width, height, stride)) {
        return;
    }
    
    std::vector<uint8_t> jpegData;
    if (!ConvertBGRAtoJPEG(bgraData.data(), width, height, stride, jpegData, 80)) {
        return;
    }
    
    if (m_server) {
        m_server->send_binary(jpegData.data(), jpegData.size());
    }
}

bool Stream::InitializeDXGI() {
    if (m_dxgiInitialized) return true;
    
    IDXGIDevice* dxgiDevice = nullptr;
    IDXGIAdapter* adapter = nullptr;
    IDXGIOutput* output = nullptr;
    IDXGIOutput1* output1 = nullptr;
    
    // Create D3D11 device
    D3D_FEATURE_LEVEL fl;
    HRESULT hr = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        nullptr, 0, D3D11_SDK_VERSION,
        &m_device, &fl, &m_ctx
    );
    if (FAILED(hr)) return false;
    
    // Get DXGI adapter and output
    hr = m_device->QueryInterface(IID_PPV_ARGS(&dxgiDevice));
    if (FAILED(hr)) { CleanupDXGI(); return false; }
    
    hr = dxgiDevice->GetAdapter(&adapter);
    dxgiDevice->Release();
    if (FAILED(hr)) { CleanupDXGI(); return false; }
    
    hr = adapter->EnumOutputs(0, &output);
    adapter->Release();
    if (FAILED(hr)) { CleanupDXGI(); return false; }
    
    hr = output->QueryInterface(IID_PPV_ARGS(&output1));
    output->Release();
    if (FAILED(hr)) { CleanupDXGI(); return false; }
    
    // Create desktop duplication
    hr = output1->DuplicateOutput(m_device, &m_dupl);
    output1->Release();
    if (FAILED(hr)) { CleanupDXGI(); return false; }
    
    // Get initial frame to determine screen size
    std::vector<uint8_t> tempFrame;
    UINT32 stride;
    if (!CaptureFrame(tempFrame, m_screenWidth, m_screenHeight, stride)) {
        // Try again after forcing screen update
        POINT pt;
        GetCursorPos(&pt);
        SetCursorPos(pt.x + 1, pt.y);
        SetCursorPos(pt.x, pt.y);
        Sleep(100);
        
        if (!CaptureFrame(tempFrame, m_screenWidth, m_screenHeight, stride)) {
            CleanupDXGI();
            return false;
        }
    }
    
    m_dxgiInitialized = true;
    return true;
}
void Stream::CleanupDXGI() {
    if (m_stagingTex) { m_stagingTex->Release(); m_stagingTex = nullptr; }
    if (m_dupl) { m_dupl->Release(); m_dupl = nullptr; }
    if (m_ctx) { m_ctx->Release(); m_ctx = nullptr; }
    if (m_device) { m_device->Release(); m_device = nullptr; }
    
    m_dxgiInitialized = false;
    m_screenWidth = m_screenHeight = 0;
}
bool Stream::CaptureFrame(std::vector<uint8_t>& bgraData, UINT32& width, UINT32& height, UINT32& stride) {
    if (!m_dupl) return false;
    
    IDXGIResource* desktopRes = nullptr;
    ID3D11Texture2D* acquiredTex = nullptr;
    DXGI_OUTDUPL_FRAME_INFO frameInfo = {};
    
    // Force screen update (move cursor slightly)
    POINT pt;
    GetCursorPos(&pt);
    SetCursorPos(pt.x + 1, pt.y);
    SetCursorPos(pt.x, pt.y);
    
    HRESULT hr = m_dupl->AcquireNextFrame(100, &frameInfo, &desktopRes);
    if (FAILED(hr)) return false;
    
    hr = desktopRes->QueryInterface(IID_PPV_ARGS(&acquiredTex));
    if (FAILED(hr)) {
        m_dupl->ReleaseFrame();
        desktopRes->Release();
        return false;
    }
    
    D3D11_TEXTURE2D_DESC desc;
    acquiredTex->GetDesc(&desc);
    width = desc.Width;
    height = desc.Height;
    
    // Create staging texture if needed (or recreate if size changed)
    if (!m_stagingTex || m_screenWidth != width || m_screenHeight != height) {
        if (m_stagingTex) m_stagingTex->Release();
        
        D3D11_TEXTURE2D_DESC stagingDesc = desc;
        stagingDesc.Usage = D3D11_USAGE_STAGING;
        stagingDesc.BindFlags = 0;
        stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        stagingDesc.MiscFlags = 0;
        m_device->CreateTexture2D(&stagingDesc, nullptr, &m_stagingTex);
    }
    
    m_ctx->CopyResource(m_stagingTex, acquiredTex);
    
    D3D11_MAPPED_SUBRESOURCE mapped;
    hr = m_ctx->Map(m_stagingTex, 0, D3D11_MAP_READ, 0, &mapped);
    if (SUCCEEDED(hr)) {
        stride = mapped.RowPitch;
        bgraData.resize(height * stride);
        memcpy(bgraData.data(), mapped.pData, height * stride);
        m_ctx->Unmap(m_stagingTex, 0);
    }
    
    m_dupl->ReleaseFrame();
    acquiredTex->Release();
    desktopRes->Release();
    
    return SUCCEEDED(hr);
}
bool Stream::ConvertBGRAtoJPEG(const uint8_t* bgraData, UINT32 width, UINT32 height, UINT32 stride,
                                std::vector<uint8_t>& jpegData, int quality) {
    IWICImagingFactory* factory = nullptr;
    IWICBitmap* bitmap = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    IWICStream* stream = nullptr;
    IPropertyBag2* props = nullptr;
    
    HRESULT hr = CoCreateInstance(
        CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory)
    );
    if (FAILED(hr)) return false;
    
    // Create bitmap from BGRA data
    hr = factory->CreateBitmapFromMemory(
        width, height,
        GUID_WICPixelFormat32bppBGRA,
        stride,
        height * stride,
        (BYTE*)bgraData,
        &bitmap
    );
    if (FAILED(hr)) { factory->Release(); return false; }
    
    // Create stream
    hr = factory->CreateStream(&stream);
    if (FAILED(hr)) { bitmap->Release(); factory->Release(); return false; }
    
    // Initialize stream with memory
    jpegData.resize(width * height * 4); // Pre-allocate
    hr = stream->InitializeFromMemory(jpegData.data(), (DWORD)jpegData.size());
    if (FAILED(hr)) { stream->Release(); bitmap->Release(); factory->Release(); return false; }
    
    // Create JPEG encoder
    hr = factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &encoder);
    if (FAILED(hr)) { stream->Release(); bitmap->Release(); factory->Release(); return false; }
    
    hr = encoder->Initialize(stream, WICBitmapEncoderNoCache);
    if (FAILED(hr)) { encoder->Release(); stream->Release(); bitmap->Release(); factory->Release(); return false; }
    
    hr = encoder->CreateNewFrame(&frame, &props);
    if (FAILED(hr)) { encoder->Release(); stream->Release(); bitmap->Release(); factory->Release(); return false; }
    
    // Set JPEG quality
    PROPBAG2 option = {};
    option.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
    VARIANT varValue;
    VariantInit(&varValue);
    varValue.vt = VT_R4;
    varValue.fltVal = quality / 100.0f;
    props->Write(1, &option, &varValue);
    
    hr = frame->Initialize(props);
    if (FAILED(hr)) { props->Release(); frame->Release(); encoder->Release(); stream->Release(); bitmap->Release(); factory->Release(); return false; }
    
    hr = frame->SetSize(width, height);
    if (FAILED(hr)) { props->Release(); frame->Release(); encoder->Release(); stream->Release(); bitmap->Release(); factory->Release(); return false; }
    
    WICPixelFormatGUID pixelFormat = GUID_WICPixelFormat24bppBGR;
    hr = frame->SetPixelFormat(&pixelFormat);
    if (FAILED(hr)) { props->Release(); frame->Release(); encoder->Release(); stream->Release(); bitmap->Release(); factory->Release(); return false; }
    
    hr = frame->WriteSource(bitmap, nullptr);
    if (FAILED(hr)) { props->Release(); frame->Release(); encoder->Release(); stream->Release(); bitmap->Release(); factory->Release(); return false; }
    
    hr = frame->Commit();
    hr = encoder->Commit();
    
    // Get actual JPEG size
    ULARGE_INTEGER pos;
    LARGE_INTEGER zero = {};
    stream->Seek(zero, STREAM_SEEK_CUR, &pos);
    jpegData.resize((size_t)pos.QuadPart);
    
    props->Release();
    frame->Release();
    encoder->Release();
    stream->Release();
    bitmap->Release();
    factory->Release();
    
    return true;
}


// ------------------------ WEBCAM CAPTURE -----------------------

void Stream::webcamshot() {
    do {
        // Request RGB32
        IMFMediaType* pRGB = nullptr;
        MFCreateMediaType(&pRGB);
        pRGB->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        pRGB->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
        pReader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, pRGB);
        pRGB->Release();

        // Get frame size
        IMFMediaType* pOut = nullptr;
        pReader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, &pOut);

        UINT32 width = 0, height = 0;
        GetFrameSize(pOut, width, height);
        pOut->Release();

        // Read frame
        IMFSample* pSample = nullptr;
        DWORD idx, flags;
        LONGLONG ts;

        while (true) {
            HRESULT hr = pReader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM,
                                    0, &idx, &flags, &ts, &pSample);
            if (FAILED(hr)) break;
            if (!pSample) continue;

            IMFMediaBuffer* pBuffer = nullptr;
            pSample->ConvertToContiguousBuffer(&pBuffer);

            BYTE* pData = nullptr;
            DWORD maxLen, curLen;
            pBuffer->Lock(&pData, &maxLen, &curLen);

            std::vector<uint8_t> outBuffer;
            if (ConvertRGB32toJPEG(pData, width, height, outBuffer, 80)) 
                m_server->send_binary(outBuffer.data(), outBuffer.size());

            pBuffer->Unlock();
            pBuffer->Release();
            pSample->Release();
            break;
        }

    } while (false);
}
bool Stream::ActivateWebcam() {
    MFStartup(MF_VERSION);

    IMFAttributes* pEnumAttr = nullptr;
    IMFActivate** ppDevices = nullptr;
    UINT32 count = 0;
    
    // Enumerate devices
    MFCreateAttributes(&pEnumAttr, 1);
    pEnumAttr->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,
                    MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID);
    HRESULT hr = MFEnumDeviceSources(pEnumAttr, &ppDevices, &count);
    if (FAILED(hr) || count == 0) {
        return false;
    }
    hr = ppDevices[0]->ActivateObject(IID_PPV_ARGS(&pSource));
    
    // Create SourceReader
    IMFAttributes* pReaderAttr = nullptr;
    MFCreateAttributes(&pReaderAttr, 1);
    pReaderAttr->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);

    hr = MFCreateSourceReaderFromMediaSource(pSource, pReaderAttr, &pReader);
    pReaderAttr->Release();

    return SUCCEEDED(hr);
}
bool Stream::DeactivateWebcam() {
    if (pReader) {
        pReader->Release();
        pReader = nullptr;
    }
    if (pSource) {
        pSource->Shutdown();
        pSource->Release();
        pSource = nullptr;
    }

    MFShutdown();
    return true;
}
bool Stream::GetFrameSize(IMFMediaType* pType, UINT32& width, UINT32& height) {
    if (!pType) return false;
    UINT32 w = 0, h = 0;
    MFGetAttributeSize(pType, MF_MT_FRAME_SIZE, &w, &h);
    width = w;
    height = h;
    return true;
}
bool Stream::ConvertRGB32toJPEG(const BYTE* rgbaData, int width, int height, std::vector<uint8_t>& outJpeg, int quality) {
    // Create GDI+ Bitmap from raw RGBA data
    Gdiplus::Bitmap bmp(width, height, width * 4, PixelFormat32bppRGB, (BYTE*)rgbaData);

    // Get JPEG encoder CLSID
    CLSID clsidEncoder;
    UINT num = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    if (size == 0) return false;

    Gdiplus::ImageCodecInfo* pInfo = (Gdiplus::ImageCodecInfo*)malloc(size);
    if (!pInfo) return false;

    GetImageEncoders(num, size, pInfo);

    bool found = false;
    for (UINT i = 0; i < num; i++) {
        if (wcscmp(pInfo[i].MimeType, L"image/jpeg") == 0) {
            clsidEncoder = pInfo[i].Clsid;
            found = true;
            break;
        }
    }
    free(pInfo);
    if (!found) return false;

    // Set JPEG quality
    Gdiplus::EncoderParameters encoderParams;
    encoderParams.Count = 1;
    encoderParams.Parameter[0].Guid = Gdiplus::EncoderQuality;
    encoderParams.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong;
    encoderParams.Parameter[0].NumberOfValues = 1;
    ULONG qualityParam = quality;
    encoderParams.Parameter[0].Value = &qualityParam;

    // Save to IStream
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(NULL, TRUE, &stream))) {
        return false;
    }

    if (bmp.Save(stream, &clsidEncoder, &encoderParams) != Gdiplus::Ok) {
        stream->Release();
        return false;
    }

    // Get data from IStream
    STATSTG stats;
    if (FAILED(stream->Stat(&stats, STATFLAG_NONAME))) {
        stream->Release();
        return false;
    }

    ULONG jpegSize = stats.cbSize.LowPart;
    outJpeg.resize(jpegSize);

    LARGE_INTEGER liZero = {};
    stream->Seek(liZero, STREAM_SEEK_SET, NULL);

    ULONG read = 0;
    if (FAILED(stream->Read(outJpeg.data(), jpegSize, &read)) || read != jpegSize) {
        stream->Release();
        return false;
    }

    stream->Release();
    return true;
}