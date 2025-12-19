#include "modules/process.hpp"
#include "core/session.hpp"

Process::Process(std::weak_ptr<Session> session) : m_session(session) {}
Process::~Process() {}

void Process::start(const std::string& sub_action, const std::vector<std::string>& args) {}
void Process::stop(const std::string& sub_action, const std::vector<std::string>& args) {}
void Process::run(const std::string& sub_action, const std::vector<std::string>& args) {
    if (sub_action == "list") {
        if (args.empty()) return;

        if (args[0] == "apps")              list_applications();
        else if (args[0] == "processes")    list_processes();
    } 
    else if (sub_action == "start") {
        if (args.empty()) return;
        start_process(args[0]);
    }
    else if (sub_action == "stop") {
        if (args.empty()) return;
        stop_process(args[0]);
    }
}

// -------------------------------- PRIVATE METHODS --------------------------------

void Process::list_processes() {
    auto session = m_session.lock();
    if (!session) return;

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

    session->send_text((uint8_t*)output.c_str(), output.size());
    CloseHandle(hSnapshot);
}
void Process::list_applications() {
    auto session = m_session.lock();
    if (!session) return;
    
    std::string out;
    EnumWindows(EnumApps, (LPARAM)&out);

    if (out.empty()) out = "No applications found\n";

    session->send_text((uint8_t*)out.c_str(), out.size());
}
void Process::start_process(const std::string& process_name) {
    std::string exe = process_name;

    if (exe.size() < 4 || exe.substr(exe.size() - 4) != ".exe") exe += ".exe";

    HINSTANCE h = ShellExecuteA(NULL, "open", exe.c_str(), NULL, NULL, SW_SHOW);
}
bool Process::stop_process(const std::string& process_name) {
    std::string exe = process_name;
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

// LISTING APPLICATION WINDOWS CALLBACK
BOOL Process::IsAltTab(HWND h) {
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
BOOL CALLBACK Process::EnumApps(HWND hWnd, LPARAM lParam) {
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