#pragma once
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <cstdint>
#include <wtsapi32.h>
#pragma comment(lib, "wtsapi32.lib")

#include "common/iprocess.hpp"

class Session; // Forward declaration
class MKControl : public IProcess {
public:
    enum EVENT_TYPE : uint8_t {
        MOUSE_MOVE = 1,
        MOUSE_DOWN = 2,
        MOUSE_UP   = 3,
        MOUSE_WHEEL= 4,
        KEY_DOWN   = 5,
        KEY_UP     = 6
    };
    enum MOUSE_BUTTON : uint8_t {
        LEFT   = 1,
        RIGHT  = 2,
        MIDDLE = 3
    };
private:
    Session* m_session;
    HWND m_targetWindow{nullptr};
    std::string m_targetFilePath;

    HWINSTA hWinSta{nullptr};
    HDESK hDesk{nullptr};
    static bool is_attached;
public:
    MKControl(Session* session);
    ~MKControl();
    
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;

    // Public for binary input handling
    void HandleInputEvent(const uint8_t* data, size_t size);

    void HandleMouseEvent(const uint8_t* data, size_t size);
    void HandleKeyboardEvent(const uint8_t* data, size_t size);
    
private:
    bool AttachToInputDesktop();
    void DetachFromInputDesktop();
    
    // Window focus by filepath
    HWND FindWindowByFilePath(const std::string& filePath);
    bool FocusWindowByFilePath(const std::string& filePath);
};
