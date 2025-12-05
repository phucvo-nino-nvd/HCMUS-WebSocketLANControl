#pragma once
#undef UNICODE
#undef _UNICODE

#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <windows.h>
#include <string>

#include <tlhelp32.h>   // for listing processes
#include <shellapi.h>   // for start / stop process
# include <psapi.h>     // for getting process name from PID

class Process {
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
public:
    Process(std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> ws)
        : m_ws(ws) {}
    ~Process() {}
public:
    void send(const uint8_t* data, size_t size) {
        m_ws->binary(false);
        m_ws->write(boost::asio::buffer(data, size));
    }

private:
    static BOOL IsAltTab(HWND h) {
        if (h == GetShellWindow()) return FALSE;

        HWND root = GetAncestor(h, GA_ROOTOWNER);
        HWND last;

        while ((last = GetLastActivePopup(root)) != last)
        {
            if (IsWindowVisible(last)) break;
            root = last;
        }
        return (root == h);
    }
    static BOOL CALLBACK EnumApps(HWND hWnd, LPARAM lParam) {
        auto* out = (std::string*)lParam;

        if (!IsWindowVisible(hWnd))
            return TRUE;

        char title[512];
        GetWindowTextA(hWnd, title, sizeof(title));
        if (!title[0])
            return TRUE;

        if (!IsAltTab(hWnd))
            return TRUE;

        DWORD pid = 0;
        GetWindowThreadProcessId(hWnd, &pid);

        HANDLE p = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
        if (!p) return TRUE;

        char pname[MAX_PATH] = {0};
        GetModuleBaseNameA(p, NULL, pname, MAX_PATH);
        CloseHandle(p);

        if (_stricmp(pname, "ApplicationFrameHost.exe") == 0) return TRUE; 
        if (_stricmp(pname, "TextInputHost.exe") == 0) return TRUE;       
        if (strstr(title, "Settings")) return TRUE;

        (*out) += title;
        (*out) += "\n";

        return TRUE;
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
        std::string out;
        EnumWindows(EnumApps, (LPARAM)&out);

        if (out.empty()) out = "No applications found\n";
        send((uint8_t*)out.c_str(), out.size());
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
