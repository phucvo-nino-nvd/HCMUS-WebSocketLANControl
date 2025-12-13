#include "modules/mkcontrol.hpp"
#include "core/session.hpp"
#include <iostream>

MKControl::MKControl(Session* session) : m_session(session) {}
MKControl::~MKControl() {}

void MKControl::start(const std::string& sub_action, const std::vector<std::string>& args) {}
void MKControl::stop(const std::string& sub_action, const std::vector<std::string>& args) {}
void MKControl::run(const std::string& sub_action, const std::vector<std::string>& args) {
    // if (sub_action == "focus" && !args.empty()) {
    //     m_targetFilePath = args[0];
    //     FocusWindowByFilePath(m_targetFilePath);
    //     if (m_targetWindow) {
    //         m_server->send_text((uint8_t*)"Window focused successfully\n", 27);
    //     } else {
    //         m_server->send_text((uint8_t*)"Failed to find window to focus\n", 30);
    //     }
    // }
}
bool MKControl::is_attached = false;
// -------------------------------- PRIVATE METHODS --------------------------------
void MKControl::HandleInputEvent(const uint8_t* data, size_t size) {
    if (size < 1) return;
    if (!is_attached) {
        is_attached = AttachToInputDesktop();
        if (!is_attached) {
            std::cerr << "Failed to attach to input desktop" << std::endl;
            return;
        }
    }
    uint8_t eventType = data[0];
    
    switch (eventType) {
        case MOUSE_MOVE:
        case MOUSE_DOWN:
        case MOUSE_UP:
        case MOUSE_WHEEL:
            HandleMouseEvent(data, size);
            break;
        case KEY_DOWN:
        case KEY_UP:
            HandleKeyboardEvent(data, size);
            break;
    }
}
void MKControl::HandleMouseEvent(const uint8_t* data, size_t size) {
    if (size < 1) return;

    uint8_t eventType = data[0];
    INPUT input = {};
    input.type = INPUT_MOUSE;
    
    switch (eventType) {
        case MOUSE_MOVE: {
            // Format: [type(1)] [x(4)] [y(4)] [screenW(4)] [screenH(4)] = 17 bytes
            if (size < 17) return;
            
            float x = *reinterpret_cast<const float*>(data + 1);
            float y = *reinterpret_cast<const float*>(data + 5);
            float screenW = *reinterpret_cast<const float*>(data + 9);
            float screenH = *reinterpret_cast<const float*>(data + 13);
            
            // Convert to absolute screen coordinates (0-65535)
            input.mi.dx = static_cast<LONG>((x / screenW) * 65535);
            input.mi.dy = static_cast<LONG>((y / screenH) * 65535);
            input.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE;
            break;
        }
        case MOUSE_DOWN: {
            // Format: [type(1)] [button(1)] [x(4)] [y(4)] [screenW(4)] [screenH(4)] = 18 bytes
            if (size < 18) return;
            
            uint8_t button = data[1];
            float x = *reinterpret_cast<const float*>(data + 2);
            float y = *reinterpret_cast<const float*>(data + 6);
            float screenW = *reinterpret_cast<const float*>(data + 10);
            float screenH = *reinterpret_cast<const float*>(data + 14);
            
            input.mi.dx = static_cast<LONG>((x / screenW) * 65535);
            input.mi.dy = static_cast<LONG>((y / screenH) * 65535);
            input.mi.dwFlags = MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_MOVE;
            
            if (button == LEFT)         input.mi.dwFlags |= MOUSEEVENTF_LEFTDOWN;
            else if (button == RIGHT)   input.mi.dwFlags |= MOUSEEVENTF_RIGHTDOWN;
            else if (button == MIDDLE)  input.mi.dwFlags |= MOUSEEVENTF_MIDDLEDOWN;
            break;
        }
        case MOUSE_UP: {
            // Format: [type(1)] [button(1)] = 2 bytes
            if (size < 2) return;
            
            uint8_t button = data[1];
            
            if (button == LEFT)         input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
            else if (button == RIGHT)   input.mi.dwFlags = MOUSEEVENTF_RIGHTUP;
            else if (button == MIDDLE)  input.mi.dwFlags = MOUSEEVENTF_MIDDLEUP;
            break;
        }
        case MOUSE_WHEEL: {
            // Format: [type(1)] [deltaY(4)] = 5 bytes
            if (size < 5) return;
            
            int32_t deltaY = *reinterpret_cast<const int32_t*>(data + 1);
            input.mi.dwFlags = MOUSEEVENTF_WHEEL;
            input.mi.mouseData = deltaY;
            break;
        }
        default:
            return;
    }
    
    SendInput(1, &input, sizeof(INPUT));
    std::cout << "Mouse event sent: type=" << (int)eventType << std::endl;
}
void MKControl::HandleKeyboardEvent(const uint8_t* data, size_t size) {
    // Format: [type(1)] [keyCode(4)] = 5 bytes
    if (size < 5) return;
    
    uint8_t eventType = data[0];
    uint32_t keyCode = *reinterpret_cast<const uint32_t*>(data + 1);
    
    INPUT input = {};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = static_cast<WORD>(keyCode);
    
    if (eventType == KEY_UP) {
        input.ki.dwFlags = KEYEVENTF_KEYUP;
    }
    
    SendInput(1, &input, sizeof(INPUT));
}

bool MKControl::AttachToInputDesktop() {
    if (!hWinSta) {
        hWinSta = OpenWindowStationA("Winsta0", FALSE, READ_CONTROL | WRITE_DAC);
        if (!hWinSta) {
            hWinSta = OpenWindowStationW(L"WinSta0", FALSE, 
                WINSTA_ACCESSCLIPBOARD | WINSTA_ACCESSGLOBALATOMS |
                WINSTA_CREATEDESKTOP | WINSTA_ENUMDESKTOPS |
                WINSTA_ENUMERATE | WINSTA_EXITWINDOWS |
                WINSTA_READATTRIBUTES | WINSTA_READSCREEN |
                WINSTA_WRITEATTRIBUTES);
        }
        if (!hWinSta) {
            std::cerr << "Failed to open window station" << std::endl;
            return false;
        }
        SetProcessWindowStation(hWinSta);
    }

    hDesk = OpenInputDesktop(0, FALSE, GENERIC_ALL);
    if (!hDesk) hDesk = OpenDesktopW(L"Default", 0, FALSE, GENERIC_ALL);
    if (!hDesk) {
        std::cerr << "Failed to open input desktop" << std::endl;
        return false;
    }
    if (!SetThreadDesktop(hDesk)) {
        std::cerr << "Failed to set thread desktop" << std::endl;
        CloseDesktop(hDesk);
        hDesk = nullptr;
        return false;
    }
    return true;
}

void MKControl::DetachFromInputDesktop() {
    if (hDesk) {
        CloseDesktop(hDesk);
        hDesk = nullptr;
    }
    if (hWinSta) {
        CloseWindowStation(hWinSta);
        hWinSta = nullptr;
    }
}

// -------------------------------- WINDOW FOCUS --------------------------------
struct EnumWindowsData {
    std::string targetName;
    HWND foundWindow;
};

static BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
    EnumWindowsData* data = reinterpret_cast<EnumWindowsData*>(lParam);
    
    // Skip invisible windows
    if (!IsWindowVisible(hwnd)) return TRUE;
    
    // Get window title
    char title[512];
    if (GetWindowTextA(hwnd, title, sizeof(title)) == 0) return TRUE;
    
    std::string titleStr(title);
    
    // Check if title contains target filename (case-insensitive)
    std::string titleLower = titleStr;
    std::string targetLower = data->targetName;
    std::transform(titleLower.begin(), titleLower.end(), titleLower.begin(), ::tolower);
    std::transform(targetLower.begin(), targetLower.end(), targetLower.begin(), ::tolower);
    
    if (titleLower.find(targetLower) != std::string::npos) {
        data->foundWindow = hwnd;
        return FALSE;  // Stop enumeration
    }
    
    return TRUE;  // Continue
}

HWND MKControl::FindWindowByFilePath(const std::string& filePath) {
    // Extract filename from path
    std::string filename = filePath;
    size_t pos = filePath.find_last_of("\\/");
    if (pos != std::string::npos) {
        filename = filePath.substr(pos + 1);
    }
    
    EnumWindowsData data;
    data.targetName = filename;
    data.foundWindow = nullptr;
    
    EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&data));
    
    return data.foundWindow;
}

bool MKControl::FocusWindowByFilePath(const std::string& filePath) {
    // Use cached window if valid
    if (m_targetWindow && IsWindow(m_targetWindow)) {
        SetForegroundWindow(m_targetWindow);
        return true;
    }
    
    // Find window by filepath
    HWND hwnd = FindWindowByFilePath(filePath);
    if (hwnd) {
        m_targetWindow = hwnd;
        SetForegroundWindow(hwnd);
        return true;
    }
    
    return false;
}