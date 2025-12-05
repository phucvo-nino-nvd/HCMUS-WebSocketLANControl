#pragma once    
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <atomic>

class Stream {
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
    std::atomic<bool> m_running;
    std::atomic<bool> m_screenshot;
public:
    Stream(std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> ws) : m_ws(ws), m_running(true) {}
    ~Stream() { stream_stop(); }
public:
    void send(uint8_t* data, size_t size) {
        m_ws->binary(true);
        m_ws->write(boost::asio::buffer(data, size));
    }
    void screenshot() { m_screenshot = true; }
    void stream_start(std::string command) {
        FILE* pipe = _popen(command.c_str(), "rb");
        uint8_t buffer[4096];
        while (m_running) {
            int n = fread(buffer, 1, sizeof(buffer), pipe);
            send(buffer, n);
            if (m_screenshot) {
                m_screenshot = false;
                break;
            }
        }      
        _pclose(pipe);
        m_running = true;  
    }
    void stream_stop() { m_running = false; }
};