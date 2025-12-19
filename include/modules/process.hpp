#pragma once
#undef UNICODE
#undef _UNICODE

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <string>
#include <memory>

#include <tlhelp32.h>   // for listing processes
#include <shellapi.h>   // for start / stop process
#include <psapi.h>      // for getting process name from PID

#include "common/iprocess.hpp"

class Session; // Forward declaration
class Process : public IProcess {
    std::weak_ptr<Session> m_session;
public:
    Process(std::weak_ptr<Session> session);
    ~Process();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
private:
    void list_processes();
    void list_applications();
    void start_process(const std::string& process_name);
    bool stop_process(const std::string& process_name);
private:
    static BOOL IsAltTab(HWND h);
    static BOOL CALLBACK EnumApps(HWND hWnd, LPARAM lParam);
};