#include "modules/stream.hpp"
#include "core/session.hpp"
#include "core/pubsub.hpp"

#include <chrono>
#include <thread>

Stream::Stream()
    : m_screenRunning(false), m_webcamRunning(false), 
      pSource(nullptr), pReader(nullptr),
      m_device(nullptr), m_ctx(nullptr), m_dupl(nullptr), m_stagingTex(nullptr),
      m_screenWidth(0), m_screenHeight(0), m_dxgiInitialized(false),
      m_h264Encoder(nullptr), m_h264Width(0), m_h264Height(0), m_h264Fps(30),
      m_h264Bitrate(4000000), m_h264Timestamp(0), m_h264Initialized(false),
      webcam_token(0) {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    MFStartup(MF_VERSION);
}
Stream::~Stream() {
    stop(nullptr, "", {});
    CleanupH264();
    CleanupDXGI();
    MFShutdown();
    CoUninitialize();
}

void Stream::start(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) {
    if(m_screenRunning || m_webcamRunning) return;
    if (sub_action.empty()) return;
    
    if (sub_action == "screen") {
        m_forceNextKeyframe = true;
        // Check if screen is already running
        if (m_screenRunning) return;
        
        m_screenRunning = true;

        while (m_screenRunning) {
            if (PubSub::instance().subscriber_count("screen") == 0) {
                m_screenRunning = false;
                break;
            }
            screenshot();
        }
    }
    else if (sub_action == "webcam") {
        // Check if webcam is already running
        if (m_webcamRunning) return;
        
        Gdiplus::GdiplusStartup(&webcam_token, &webcam_start, NULL);
        if (!ActivateWebcam()) {
            PubSub::instance().publish("webcam", (uint8_t*)("Webcam activation failed"), 24, true);
            return;
        }
        
        m_webcamRunning = true;
        while (m_webcamRunning) {
            if (PubSub::instance().subscriber_count("webcam") == 0) {
                m_webcamRunning = false;
                break;
            }
            webcamshot();
        }
        
        DeactivateWebcam();
        Gdiplus::GdiplusShutdown(webcam_token);
        webcam_token = 0;
    }
}
void Stream::stop(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) {
    if (sub_action.empty()) {
        // Stop all streams
        m_screenRunning = false;
        m_webcamRunning = false;
    }
    else if (sub_action == "screen") {
        m_screenRunning = false;
    }
    else if (sub_action == "webcam") {
        m_webcamRunning = false;
    }
}
void Stream::run(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) {
    if (sub_action.empty()) return;

    if (sub_action == "screenshot") {
        screenshot();
    }
    else if (sub_action == "webcamshot") {
        Gdiplus::GdiplusStartup(&webcam_token, &webcam_start, NULL);
        if (!ActivateWebcam()) {
            PubSub::instance().publish("webcam", (uint8_t*)("Webcam activation failed"), 24, true);
            return;
        }
        webcamshot();
        DeactivateWebcam();
        Gdiplus::GdiplusShutdown(webcam_token);
        webcam_token = 0;
    }
}

// ------------------------ SCREENSHOT USING H264 -----------------------

void Stream::screenshot() {
    if (!m_dxgiInitialized && !InitializeDXGI()) {
        return;
    }
    std::vector<uint8_t> bgraData;
    UINT32 width, height, stride;
    
    if (!CaptureFrame(bgraData, width, height, stride)) {
        return;
    }
    
    // Initialize H264 encoder if needed
    if (!m_h264Initialized || m_h264Width != width || m_h264Height != height) {
        CleanupH264();
        if (!InitializeH264(width, height, 30, 4000000)) return;
    }
    
    std::vector<uint8_t> h264Data;
    if (!EncodeFrameH264(bgraData.data(), width, height, stride, h264Data, m_forceNextKeyframe)) return;
    if (m_forceNextKeyframe && !h264Data.empty()) {
        m_forceNextKeyframe = false;
    }
    
    if (!h264Data.empty()) {
        PubSub::instance().publish("screen", h264Data.data(), h264Data.size(), false);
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

// ------------------------ H264 ENCODER -----------------------

bool Stream::InitializeH264(UINT32 width, UINT32 height, UINT32 fps, UINT32 bitrate) {
    if (m_h264Initialized) return true;
    
    m_h264Width = width;
    m_h264Height = height;
    m_h264Fps = fps;
    m_h264Bitrate = bitrate;
    m_h264Timestamp = 0;
    
    // Find H264 encoder
    MFT_REGISTER_TYPE_INFO inputType = { MFMediaType_Video, MFVideoFormat_NV12 };
    MFT_REGISTER_TYPE_INFO outputType = { MFMediaType_Video, MFVideoFormat_H264 };
    
    IMFActivate** ppActivate = nullptr;
    UINT32 count = 0;
    
    // Try hardware encoder first
    HRESULT hr = MFTEnumEx(
        MFT_CATEGORY_VIDEO_ENCODER,
        MFT_ENUM_FLAG_HARDWARE | MFT_ENUM_FLAG_SORTANDFILTER,
        &inputType, &outputType,
        &ppActivate, &count
    );
    
    // Fallback to software
    if (FAILED(hr) || count == 0) {
        hr = MFTEnumEx(
            MFT_CATEGORY_VIDEO_ENCODER,
            MFT_ENUM_FLAG_SYNCMFT | MFT_ENUM_FLAG_ASYNCMFT | MFT_ENUM_FLAG_SORTANDFILTER,
            &inputType, &outputType,
            &ppActivate, &count
        );
    }
    
    if (FAILED(hr) || count == 0) {
        return false;
    }
    
    hr = ppActivate[0]->ActivateObject(IID_PPV_ARGS(&m_h264Encoder));
    for (UINT32 i = 0; i < count; i++) ppActivate[i]->Release();
    CoTaskMemFree(ppActivate);
    
    if (FAILED(hr)) return false;
    
    // Unlock async MFT if needed
    IMFAttributes* pAttributes = nullptr;
    UINT32 isAsync = 0;
    if (SUCCEEDED(m_h264Encoder->GetAttributes(&pAttributes))) {
        pAttributes->GetUINT32(MF_TRANSFORM_ASYNC, &isAsync);
        if (isAsync) {
            pAttributes->SetUINT32(MF_TRANSFORM_ASYNC_UNLOCK, TRUE);
        }
        pAttributes->Release();
    }
    
    // Set output type (H264)
    IMFMediaType* pOutputType = nullptr;
    MFCreateMediaType(&pOutputType);
    pOutputType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    pOutputType->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
    pOutputType->SetUINT32(MF_MT_AVG_BITRATE, bitrate);
    MFSetAttributeSize(pOutputType, MF_MT_FRAME_SIZE, width, height);
    MFSetAttributeRatio(pOutputType, MF_MT_FRAME_RATE, fps, 1);
    MFSetAttributeRatio(pOutputType, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    pOutputType->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    pOutputType->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_Base);
    
    hr = m_h264Encoder->SetOutputType(0, pOutputType, 0);
    pOutputType->Release();
    if (FAILED(hr)) {
        CleanupH264();
        return false;
    }
    
    // Set input type - enumerate available types
    IMFMediaType* pInputType = nullptr;
    bool inputTypeSet = false;
    
    for (DWORD i = 0; ; i++) {
        hr = m_h264Encoder->GetInputAvailableType(0, i, &pInputType);
        if (hr == MF_E_NO_MORE_TYPES || FAILED(hr)) break;
        
        GUID subtype;
        pInputType->GetGUID(MF_MT_SUBTYPE, &subtype);
        
        if (subtype == MFVideoFormat_NV12 || subtype == MFVideoFormat_IYUV || 
            subtype == MFVideoFormat_YV12 || subtype == MFVideoFormat_YUY2) {
            MFSetAttributeSize(pInputType, MF_MT_FRAME_SIZE, width, height);
            MFSetAttributeRatio(pInputType, MF_MT_FRAME_RATE, fps, 1);
            MFSetAttributeRatio(pInputType, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
            pInputType->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
            
            hr = m_h264Encoder->SetInputType(0, pInputType, 0);
            if (SUCCEEDED(hr)) {
                inputTypeSet = true;
                pInputType->Release();
                break;
            }
        }
        pInputType->Release();
    }
    
    if (!inputTypeSet) {
        CleanupH264();
        return false;
    }
    
    // Enable low latency mode
    ICodecAPI* pCodecAPI = nullptr;
    GUID IID_ICodecAPI_local = {0x901db4c7, 0x31ce, 0x41a2, {0x85, 0xdc, 0x8f, 0xa0, 0xbf, 0x41, 0xb8, 0xda}};
    if (SUCCEEDED(m_h264Encoder->QueryInterface(IID_ICodecAPI_local, (void**)&pCodecAPI))) {
        VARIANT var;
        var.vt = VT_BOOL;
        var.boolVal = VARIANT_TRUE;
        pCodecAPI->SetValue(&CODECAPI_AVLowLatencyMode, &var);
        var.vt = VT_UI4;
        var.ulVal = 60; 
        pCodecAPI->SetValue(&CODECAPI_AVEncMPVGOPSize, &var);

        pCodecAPI->Release();
    }
    
    // Start encoder
    m_h264Encoder->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
    m_h264Encoder->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
    
    m_h264Initialized = true;
    return true;
}
void Stream::CleanupH264() {
    if (m_h264Encoder) {
        m_h264Encoder->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0);
        m_h264Encoder->ProcessMessage(MFT_MESSAGE_COMMAND_DRAIN, 0);
        m_h264Encoder->Release();
        m_h264Encoder = nullptr;
    }
    m_h264Initialized = false;
    m_h264Timestamp = 0;
}
void Stream::ConvertBGRAtoNV12(const uint8_t* bgra, UINT32 width, UINT32 height, UINT32 stride,
                               std::vector<uint8_t>& nv12) {
    UINT32 ySize = width * height;
    UINT32 uvSize = ySize / 2;
    nv12.resize(ySize + uvSize);
    
    uint8_t* yPlane = nv12.data();
    uint8_t* uvPlane = nv12.data() + ySize;
    
    for (UINT32 y = 0; y < height; y++) {
        for (UINT32 x = 0; x < width; x++) {
            UINT32 bgraIdx = y * stride + x * 4;
            uint8_t b = bgra[bgraIdx + 0];
            uint8_t g = bgra[bgraIdx + 1];
            uint8_t r = bgra[bgraIdx + 2];
            
            // RGB to Y (BT.601)
            int Y = ((66 * r + 129 * g + 25 * b + 128) >> 8) + 16;
            yPlane[y * width + x] = (uint8_t)std::max(0, std::min(255, Y));
            
            // UV subsampled 2x2
            if ((x % 2 == 0) && (y % 2 == 0)) {
                int U = ((-38 * r - 74 * g + 112 * b + 128) >> 8) + 128;
                int V = ((112 * r - 94 * g - 18 * b + 128) >> 8) + 128;
                
                UINT32 uvIdx = (y / 2) * width + x;
                uvPlane[uvIdx + 0] = (uint8_t)std::max(0, std::min(255, U));
                uvPlane[uvIdx + 1] = (uint8_t)std::max(0, std::min(255, V));
            }
        }
    }
}
bool Stream::EncodeFrameH264(const uint8_t* bgraData, UINT32 width, UINT32 height, UINT32 stride,
                             std::vector<uint8_t>& h264Data, bool forceKeyframe) {
    h264Data.clear();
    
    if (!m_h264Encoder) return false;

    if (forceKeyframe) {
        ICodecAPI* pCodecAPI = nullptr;
        // GUID ICodecAPI chuẩn
        GUID IID_ICodecAPI_local = {0x901db4c7, 0x31ce, 0x41a2, {0x85, 0xdc, 0x8f, 0xa0, 0xbf, 0x41, 0xb8, 0xda}};
        
        if (SUCCEEDED(m_h264Encoder->QueryInterface(IID_ICodecAPI_local, (void**)&pCodecAPI))) {
            VARIANT var;
            VariantInit(&var);
            var.vt = VT_UI4;
            var.ulVal = 1; // 1 = Force Key Frame
            pCodecAPI->SetValue(&CODECAPI_AVEncVideoForceKeyFrame, &var);
            pCodecAPI->Release();
        }
    }
    
    // Convert to NV12
    std::vector<uint8_t> nv12Data;
    ConvertBGRAtoNV12(bgraData, width, height, stride, nv12Data);
    
    // Create input sample
    IMFSample* pInputSample = nullptr;
    IMFMediaBuffer* pInputBuffer = nullptr;
    
    UINT32 bufferSize = (UINT32)nv12Data.size();
    HRESULT hr = MFCreateMemoryBuffer(bufferSize, &pInputBuffer);
    if (FAILED(hr)) return false;
    
    BYTE* pData = nullptr;
    pInputBuffer->Lock(&pData, nullptr, nullptr);
    memcpy(pData, nv12Data.data(), bufferSize);
    pInputBuffer->Unlock();
    pInputBuffer->SetCurrentLength(bufferSize);
    
    MFCreateSample(&pInputSample);
    pInputSample->AddBuffer(pInputBuffer);
    
    LONGLONG duration = 10000000 / m_h264Fps;
    pInputSample->SetSampleTime(m_h264Timestamp);
    pInputSample->SetSampleDuration(duration);
    m_h264Timestamp += duration;
    
    hr = m_h264Encoder->ProcessInput(0, pInputSample, 0);
    pInputSample->Release();
    pInputBuffer->Release();
    
    if (FAILED(hr)) return false;
    
    // Get output
    MFT_OUTPUT_DATA_BUFFER outputBuffer = {};
    MFT_OUTPUT_STREAM_INFO streamInfo;
    m_h264Encoder->GetOutputStreamInfo(0, &streamInfo);
    
    IMFSample* pOutputSample = nullptr;
    IMFMediaBuffer* pOutputBuffer = nullptr;
    
    if (!(streamInfo.dwFlags & MFT_OUTPUT_STREAM_PROVIDES_SAMPLES)) {
        MFCreateSample(&pOutputSample);
        MFCreateMemoryBuffer(streamInfo.cbSize ? streamInfo.cbSize : 1024 * 1024, &pOutputBuffer);
        pOutputSample->AddBuffer(pOutputBuffer);
        outputBuffer.pSample = pOutputSample;
    }
    
    DWORD status = 0;
    hr = m_h264Encoder->ProcessOutput(0, 1, &outputBuffer, &status);
    
    if (SUCCEEDED(hr) && outputBuffer.pSample) {
        IMFMediaBuffer* pBuffer = nullptr;
        outputBuffer.pSample->ConvertToContiguousBuffer(&pBuffer);
        
        BYTE* pOutData = nullptr;
        DWORD outLen = 0;
        pBuffer->Lock(&pOutData, nullptr, &outLen);
        h264Data.assign(pOutData, pOutData + outLen);
        pBuffer->Unlock();
        pBuffer->Release();
    }
    
    if (pOutputSample) pOutputSample->Release();
    if (pOutputBuffer) pOutputBuffer->Release();
    
    return !h264Data.empty();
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

            // Initialize H264 encoder if needed
            if (!m_h264Initialized || m_h264Width != width || m_h264Height != height) {
                CleanupH264();
                if (!InitializeH264(width, height, 30, 4000000)) {
                    pBuffer->Unlock();
                    pBuffer->Release();
                    pSample->Release();
                    break;
                }
            }

            // Convert RGB32 to BGRA (swap R and B) - RGB32 is actually BGRA in Media Foundation
            UINT32 stride = width * 4;
            std::vector<uint8_t> h264Data;
            if (EncodeFrameH264(pData, width, height, stride, h264Data) && !h264Data.empty()) {
                PubSub::instance().publish("webcam", h264Data.data(), h264Data.size(), false);
            }

            pBuffer->Unlock();
            pBuffer->Release();
            pSample->Release();
            break;
        }

    } while (false);
}
bool Stream::ActivateWebcam() {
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