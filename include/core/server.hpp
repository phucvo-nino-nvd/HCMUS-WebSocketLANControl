#pragma once
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <thread>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <mutex>

class Session; // Forward declaration
class Pool;    // Forward declaration
class Server : public std::enable_shared_from_this<Server>{
    boost::asio::io_context m_ioc;
    boost::asio::ip::tcp::acceptor m_acceptor;

    std::unordered_map<int, std::shared_ptr<Session>> m_clients;
    std::mutex m_clients_mutex;

    std::shared_ptr<Pool> m_pool;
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

public:
    Pool& get_pool();
};

