#pragma once
#include <atomic>
#include <vector>

// Windows and Imaging includes
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <windows.h>
#include <wincodec.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <mftransform.h>
#include <strmif.h>
#include <codecapi.h>
#include <vector>
#include <iostream>
#include <memory>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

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

#include "common/iprocess.hpp"

class Session; // Forward declaration
class Stream : public IProcess {
    std::atomic<bool> m_screenRunning;
    std::atomic<bool> m_webcamRunning;
    
    // DXGI Screen Capture
    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_ctx = nullptr;
    IDXGIOutputDuplication* m_dupl = nullptr;
    ID3D11Texture2D* m_stagingTex = nullptr;
    UINT32 m_screenWidth = 0;
    UINT32 m_screenHeight = 0;

    bool m_dxgiInitialized = false;
    
    // H264 Encoder
    IMFTransform* m_h264Encoder = nullptr;
    UINT32 m_h264Width = 0;
    UINT32 m_h264Height = 0;
    UINT32 m_h264Fps = 30;
    UINT32 m_h264Bitrate = 4000000;
    LONGLONG m_h264Timestamp = 0;
    bool m_h264Initialized = false;
    std::atomic<bool> m_forceNextKeyframe = true;


    // Webcam
    Gdiplus::GdiplusStartupInput webcam_start;
    ULONG_PTR webcam_token;
    IMFMediaSource* pSource;
    IMFSourceReader* pReader;

public:
    Stream();
    ~Stream();
public:
    void start(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;

private:
    void screenshot();           
    void webcamshot();

private:
    // DXGI helpers
    bool InitializeDXGI();
    void CleanupDXGI();
    bool CaptureFrame(std::vector<uint8_t>& bgraData, UINT32& width, UINT32& height, UINT32& stride);
    bool ConvertBGRAtoJPEG(const uint8_t* bgraData, UINT32 width, UINT32 height, UINT32 stride,
                           std::vector<uint8_t>& jpegData, int quality);

private:
    // H264 encoder helpers
    bool InitializeH264(UINT32 width, UINT32 height, UINT32 fps = 30, UINT32 bitrate = 4000000);
    void CleanupH264();
    bool EncodeFrameH264(const uint8_t* bgraData, UINT32 width, UINT32 height, UINT32 stride, std::vector<uint8_t>& h264Data, bool forceKeyframe = false);
    void ConvertBGRAtoNV12(const uint8_t* bgra, UINT32 width, UINT32 height, UINT32 stride,
                           std::vector<uint8_t>& nv12);

private:
    // Webcam helpers
    bool ActivateWebcam();
    bool DeactivateWebcam();
    bool GetFrameSize(IMFMediaType* pType, UINT32& width, UINT32& height);
    bool ConvertRGB32toJPEG(const BYTE* rgbaData, int width, int height, std::vector<uint8_t>& outJpeg, int quality=80);
};