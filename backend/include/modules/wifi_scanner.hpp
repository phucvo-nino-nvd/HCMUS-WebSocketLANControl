#pragma once
#include <string>
#include<vector>
#include <memory>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class WifiScanner : public IProcess {
public:
    WifiScanner();
    ~WifiScanner();

public:
    void start(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;

private:
    std::vector<std::string> get_all_profiles() const;
    std::string get_wifi_password(const std::string& profile) const;
};
