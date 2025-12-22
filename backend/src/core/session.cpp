#include "core/session.hpp"
#include "core/server.hpp"
#include "core/pool.hpp"

#include "modules/file.hpp"

#include <iostream>

Session::Session(int id, std::shared_ptr<Server> server, boost::asio::ip::tcp::socket socket)
    : m_id(id),
      m_server(server),
      m_ws(std::make_shared<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>>(std::move(socket))) {
}
Session::~Session() {
    std::cout << "Client [" << m_id << "] destroyed." << std::endl;
    close();
    m_server->remove_client(m_id);
}

int Session::get_id() const {
    return m_id;
}

MODE Session::get_mode() const {
    return m_mode;
}
void Session::set_mode(MODE mode) {
    m_mode = mode;
}

void Session::start() {
    auto self = shared_from_this();
    m_ws->async_accept(
        [self](boost::system::error_code ec) {
            if (!ec) {
                std::cout << "Client [" << self->m_id << "] WebSocket handshake completed." << std::endl;
                self->read();
            } else {
                std::cerr << "Client [" << self->m_id << "] WebSocket handshake failed: " << ec.message() << std::endl;
                self->m_server->remove_client(self->m_id);
            }
        });
}
void Session::read() {
    auto self = shared_from_this();
    m_ws->async_read(
        m_buffer,
        [self](boost::system::error_code ec, std::size_t bytes_transferred) {
            if (!ec) {
                try {
                    if (self->m_ws->got_text()) {
                        std::string msg = boost::beast::buffers_to_string(self->m_buffer.data());
                        std::cout << "Client [" << self->m_id << "] received: " << msg << std::endl;

                        self->m_server->get_pool().enqueue_text(self, msg);
                    } 
                    else {
                        std::vector<uint8_t> data(
                            boost::asio::buffers_begin(self->m_buffer.data()),
                            boost::asio::buffers_end(self->m_buffer.data())
                        );
                        self->m_server->get_pool().enqueue_binary(self, std::move(data));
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
                std::cerr << "Client [" << self->m_id << "] disconnected: " << ec.message() << std::endl;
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
    std::cout << "Client [" << m_id << "] connection closed." << std::endl;
}

void Session::send_text(const uint8_t* data, size_t size) {
    auto self = shared_from_this();
    auto payload = std::make_shared<std::vector<uint8_t>>(data, data + size);

    boost::asio::post(m_ws->get_executor(), [self, payload]() {
        bool write_in_progress = !self->m_write_queue.empty();
        self->m_write_queue.push_back({payload, false});
        if (!write_in_progress) {
            self->do_write();
        }
    });
}
void Session::send_binary(const uint8_t* data, size_t size) {
    auto self = shared_from_this();
    auto payload = std::make_shared<std::vector<uint8_t>>(data, data + size);

    boost::asio::post(m_ws->get_executor(), [self, payload]() {
        bool write_in_progress = !self->m_write_queue.empty();
        self->m_write_queue.push_back({payload, true}); // true = binary

        if (!write_in_progress) {
            self->do_write();
        }
    });
}
bool Session::is_open() const {
    return m_ws && m_ws->is_open();
}

void Session::do_write() {
    auto self = shared_from_this();
    auto& msg = m_write_queue.front();

    m_ws->binary(msg.is_binary);
    m_ws->async_write(
        boost::asio::buffer(*msg.payload),
        [self](boost::system::error_code ec, std::size_t /*bytes_transferred*/) {
            if (ec) {
                std::cerr << "Client [" << self->m_id << "] write error: " << ec.message() << std::endl;
                self->m_server->remove_client(self->m_id);
                return;
            }
            self->m_write_queue.pop_front();
            if (!self->m_write_queue.empty()) {
                self->do_write();
            }
        });
}