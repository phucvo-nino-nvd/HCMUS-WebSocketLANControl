#pragma once
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <memory>
#include <iostream>

class Dispatcher;
class Server;

// Manages a single client session
class Session : public std::enable_shared_from_this<Session> {
    int m_id;
    Server* m_server;
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
    boost::beast::flat_buffer m_buffer;
    std::unique_ptr<Dispatcher> m_dispatcher;

public:
    Session(int id, Server* server, boost::asio::ip::tcp::socket socket);
    ~Session();

    void init();
    void start();
    void read();
    void close();

    int get_id() const { return m_id; }
    void send_text(uint8_t* data, size_t size);
    void send_binary(uint8_t* data, size_t size);
    void on_notify(const uint8_t* data, size_t size, const int type);
};
