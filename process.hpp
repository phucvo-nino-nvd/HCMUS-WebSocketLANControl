#pragma once
#undef UNICODE
#undef _UNICODE

#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <windows.h>
#include <tlhelp32.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <string>
#pragma comment(lib, "dwmapi.lib")

class Process {
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;

public:
    Process(std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> ws)
        : m_ws(ws) {}

    void send(const uint8_t* data, size_t size) {
        m_ws->binary(false);
        m_ws->write(boost::asio::buffer(data, size));
    }

private:
    BOOL IsAltTabWindow(HWND hWnd) {
        if (!IsWindowVisible(hWnd))
            return FALSE;

        if (GetWindow(hWnd, GW_OWNER) != NULL)
            return FALSE;

        LONG exStyle = GetWindowLong(hWnd, GWL_EXSTYLE);
        if (exStyle & WS_EX_TOOLWINDOW)
            return FALSE;

        BOOL cloaked = FALSE;
        DwmGetWindowAttribute(hWnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
        if (cloaked)
            return FALSE;

        if (GetWindowTextLengthA(hWnd) == 0)
            return FALSE;

        return TRUE;
    }

    BOOL OnEnumWindow(HWND hWnd) {
        if (!IsAltTabWindow(hWnd))
            return TRUE;

        char title[256];
        GetWindowTextA(hWnd, title, sizeof(title));

        std::string msg = "Window: ";
        msg += title;

        send((uint8_t*)msg.data(), msg.size());
        return TRUE;
    }

    static BOOL CALLBACK EnumWindowsCallback(HWND hWnd, LPARAM lParam) {
        Process* self = reinterpret_cast<Process*>(lParam);
        return self->OnEnumWindow(hWnd);
    }

public:
    void list_processes() {
        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        PROCESSENTRY32 pe;
        pe.dwSize = sizeof(pe);

        std::string output;

        BOOL ok = Process32First(hSnapshot, &pe);
        while (ok) {
            output += "PID: ";
            output += std::to_string(pe.th32ProcessID);
            output += " | Name: ";
            output += pe.szExeFile;
            output += "\n";

            ok = Process32Next(hSnapshot, &pe);
        }

        send((uint8_t*)output.c_str(), output.size());
        CloseHandle(hSnapshot);
}

    void list_applications() {
        EnumWindows(EnumWindowsCallback, (LPARAM)this);
    }
    void start(const std::string& name) {
        std::string exe = name;

        if (exe.size() < 4 || exe.substr(exe.size() - 4) != ".exe") exe += ".exe";

        HINSTANCE h = ShellExecuteA(NULL, "open", exe.c_str(), NULL, NULL, SW_SHOW);
    }
    bool stop(const std::string& name) {
        std::string exe = name;
        if (exe.size() < 4 || exe.compare(exe.size() - 4, 4, ".exe") != 0)
            exe += ".exe";

        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return false;

        PROCESSENTRY32 pe;
        pe.dwSize = sizeof(pe);

        bool killed = false;

        for (BOOL ok = Process32First(snap, &pe); ok; ok = Process32Next(snap, &pe)) {

            std::string pname(pe.szExeFile);   // FIX: char[] → std::string

            if (_stricmp(pname.c_str(), exe.c_str()) == 0) {
                HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (h) {
                    TerminateProcess(h, 0);
                    CloseHandle(h);
                    killed = true;
                }
            }
        }

        CloseHandle(snap);
        return killed;
    }
};
