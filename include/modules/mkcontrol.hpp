#pragma once
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <cstdint>

#include "common/iprocess.hpp"

class Server; // Forward declaration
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
    Server* m_server;
    HWND m_targetWindow{nullptr};
    std::string m_targetFilePath;
public:
    MKControl(Server* server);
    ~MKControl();
    
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;

    // Public for binary input handling
    void HandleInputEvent(const uint8_t* data, size_t size);

private:
    void HandleMouseEvent(const uint8_t* data, size_t size);
    void HandleKeyboardEvent(const uint8_t* data, size_t size);
    
    // Window focus by filepath
    HWND FindWindowByFilePath(const std::string& filePath);
    bool FocusWindowByFilePath(const std::string& filePath);
};
