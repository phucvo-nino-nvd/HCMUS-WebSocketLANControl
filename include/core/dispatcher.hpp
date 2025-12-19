#pragma once
#include <unordered_map>
#include <iostream>
#include <sstream>
#include <thread>
#include <vector>
#include <string>
#include <mutex>
#include <atomic>
#include <boost/beast/core/flat_buffer.hpp>

#include "common/iprocess.hpp"

#include "modules/keylogger.hpp"
#include "modules/power.hpp"
#include "modules/stream.hpp"
#include "modules/wifi_scanner.hpp"
#include "modules/system_info.hpp"
#include "modules/process.hpp"
#include "modules/file.hpp"
#include "modules/mkcontrol.hpp"

struct Command {
    std::string process_name;
    std::string action;
    std::string sub_action;
    std::vector<std::string> args;
};

class Session; // Forward declaration
class Dispatcher {
    enum class TYPE {
        FILE_UPLOAD,
        MKCONTROL,
        NONE
    };
public:
    struct ThreadSafe {
        std::mutex m_mtx;
        std::thread m_thread;
        std::atomic<bool> m_running{false};
        
        ~ThreadSafe() {
            m_running = false;
            if (m_thread.joinable()) {
                m_thread.join();
            }
        }
    };
private:
    std::weak_ptr<Session> m_session;
    TYPE m_type;

public:
    std::unordered_map<std::string, std::unique_ptr<IProcess>> m_processes;
    std::unordered_map<std::string, std::unique_ptr<ThreadSafe>> m_threads;

public:
    Dispatcher(std::shared_ptr<Session> session);
    ~Dispatcher();

public:
    void handle_cmd(const std::string& cmd_str);
    void handle_binary(const boost::beast::flat_buffer& buffer);

public:
    void start(const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args={});
    void stop(const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args={});
    void run(const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args={});
    void cleanup();
};