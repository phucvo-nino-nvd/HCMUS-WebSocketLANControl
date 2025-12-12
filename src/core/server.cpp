#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <iostream>

#include "core/server.hpp"
#include "core/dispatcher.hpp"

Server::Server(int port)
    : m_acceptor(m_ioc, boost::asio::ip::tcp::endpoint(boost::asio::ip::tcp::v4(), port)),
      m_socket(m_ioc) {
        m_dispatcher = new Dispatcher(this);
      }
Server::~Server() {}

void Server::start() {
    m_acceptor.accept(m_socket);
    std::cout << "Client connected." << std::endl;
    m_ws = std::make_shared<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>>(std::move(m_socket));
    m_ws->accept();
    std::cout << "WebSocket connection accepted." << std::endl;
}
void Server::run() {
    m_ws->async_read(m_buffer,
        [this](boost::system::error_code ec, std::size_t bytes_transferred) {
            if (!ec) {
                if (m_ws->got_text()) {
                    std::string msg = boost::beast::buffers_to_string(m_buffer.data());
                    m_dispatcher->handle_cmd(msg);
                } else m_dispatcher->handle_binary(m_buffer);

                m_buffer.consume(bytes_transferred);
                run();
            }
        }
    );
}
void Server::block() {
    m_ioc.run();
}
void Server::stop() {
    m_ws->close(boost::beast::websocket::close_code::normal);
    m_ioc.stop();
}
void Server::send_text(uint8_t* data, size_t size) {
    if (m_ws && m_ws->is_open()) {
        m_ws->write(boost::asio::buffer(data, size));
    }
}
void Server::send_binary(uint8_t* data, size_t size) {
    if (m_ws && m_ws->is_open()) {
        m_ws->binary(true);
        m_ws->write(boost::asio::buffer(data, size));
    }
}