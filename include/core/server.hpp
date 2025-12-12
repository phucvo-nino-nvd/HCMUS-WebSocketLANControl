#pragma once
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <iostream>


class Dispatcher; // Forward declaration

class Server {
    boost::asio::io_context m_ioc;
    boost::asio::ip::tcp::acceptor m_acceptor;
    boost::asio::ip::tcp::socket m_socket;
    
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
    boost::beast::flat_buffer m_buffer;

    boost::system::error_code m_ec;
public:
    Dispatcher* m_dispatcher;
public:
    Server(int port);
    ~Server();
public:
    void start();
    void run();
    void block();
    void stop();
public:
    void send_text(uint8_t* data, size_t size);
    void send_binary(uint8_t* data, size_t size);
};
