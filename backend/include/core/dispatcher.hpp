#pragma once
#include <mutex>
#include <unordered_map>
#include <memory>
#include <string>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class Dispatcher {
    struct Command {
        std::string process_name;
        std::string action;
        std::string sub_action;
        std::vector<std::string> args;
    };
private:
    std::unordered_map<std::string, std::shared_ptr<IProcess>> m_processors;
    std::mutex m_mtx;
    
public:
    static Dispatcher& instance();

public:
    void handle_cmd(std::shared_ptr<Session> session, const std::string& cmd);
    void handle_binary(std::shared_ptr<Session> session, const std::vector<uint8_t>& data);

    void start(std::shared_ptr<Session> session, const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args={});
    void stop(std::shared_ptr<Session> session, const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args={});
    void run(std::shared_ptr<Session> session, const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args={});

private:
    std::shared_ptr<IProcess> get_processor(const std::string& process_name);
};
