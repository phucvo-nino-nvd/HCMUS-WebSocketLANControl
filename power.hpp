#pragma once
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>

class Power {
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
public:
    Power(std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> ws) : m_ws(ws) {}
    ~Power() {}
public:
    void shutdown() {
        system("shutdown /s /t 0");
    }
    void restart() {
        system("shutdown /r /t 0");
    }
    void lock_screen() {
        system("rundll32.exe user32.dll,LockWorkStation");
    }
};