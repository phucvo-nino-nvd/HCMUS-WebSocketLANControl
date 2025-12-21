#pragma once
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <memory>
#include <deque>

class Dispatcher;
class Server;

class File;

struct QueuedMessage {
    std::shared_ptr<std::vector<uint8_t>> payload;
    bool is_binary;
};
enum class MODE {
    FILE_UPLOAD,
    MKCONTROL,
    NONE
};

// Manages a single client session
class Session : public std::enable_shared_from_this<Session> {

    int m_id;
    std::shared_ptr<Server> m_server;
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
    boost::beast::flat_buffer m_buffer;

    std::deque<QueuedMessage> m_write_queue;

    MODE m_mode = MODE::NONE;
    
public:
    Session(int id, std::shared_ptr<Server> server, boost::asio::ip::tcp::socket socket);
    ~Session();
    
    int get_id() const;
    
    MODE get_mode() const;
    void set_mode(MODE mode);
    
    void start();
    void read();
    void close();

    void send_text(const uint8_t* data, size_t size);
    void send_binary(const uint8_t* data, size_t size);

    bool is_open() const; // For pubsub checks
private:
    void do_write();
};
