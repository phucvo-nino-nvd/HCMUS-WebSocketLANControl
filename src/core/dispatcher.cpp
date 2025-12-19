#include "core/dispatcher.hpp"
#include "core/session.hpp"
#include "core/pubsub_broker.hpp"
#include <iostream>

Dispatcher::Dispatcher(std::shared_ptr<Session> session) : m_session(std::move(session)), m_type(TYPE::NONE) {
    m_processes["keylog"]       = std::make_unique<KeyLogger>(m_session);
    m_processes["power"]        = std::make_unique<Power>(m_session);
    m_processes["stream"]       = std::make_unique<Stream>(m_session);
    m_processes["wifi"]         = std::make_unique<WifiScanner>(m_session);
    m_processes["sysinfo"]      = std::make_unique<SystemInfo>(m_session);
    m_processes["process"]      = std::make_unique<Process>(m_session);
    m_processes["file"]         = std::make_unique<File>(m_session);
    m_processes["mkcontrol"]    = std::make_unique<MKControl>(m_session);
}

Dispatcher::~Dispatcher() {
    cleanup();
}

void Dispatcher::handle_cmd(const std::string& cmd_str) {
    // Simple command parsing: "keylog start" or "keylog stop"
    std::istringstream ss(cmd_str);
    Command cmd;

    ss >> cmd.process_name;
    ss >> cmd.action;
    ss >> cmd.sub_action;

    // For file commands, get rest of line as single path argument (supports spaces)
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

    
    if (cmd.action == "start")      start(cmd.process_name, cmd.sub_action, cmd.args);
    else if (cmd.action == "stop")  stop(cmd.process_name, cmd.sub_action, cmd.args);
    else if (cmd.action == "run")   run(cmd.process_name, cmd.sub_action, cmd.args);
}
void Dispatcher::handle_binary(const boost::beast::flat_buffer& buffer) {
    auto session = m_session.lock();
    if (!session) return;

    if (m_type == TYPE::FILE_UPLOAD) {
        auto* file = static_cast<File*>(m_processes["file"].get());
        file->load_file(buffer);
        
        if (file->get_remaining_bytes() == 0) {
            m_type = TYPE::NONE;
            session->send_text((uint8_t*)"File upload completed\n", 22);
        }
    }
    else if (m_type == TYPE::MKCONTROL) {
        auto* mkcontrol = static_cast<MKControl*>(m_processes["mkcontrol"].get());
        const uint8_t* data = static_cast<const uint8_t*>(buffer.data().data());
        size_t size = buffer.size();
        mkcontrol->HandleInputEvent(data, size);
    }

}
void Dispatcher::start(const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args) {
    auto it = m_processes.find(process_name);
    auto session = m_session.lock();
    if (!session) return;

    if (it != m_processes.end()) {
        std::string topic = process_name;
        if (it->first == "keylog")              PubSubBroker::get_instance().subscribe("keylog", session);
        else if (it->first == "stream") {
            if (sub_action == "screen")         PubSubBroker::get_instance().subscribe("screen", session), topic = "screen";
            else if (sub_action == "webcam")    PubSubBroker::get_instance().subscribe("webcam", session), topic = "webcam";
        }
        else if (it->first == "mkcontrol") {
            if (PubSubBroker::get_instance().subscriber_count("mkcontrol") == 1) {
                session->send_text((uint8_t*)"MKControl is busy\n", 17);
                return;
            }
            m_type = TYPE::MKCONTROL;
            PubSubBroker::get_instance().subscribe("mkcontrol", session);
        }
        if (PubSubBroker::get_instance().subscriber_count(topic) > 1) return; // Already running for other subscribers
        auto& it_thread = m_threads[process_name];
        if (!it_thread) it_thread = std::make_unique<ThreadSafe>();

        ThreadSafe* ts = it_thread.get();
        {
            std::lock_guard<std::mutex> lock(ts->m_mtx);
            if (ts->m_running) return; // Already running

            ts->m_running = true;
            ts->m_thread = std::thread([this, ts, process_name, sub_action, args]() {
                auto& process = m_processes[process_name];
                process->start(sub_action, args);
                ts->m_running = false;
            });
        }
    }
}
void Dispatcher::stop(const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args) {
    auto it = m_processes.find(process_name);
    auto session = m_session.lock();
    if (!session) return;

    if (it != m_processes.end()) {
        std::string topic = process_name;
        
        if (it->first == "keylog")              PubSubBroker::get_instance().unsubscribe("keylog", session);
        else if (it->first == "stream") {
            if (sub_action == "screen")         PubSubBroker::get_instance().unsubscribe("screen", session), topic = "screen";
            else if (sub_action == "webcam")    PubSubBroker::get_instance().unsubscribe("webcam", session), topic = "webcam";
        }
        else if (it->first == "mkcontrol")      PubSubBroker::get_instance().unsubscribe("mkcontrol", session), m_type = TYPE::NONE;
        
        std::cout << PubSubBroker::get_instance().subscriber_count(topic) << " subscribers remain for topic '" << topic << "'" << std::endl;
        if (PubSubBroker::get_instance().subscriber_count(topic) > 0) return; // Still running for other subscribers

        auto it_thread = m_threads.find(process_name);
        if (it_thread == m_threads.end()) return;

        ThreadSafe* ts = it_thread->second.get();
        it->second->stop(sub_action, args);
        {
            std::lock_guard<std::mutex> lock(ts->m_mtx);
            if (ts->m_running) {
                ts->m_running = false;
                if (ts->m_thread.joinable()) {
                    ts->m_thread.join();
                }
                ts->m_running = false;
            }
        }
        m_threads.erase(it_thread);
    }
}
void Dispatcher::run(const std::string& process_name, const std::string& sub_action, const std::vector<std::string>& args) {
    auto it = m_processes.find(process_name);

    if (it != m_processes.end()) {
        if (it->first == "file" && sub_action == "upload")          m_type = TYPE::FILE_UPLOAD;
        it->second->run(sub_action, args);
    }
}
void Dispatcher::cleanup() {
    if (auto session = m_session.lock()) {
        PubSubBroker::get_instance().unsubscribe("keylog", session);
        PubSubBroker::get_instance().unsubscribe("screen", session);
        PubSubBroker::get_instance().unsubscribe("webcam", session);
        PubSubBroker::get_instance().unsubscribe("mkcontrol", session);
    }
    m_type = TYPE::NONE;

    // Stop all processes 
    for (auto& [name, process] : m_processes) {
        if (process) {
            process->stop("", {});
        }
    }
    
    // Join all threads
    for (auto& [name, ts] : m_threads) {
        std::lock_guard<std::mutex> lock(ts->m_mtx);

        if (ts->m_thread.joinable()) {
            try {
                if (ts->m_thread.get_id() == std::this_thread::get_id()) {
                    ts->m_thread.detach();
                } else ts->m_thread.join();
        
            } catch (const std::system_error& e) {
                std::cerr << "[Cleanup] Error joining thread. Forcefully detaching. " << e.what() << std::endl;
                if (ts->m_thread.joinable()) {
                    ts->m_thread.detach();
                }
            }
        }
        ts->m_running = false;
    }

    m_threads.clear();
    m_processes.clear();
    
    std::cout << "Dispatcher cleaned up all processes and threads." << std::endl;
}