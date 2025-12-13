#pragma once
#include <unordered_map>
#include <iostream>
#include <sstream>
#include <thread>
#include <vector>
#include <string>
#include <boost/beast/core/flat_buffer.hpp>

#include "common/iprocess.hpp"

#include "modules/keylogger.hpp"
#include "modules/power.hpp"
#include "modules/stream.hpp"
#include "modules/wifi_scanner.hpp"
#include "modules/system_info.hpp"
#include "modules/process.hpp"
#include "modules/file.hpp"
#include "modules/text_editor.hpp"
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
        TEXTEDIT_LIVE,
        MKCONTROL,
        NONE
    };
private:
    Session* m_session;
    TYPE m_type;
public:
    std::unordered_map<std::string, std::unique_ptr<IProcess>> m_processes;
    std::unordered_map<std::string, std::thread> m_threads;
public:
    Dispatcher(Session* session);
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