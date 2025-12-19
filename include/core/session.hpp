#pragma once
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <memory>
#include <deque>
#include <vector>
#include <mutex>

class Dispatcher;
class Server;

struct Task {
    std::shared_ptr<std::vector<uint8_t>> data;
    bool is_text;
};
// Manages a single client session
class Session : public std::enable_shared_from_this<Session> {
    int m_id;
    Server* m_server;
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
    boost::beast::flat_buffer m_buffer;
    std::unique_ptr<Dispatcher> m_dispatcher;

    std::deque<Task> m_queue;
    std::mutex m_queue_mtx;
    bool m_writing{ false };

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
    void on_notify(const uint8_t* data, size_t size, bool is_text);

    void enqueue(const uint8_t* data, size_t size, bool is_text);
    void do_write();
    void on_write(boost::beast::error_code ec, std::size_t bytes_transferred);
};
