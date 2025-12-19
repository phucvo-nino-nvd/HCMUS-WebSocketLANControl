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
}

Session::~Session() {
    std::cout << "Client [" << m_id << "] session destroyed, data cleaned up." << std::endl;
}

void Session::init() {
    m_dispatcher = std::make_unique<Dispatcher>(shared_from_this());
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
    if (!m_ws || !m_ws->is_open()) return;
    
    auto self = shared_from_this();
    // CRITICAL: Copy data to shared_ptr to ensure lifetime
    auto buf = std::make_shared<std::vector<uint8_t>>(data, data + size);
    
    boost::asio::post(m_ws->get_executor(), [self, buf]() {
        if (!self->m_ws || !self->m_ws->is_open()) return;
        
        self->m_ws->binary(false);
        self->m_ws->async_write(
            boost::asio::buffer(*buf),
            [self, buf](boost::system::error_code ec, std::size_t) {
                if (ec) {
                    std::cerr << "Client [" << self->m_id << "] send_text error: " 
                              << ec.message() << std::endl;
                }
            }
        );
    });
}

void Session::send_binary(uint8_t* data, size_t size) {
    if (!m_ws || !m_ws->is_open()) return;
    
    auto self = shared_from_this();
    // CRITICAL: Copy data to shared_ptr to ensure lifetime
    auto buf = std::make_shared<std::vector<uint8_t>>(data, data + size);
    
    boost::asio::post(m_ws->get_executor(), [self, buf]() {
        if (!self->m_ws || !self->m_ws->is_open()) return;
        
        self->m_ws->binary(true);
        self->m_ws->async_write(
            boost::asio::buffer(*buf),
            [self, buf](boost::system::error_code ec, std::size_t) {
                if (ec) {
                    std::cerr << "Client [" << self->m_id << "] send_binary error: " 
                              << ec.message() << std::endl;
                }
            }
        );
    });
}

void Session::on_notify(const uint8_t* data, size_t size, const int type) {
    try {
        if (type == 0) {
            send_text(const_cast<uint8_t*>(data), size);
        } else if (type == 1) {
            send_binary(const_cast<uint8_t*>(data), size);  // ✅ FIX: Gọi đúng hàm
        }
    } catch (const std::exception& e) {
        std::cerr << "Client [" << m_id << "] on_notify error: " << e.what() << std::endl;
    }
}