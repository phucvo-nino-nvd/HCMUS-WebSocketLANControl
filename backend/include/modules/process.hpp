#pragma once
#undef UNICODE
#undef _UNICODE

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <string>
#include <memory>
#include <vector>
#include <string>

#include <tlhelp32.h>   // for listing processes
#include <shellapi.h>   // for start / stop process
#include <psapi.h>      // for getting process name from PID

#include "common/iprocess.hpp"

class Session; // Forward declaration
class Process : public IProcess {
public:
    Process();
    ~Process();
public:
    void start(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
private:
    void list_processes(std::shared_ptr<Session> session);
    void list_applications(std::shared_ptr<Session> session);
    void start_process(const std::string& process_name);
    bool stop_process(const std::string& process_name);
private:
    static BOOL IsAltTab(HWND h);
    static BOOL CALLBACK EnumApps(HWND hWnd, LPARAM lParam);
};