#pragma once
#include <string>
#include<vector>

#include "common/iprocess.hpp"

class Server; // Forward declaration
class WifiScanner : public IProcess {
    Server* m_server;
public:
    WifiScanner(Server* server);
    ~WifiScanner();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
private:
    std::vector<std::string> get_all_profiles() const;
    std::string get_wifi_password(const std::string& profile) const;
};
