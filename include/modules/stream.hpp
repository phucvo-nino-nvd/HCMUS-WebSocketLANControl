#pragma once
#include <atomic>
#include <vector>

// Windows and Imaging includes
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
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

#include "common/iprocess.hpp"

class Server; // Forward declaration
class Stream : public IProcess {
    Server* m_server;
    std::atomic<bool> m_running;

    Gdiplus::GdiplusStartupInput webcam_start;
    ULONG_PTR webcam_token;

    IMFMediaSource* pSource;
    IMFSourceReader* pReader;
public:
    Stream(Server* server);
    ~Stream();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
private:
    void screenshot();
    void webcamshot();
private:
    HBITMAP BMPScreenshot(float scale=1.0f);
    bool ConvertBMPToJPEG(HBITMAP hBitmap, std::vector<uint8_t>& outBuffer);
private:
    bool ActivateWebcam();
    bool DeactivateWebcam();
    bool GetFrameSize(IMFMediaType* pType, UINT32& width, UINT32& height);
    bool ConvertRGB32toJPEG(const BYTE* rgbaData, int width, int height, std::vector<uint8_t>& outJpeg, int quality=80);
};