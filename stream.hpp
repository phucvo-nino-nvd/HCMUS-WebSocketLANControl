#pragma once    
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <atomic>
#include <vector>

// Windows and Imaging includes
#include <windows.h>
#include <wincodec.h>
#include <vector>
#include <iostream>
#pragma comment(lib, "windowscodecs.lib")

// Media Foundation includes
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <gdiplus.h>
#include <cstdio>
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mf.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "uuid.lib")

class Stream {
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
    std::atomic<bool> m_running;

    Gdiplus::GdiplusStartupInput webcam_start;
    ULONG_PTR webcam_token;

    IMFMediaSource* pSource = nullptr;
    IMFSourceReader* pReader = nullptr;
public:
    Stream(std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> ws) : m_ws(ws), m_running(true) {
        CoInitializeEx(NULL, COINIT_MULTITHREADED);
    }
    ~Stream() { 
        stream_stop(); 
        CoUninitialize();
    }
public:
    void send(uint8_t* data, size_t size) {
        m_ws->binary(true);
        m_ws->write(boost::asio::buffer(data, size));
    }
    void screenshot() { 
        std::vector<uint8_t> buffer(4096);
        HBITMAP hBitmap = BMPScreenshot();
        ConvertBMPToJPEG(hBitmap, buffer);

        send(buffer.data(), buffer.size());
        DeleteObject(hBitmap);
    }
    void webcamshot() {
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
                    send(outBuffer.data(), outBuffer.size());

                pBuffer->Unlock();
                pBuffer->Release();
                pSample->Release();
                break;
            }

        } while (false);
    }

    void stream_start(bool is_screen) {
        Gdiplus::GdiplusStartup(&webcam_token, &webcam_start, NULL);
        if (!is_screen) {
            if (!ActivateWebcam()) return;
        }
        while (m_running) {
            if (is_screen) screenshot();
            else webcamshot();
        }    
        m_running = true;  
        Gdiplus::GdiplusShutdown(webcam_token);
        if (!is_screen) DeactivateWebcam();
    }
    void stream_stop() { m_running = false; }
private:
    HBITMAP BMPScreenshot(float scale=1.0f) {
        HDC hScreenDC = GetDC(NULL);
        HDC hMemDC = CreateCompatibleDC(hScreenDC);

        int fullW = GetDeviceCaps(hScreenDC, DESKTOPHORZRES);
        int fullH = GetDeviceCaps(hScreenDC, DESKTOPVERTRES);

        int w = static_cast<int>(fullW * scale);
        int h = static_cast<int>(fullH * scale);

        HBITMAP hBitmap = CreateCompatibleBitmap(hScreenDC, w, h);
        HBITMAP hOldBitmap = (HBITMAP)SelectObject(hMemDC, hBitmap);

        if (scale != 1.0f) {
            SetStretchBltMode(hMemDC, HALFTONE);
            StretchBlt(hMemDC, 0, 0, w, h, hScreenDC, 0, 0, fullW, fullH, SRCCOPY);
        }
        else BitBlt(hMemDC, 0, 0, w, h, hScreenDC, 0, 0, SRCCOPY);

        SelectObject(hMemDC, hOldBitmap);
        DeleteDC(hMemDC);
        ReleaseDC(NULL, hScreenDC);

        return hBitmap;
    }
    bool ConvertBMPToJPEG(HBITMAP hBitmap, std::vector<uint8_t>& outBuffer) {
        IWICImagingFactory* factory = nullptr;
        IWICBitmapEncoder* encoder = nullptr;
        IWICBitmapFrameEncode* frame = nullptr;
        IStream* stream = nullptr;
        IWICFormatConverter* converter = nullptr;

        // Create WIC factory
        HRESULT hr = CoCreateInstance(
            CLSID_WICImagingFactory, NULL,
            CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&factory)
        );
        if (FAILED(hr)) return false;

        // Create stream memory
        hr = CreateStreamOnHGlobal(NULL, TRUE, &stream);
        if (FAILED(hr)) return false;

        // PNG encoder
        hr = factory->CreateEncoder(GUID_ContainerFormatJpeg, NULL, &encoder);
        if (FAILED(hr)) return false;

        hr = encoder->Initialize(stream, WICBitmapEncoderNoCache);
        if (FAILED(hr)) return false;

        // Convert HBITMAP to WIC bitmap
        IWICBitmap* wicBitmap = nullptr;
        hr = factory->CreateBitmapFromHBITMAP(
            hBitmap, NULL, WICBitmapIgnoreAlpha, &wicBitmap
        );
        if (FAILED(hr)) return false;

        // Frame PNG
        hr = encoder->CreateNewFrame(&frame, NULL);
        if (FAILED(hr)) return false;

        hr = frame->Initialize(NULL);
        if (FAILED(hr)) return false;

        UINT w, h;
        wicBitmap->GetSize(&w, &h);

        frame->SetSize(w, h);
        WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
        frame->SetPixelFormat(&format);

        hr = frame->WriteSource(wicBitmap, NULL);
        if (FAILED(hr)) return false;

        frame->Commit();
        encoder->Commit();

        // Get data from stream
        HGLOBAL hGlobal = NULL;
        GetHGlobalFromStream(stream, &hGlobal);

        SIZE_T sizePNG = GlobalSize(hGlobal);
        void* data = GlobalLock(hGlobal);

        outBuffer.resize(sizePNG);
        memcpy(outBuffer.data(), data, sizePNG);

        GlobalUnlock(hGlobal);

        // Cleanup
        if (wicBitmap) wicBitmap->Release();
        if (frame) frame->Release();
        if (encoder) encoder->Release();
        if (factory) factory->Release();
        if (stream) stream->Release();

        return true;
    }
private:
    bool ActivateWebcam() {
        // Initialize Media Foundation
        CoInitializeEx(NULL, COINIT_MULTITHREADED);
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
            send((uint8_t*)("No webcam found"), 15);
            return false;
        }
        hr = ppDevices[0]->ActivateObject(IID_PPV_ARGS(&pSource));
        
        // Create SourceReader
            IMFAttributes* pReaderAttr = nullptr;
            MFCreateAttributes(&pReaderAttr, 1);
            pReaderAttr->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);

            hr = MFCreateSourceReaderFromMediaSource(pSource, pReaderAttr, &pReader);
            pReaderAttr->Release();

            if (FAILED(hr)) printf("Cannot create SourceReader!\n");

        return SUCCEEDED(hr);
    }
    bool DeactivateWebcam() {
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
        CoUninitialize();

        return true;
    }
    bool GetFrameSize(IMFMediaType* pType, UINT32& width, UINT32& height) {
        if (!pType) return false;
        UINT32 w = 0, h = 0;
        MFGetAttributeSize(pType, MF_MT_FRAME_SIZE, &w, &h);
        width = w;
        height = h;
        return true;
    }
    bool ConvertRGB32toJPEG(const BYTE* rgbaData, int width, int height, std::vector<uint8_t>& outJpeg, int quality = 80) {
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
};