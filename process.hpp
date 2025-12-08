#pragma once
#undef UNICODE
#undef _UNICODE

#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <windows.h>
#include <atomic>
#include <string>
#include <iostream>
#include <fstream>      // for live editor

#include <tlhelp32.h>   // for listing processes
#include <shellapi.h>   // for start / stop process
# include <psapi.h>     // for getting process name from PID


class LiveEditor {
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
    std::string m_bufer;
    std::string m_filename;
    bool m_editing;
    size_t m_cur_pos;
    bool key_state[256] = { false };
public:
    LiveEditor(std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> ws,
        const std::string& filename = "demo.txt") 
        : m_filename(filename), m_editing(false), m_cur_pos(0), m_ws(ws) {}
    ~LiveEditor() {}
public:
    bool is_editing() const { return m_editing; } 
    bool get_key_state(int vk) const { return key_state[vk]; }
    void set_filename(const std::string& filename) { m_filename = filename; }
    void set_editing(bool editing) { m_editing = editing; }
    void set_key_state(int vk, bool state) { key_state[vk] = state; }
public:
    char resolve_char(int vk, bool shift) {
        if (vk >= '0' && vk <= '9') {
            const char noShift[] = "0123456789";
            const char withShift[] = ")!@#$%^&*(";
            int idx = vk - '0';
            return shift ? withShift[idx] : noShift[idx];
        }

        if (vk >= 'A' && vk <= 'Z') {
            return shift ? (char)vk : (char)(vk + 32); // A→a
        }

        switch (vk) {
            case VK_OEM_1: return shift ? ':' : ';';
            case VK_OEM_2: return shift ? '?' : '/';
            case VK_OEM_3: return shift ? '~' : '`';
            case VK_OEM_4: return shift ? '{' : '[';
            case VK_OEM_5: return shift ? '|' : '\\';
            case VK_OEM_6: return shift ? '}' : ']';
            case VK_OEM_7: return shift ? '"' : '\'';
            case VK_OEM_PLUS: return shift ? '+' : '=';
            case VK_OEM_COMMA: return shift ? '<' : ',';
            case VK_OEM_MINUS: return shift ? '_' : '-';
            case VK_OEM_PERIOD: return shift ? '>' : '.';

            default: return 0;
        }
    }
    void save_file(const std::string& data) {
        std::ofstream out(m_filename, std::ios::trunc);
        out << data;
    }
    void update_file(const std::string& data) {
        int vk = std::stoi(data);
        
        if (vk == VK_DELETE) {
            if (m_cur_pos < m_bufer.size()) {
                m_bufer.erase(m_cur_pos, 1);
            }
        }
        else if (vk == VK_BACK) {
            if (m_cur_pos > 0) {
                m_bufer.erase(m_cur_pos - 1, 1);
                m_cur_pos--;
            }
        }
        else if (vk == VK_LEFT) {
            if (m_cur_pos > 0) m_cur_pos--;
        }
        else if (vk == VK_RIGHT) {
            if (m_cur_pos < m_bufer.size()) m_cur_pos++;
        }
        else if (vk == VK_HOME) {
            m_cur_pos = 0;
        }
        else if (vk == VK_END) {
            m_cur_pos = m_bufer.size();
        }
        else {
            char ch = static_cast<char>(vk);

            // Exit editing mode on Ctrl+X
            if (key_state[VK_CONTROL] && ch == 'X') { 
                set_editing(false);

                m_ws->binary(false);
                m_ws->write(boost::asio::buffer("Editing stopped"));
                return;
            }

            if (isalpha(ch)) ch = tolower(ch);
            
            // Resolve character with Shift key
            ch = resolve_char(vk, get_key_state(VK_SHIFT));
            if (ch == 0) return;

            m_bufer.insert(m_cur_pos, 1, ch);
            m_cur_pos++;
        }
        save_file(m_bufer);
    }
};

class Process {
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
public:
    Process(std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> ws)
        : m_ws(ws) {}
    ~Process() {}
public:
    void send(const uint8_t* data, size_t size) {
        std::string res = "send";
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

        send((uint8_t*)output.c_str(), output.size() + 1);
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
public:
    void create_file(std::string filename) {
        HANDLE hFile = CreateFileA(
            filename.c_str(),
            GENERIC_READ,
            FILE_SHARE_READ,
            NULL,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            NULL
        );
        if (hFile == INVALID_HANDLE_VALUE) {
            std::string error = "Failed to open file: " + filename + "\n";
            send((uint8_t*)error.c_str(), error.size());
            return;
        }
        CloseHandle(hFile);
    }
};
