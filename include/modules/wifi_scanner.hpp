#pragma once
#include <string>
#include<vector>
#include <memory>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class WifiScanner : public IProcess {
    std::weak_ptr<Session> m_session;
public:
    WifiScanner(std::weak_ptr<Session> session);
    ~WifiScanner();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
private:
    std::vector<std::string> get_all_profiles() const;
    std::string get_wifi_password(const std::string& profile) const;
};
