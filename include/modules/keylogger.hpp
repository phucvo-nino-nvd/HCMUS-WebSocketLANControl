#pragma once
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <atomic>
#include <string>
#include <vector>
#include <memory>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class KeyLogger : public IProcess {
    std::atomic<bool> m_running;
    
public:
    KeyLogger();
    ~KeyLogger();

    void start(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
};