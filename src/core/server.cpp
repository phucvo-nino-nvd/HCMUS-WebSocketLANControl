#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <iostream>

#include "core/server.hpp"
#include "core/session.hpp"


int Server::m_id_counter = 2037;

Server::Server(int port)
    : m_acceptor(m_ioc, boost::asio::ip::tcp::endpoint(boost::asio::ip::tcp::v4(), port)) {
    std::cout << "Server initialized on port " << port << std::endl;
}

Server::~Server() {
    stop();
}

void Server::start() {
    m_acceptor.async_accept(
        [this](boost::system::error_code ec, boost::asio::ip::tcp::socket socket) {
            if (!ec) {
                int client_id = ++m_id_counter;
                std::cout << "Client [" << client_id << "] connected from " 
                          << socket.remote_endpoint().address().to_string() << std::endl;
                
                auto session = std::make_shared<Session>(client_id, this, std::move(socket));
                session->init();
                add_client(client_id, session);
                session->start();
            } else {
                std::cerr << "Accept error: " << ec.message() << std::endl;
            }

            start();
        }
    );
}
void Server::run() {
    std::cout << "Server is running and waiting for connections..." << std::endl;
    start();
    m_ioc.run();
}
void Server::stop() {
    std::cout << "Server stopping..." << std::endl;
    
    // Close all client sessions
    {
        std::lock_guard<std::mutex> lock(m_clients_mutex);
        for (auto& [id, client] : m_clients) {
            if (client) {
                client->close();
            }
        }
        m_clients.clear();
    }
    
    m_ioc.stop();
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
        it->second->close();
        m_clients.erase(it);
        std::cout << "Client [" << id << "] removed. Total clients: " << m_clients.size() << std::endl;
    }
}
size_t Server::client_count() {
    std::lock_guard<std::mutex> lock(m_clients_mutex);
    return m_clients.size();
}