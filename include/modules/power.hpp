#pragma once
#include <windows.h>
#include <string>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class Power : public IProcess {
    Session* m_session;
public:
    Power(Session* session);
    ~Power();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
};