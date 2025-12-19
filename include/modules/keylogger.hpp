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
    std::weak_ptr<Session> m_session;
    std::atomic<bool> m_running;
    
public:
    KeyLogger(std::weak_ptr<Session> session);
    ~KeyLogger();

    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
};