#include "core/dispatcher.hpp"
#include "core/session.hpp"
#include "core/pubsub.hpp"

#include "modules/file.hpp"
#include "modules/keylogger.hpp"
#include "modules/mkcontrol.hpp"
#include "modules/power.hpp"
#include "modules/process.hpp"
#include "modules/stream.hpp"
#include "modules/system_info.hpp"
#include "modules/wifi_scanner.hpp"

#include <sstream>
#include <iostream>

Dispatcher& Dispatcher::instance() {
    static Dispatcher ins;
    return ins;
}

void Dispatcher::handle_cmd(std::shared_ptr<Session> session, const std::string& cmd_str) {
    // Simple command parsing: "keylog start" or "keylog stop"
    std::istringstream ss(cmd_str);
    Command cmd;

    ss >> cmd.process_name;
    ss >> cmd.action;
    ss >> cmd.sub_action;

    if (cmd.process_name == "file" && cmd.action == "run") {
        std::string rest;
        std::getline(ss >> std::ws, rest);
        
        if (cmd.sub_action == "upload") {
            // upload: "path size" - size is last token
            size_t last_space = rest.rfind(' ');
            if (last_space != std::string::npos) {
                cmd.args.push_back(rest.substr(0, last_space));  // path
                cmd.args.push_back(rest.substr(last_space + 1)); // size
            }
        } else if (!rest.empty()) {
            cmd.args.push_back(rest); // single path argument
        }
    } else {
        std::string arg;
        while (ss >> arg) cmd.args.push_back(arg);
    }

    // Debug output
    std::cout << "Received command: Process='" << cmd.process_name 
              << "' Action='" << cmd.action 
              << "' SubAction='" << cmd.sub_action;
    if (!cmd.args.empty()) {
        std::cout << "' Args=[";
        for (const auto& a : cmd.args) std::cout << a << " ";
        std::cout << "]";
    } else std::cout << "'";
    std::cout << std::endl;

    if (cmd.action == "start")      start(session, cmd.process_name, cmd.sub_action, cmd.args);
    else if (cmd.action == "stop")  stop(session, cmd.process_name, cmd.sub_action, cmd.args);
    else if (cmd.action == "run")   run(session, cmd.process_name, cmd.sub_action, cmd.args);
    else std::cout << "Unknown action: " << cmd.action << std::endl;
}
void Dispatcher::handle_binary(std::shared_ptr<Session> session, const std::vector<uint8_t>& data) {
    if (session->get_mode() == MODE::MKCONTROL) {
        auto mkcontrol = std::dynamic_pointer_cast<MKControl>(get_processor("mkcontrol"));
        if (mkcontrol) {
            mkcontrol->HandleInputEvent(data.data(), data.size());
        }
    }
    else if (session->get_mode() == MODE::FILE_UPLOAD) {
        auto file = std::dynamic_pointer_cast<File>(get_processor("file"));
        if (file) {
            file->load_file(data);
            if (file->get_remaining_bytes() == 0) session->set_mode(MODE::NONE);
        }
    }
}

void Dispatcher::start(std::shared_ptr<Session> session, const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args) {
    auto topic = process_name;
    if (process_name == "keylog")                                   PubSub::instance().subscribe("keylog", session);
    else if (process_name == "stream" && sub_action == "screen")    PubSub::instance().subscribe("screen", session), topic = "screen";
    else if (process_name == "stream" && sub_action == "webcam")    PubSub::instance().subscribe("webcam", session), topic = "webcam";
    else if (process_name == "mkcontrol") {
        if (PubSub::instance().subscriber_count("mkcontrol") == 0) {
            PubSub::instance().subscribe("mkcontrol", session);
            session->set_mode(MODE::MKCONTROL);
        } else {
            session->send_text((uint8_t*)"MKControl is busy\n", 17);
            return;
        }
    }

    std::cout << "Subscriber count for topic '" << topic << "': " << PubSub::instance().subscriber_count(topic) << std::endl;
    if (PubSub::instance().subscriber_count(topic) > 1) return; 

    auto processor = get_processor(topic);
    if (processor) processor->start(session, sub_action, args);
    else std::cout << "No processor found for: " << process_name << std::endl;
}
void Dispatcher::stop(std::shared_ptr<Session> session, const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args) {
    auto topic = process_name;
    if (process_name == "keylog")                                   PubSub::instance().unsubscribe("keylog", session);
    else if (process_name == "stream" && sub_action == "screen")    PubSub::instance().unsubscribe("screen", session), topic = "screen";
    else if (process_name == "stream" && sub_action == "webcam")    PubSub::instance().unsubscribe("webcam", session), topic = "webcam";
    else if (process_name == "mkcontrol") {                         PubSub::instance().unsubscribe("mkcontrol", session), session->set_mode(MODE::NONE); }
    
    std::cout << "Subscriber count for topic '" << topic << "': " << PubSub::instance().subscriber_count(topic) << std::endl;
    if (PubSub::instance().subscriber_count(topic) > 0) return;
    
    auto processor = get_processor(topic);
    if (processor) processor->stop(session, sub_action, args);
    else std::cout << "No processor found for: " << topic << std::endl;
}
void Dispatcher::run(std::shared_ptr<Session> session, const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args) {
    auto topic = process_name;
    if (process_name == "file" && sub_action == "upload") session->set_mode(MODE::FILE_UPLOAD);
    if (process_name == "stream" && sub_action == "screenshot")    PubSub::instance().subscribe("screen", session), topic = "screen";
    if (process_name == "stream" && sub_action == "webcamshot")    PubSub::instance().subscribe("webcam", session), topic = "webcam";
    auto processor = get_processor(topic);    
    
    if (processor) processor->run(session, sub_action, args);
    else std::cout << "No processor found for: " << topic << std::endl;
    
    if (process_name == "stream" && sub_action == "screenshot")    PubSub::instance().unsubscribe("screen", session);
    if (process_name == "stream" && sub_action == "webcamshot")    PubSub::instance().unsubscribe("webcam", session);
}

std::shared_ptr<IProcess> Dispatcher::get_processor(const std::string& process_name) {
    std::lock_guard<std::mutex> lock(m_mtx);
    auto it = m_processors.find(process_name);
    if (it != m_processors.end()) return it->second;

    std::shared_ptr<IProcess> proc = nullptr;
    if (process_name == "keylog")                   proc = std::make_shared<KeyLogger>();
    else if (process_name == "screen")              proc = std::make_shared<Stream>();
    else if (process_name == "webcam")              proc = std::make_shared<Stream>();
    else if (process_name == "power")               proc = std::make_shared<Power>();
    else if (process_name == "mkcontrol")           proc = std::make_shared<MKControl>();
    else if (process_name == "file")                proc = std::make_shared<File>();
    else if (process_name == "process")             proc = std::make_shared<Process>();
    else if (process_name == "sysinfo")             proc = std::make_shared<SystemInfo>();
    else if (process_name == "wifi")                proc = std::make_shared<WifiScanner>();

    if (proc) m_processors.emplace(process_name, proc);
    return proc;
}