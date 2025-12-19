#pragma once
#include <windows.h>
#include <string>
#include <memory>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class Power : public IProcess {
    std::weak_ptr<Session> m_session;
public:
    Power(std::weak_ptr<Session> session);
    ~Power();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
};