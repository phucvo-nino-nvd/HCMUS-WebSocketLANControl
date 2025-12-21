#pragma once
#include <windows.h>
#include <string>
#include <memory>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class Power : public IProcess {
public:
    Power();
    ~Power();
public:
    void start(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
};