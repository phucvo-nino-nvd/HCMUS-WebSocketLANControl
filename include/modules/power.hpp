#pragma once
#include <windows.h>
#include <string>

#include "common/iprocess.hpp"

class Server; // Forward declaration
class Power : public IProcess {
    Server* m_server;
public:
    Power(Server* server);
    ~Power();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
};