#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <iostream>

#include "core/session.hpp"
#include "core/server.hpp"
#include "core/dispatcher.hpp"

Session::Session(int id, Server* server, boost::asio::ip::tcp::socket socket)
    : m_id(id),
      m_server(server),
      m_ws(std::make_shared<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>>(std::move(socket))) {
    m_dispatcher = std::make_unique<Dispatcher>(this);
}

Session::~Session() {
    std::cout << "Client [" << m_id << "] session destroyed, data cleaned up." << std::endl;
}

void Session::start() {
    auto self = shared_from_this();
    m_ws->async_accept(
        [self](boost::system::error_code ec) {
            if (ec) {
                std::cerr << "Client [" << self->m_id << "] WebSocket handshake failed: " << ec.message() << std::endl;
                self->m_server->remove_client(self->m_id);
            } else {
                std::cout << "Client [" << self->m_id << "] WebSocket handshake successful." << std::endl;
                self->read();
            }
        }
    );
}
void Session::read() {
    auto self = shared_from_this();
    m_ws->async_read(m_buffer,
        [self](boost::system::error_code ec, std::size_t bytes_transferred) {
            if (!ec) {
                try {
                    if (self->m_ws->got_text()) {
                        std::string msg = boost::beast::buffers_to_string(self->m_buffer.data());
                        std::cout << "Client [" << self->m_id << "] received: " << msg << std::endl;
                        self->m_dispatcher->handle_cmd(msg);
                    } else {
                        self->m_dispatcher->handle_binary(self->m_buffer);
                    }

                    self->m_buffer.consume(bytes_transferred);
                    self->read();
                } catch (const std::exception& e) {
                    std::cerr << "Client [" << self->m_id << "] error processing message: " << e.what() << std::endl;
                    // Continue reading despite error
                    self->m_buffer.consume(bytes_transferred);
                    self->read();
                } catch (...) {
                    std::cerr << "Client [" << self->m_id << "] unknown error processing message" << std::endl;
                    self->m_buffer.consume(bytes_transferred);
                    self->read();
                }
            } else {
                // Client disconnected or error occurred
                std::cout << "Client [" << self->m_id << "] disconnected: " << ec.message() << std::endl;
                self->m_server->remove_client(self->m_id);
            }
        }
    );
}
void Session::close() {
    if (m_ws && m_ws->is_open()) {
        boost::system::error_code ec;
        m_ws->close(boost::beast::websocket::close_code::normal, ec);
    }
}

void Session::send_text(uint8_t* data, size_t size) {
    if (m_ws && m_ws->is_open()) {
        try {
            m_ws->binary(false);
            m_ws->write(boost::asio::buffer(data, size));
        } catch (const std::exception& e) {
            std::cerr << "Client [" << m_id << "] send_text error: " << e.what() << std::endl;
        }
    }
}
void Session::send_binary(uint8_t* data, size_t size) {
    if (m_ws && m_ws->is_open()) {
        try {
            m_ws->binary(true);
            m_ws->write(boost::asio::buffer(data, size));
        } catch (const std::exception& e) {
            std::cerr << "Client [" << m_id << "] send_binary error: " << e.what() << std::endl;
        }
    }
}
