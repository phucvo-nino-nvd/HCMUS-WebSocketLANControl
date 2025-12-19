#include "modules/power.hpp"

Power::Power(std::weak_ptr<Session> session) : m_session(session) {}
Power::~Power() {}

void Power::start(const std::string& sub_action, const std::vector<std::string>& args) {}
void Power::stop(const std::string& sub_action, const std::vector<std::string>& args) {}
void Power::run(const std::string& sub_action, const std::vector<std::string>& args) {
    if (sub_action.empty()) return;
    if (sub_action == "shutdown")       system("shutdown /s /t 0");
    else if (sub_action == "restart")   system("shutdown /r /t 0");
    else if (sub_action == "lock")      system("rundll32.exe user32.dll,LockWorkStation");
}