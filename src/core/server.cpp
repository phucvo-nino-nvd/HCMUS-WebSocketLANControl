#include "core/server.hpp"
#include "core/session.hpp"
#include "core/pool.hpp"
#include <iostream>

int Server::m_id_counter = 0;

Server::Server(int port)
    : m_acceptor(m_ioc, boost::asio::ip::tcp::endpoint(boost::asio::ip::tcp::v4(), port)),
      m_pool(std::make_shared<Pool>()) {
    std::cout << "Server initialized on port " << port << std::endl;
}
Server::~Server() {
    stop();
    m_pool->stop();
}
void Server::start() {
    m_pool->start(std::thread::hardware_concurrency());

    m_acceptor.async_accept(
        [this](boost::system::error_code ec, boost::asio::ip::tcp::socket socket) {
            if (!ec) {
                int client_id = ++m_id_counter;
                std::cout << "Client [" << client_id << "] connected." << std::endl;

                auto session = std::make_shared<Session>(client_id, shared_from_this(), std::move(socket));
                add_client(client_id, session);
                session->start();
            }
            start(); // Accept next connection
        });
}
void Server::run() {
    std::cout << "Server is running..." << std::endl;
    start();
    m_ioc.run();
}
void Server::stop() {
    std::cout << "Server is stopping..." << std::endl;
    
    // Close all client sessions
    {
        std::lock_guard<std::mutex> lock(m_clients_mutex);
        for (auto& [id, client] : m_clients) {
            client->close();
        }
        m_clients.clear();
    }
    m_ioc.stop();
    if (m_pool) m_pool->stop();
    std::cout << "Server stopped." << std::endl;
}
void Server::add_client(int id, std::shared_ptr<Session> client) {
    std::lock_guard<std::mutex> lock(m_clients_mutex);
    m_clients[id] = client;
    std::cout << "Total clients: " << m_clients.size() << std::endl;
}
void Server::remove_client(int id) {
    std::lock_guard<std::mutex> lock(m_clients_mutex);
    auto it = m_clients.find(id);
    if (it != m_clients.end()) {
        m_clients.erase(it);
        std::cout << "Client [" << id << "] removed. Total clients: " << m_clients.size() << std::endl;
    }
}

Pool& Server::get_pool() {
    return *m_pool;
}