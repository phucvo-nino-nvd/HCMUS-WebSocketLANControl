#pragma once
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <thread>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <mutex>

#include "core/session.hpp"

class Session; // Forward declaration
class Server {
    boost::asio::io_context m_ioc;
    boost::asio::ip::tcp::acceptor m_acceptor;

    std::unordered_map<int, std::shared_ptr<Session>> m_clients;
    std::mutex m_clients_mutex;

    static int m_id_counter;

public:
    Server(int port);
    ~Server();

    void start();
    void run();
    void stop();

    // Client management
    void add_client(int id, std::shared_ptr<Session> client);
    void remove_client(int id);
    size_t client_count();
};

