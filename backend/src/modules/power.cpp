#include "modules/power.hpp"

Power::Power() {}
Power::~Power() {}

void Power::start(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) {}
void Power::stop(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) {}
void Power::run(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) {
    if (sub_action.empty()) return;
    if (sub_action == "shutdown")       system("shutdown /s /t 0");
    else if (sub_action == "restart")   system("shutdown /r /t 0");
    else if (sub_action == "lock")      system("rundll32.exe user32.dll,LockWorkStation");
}