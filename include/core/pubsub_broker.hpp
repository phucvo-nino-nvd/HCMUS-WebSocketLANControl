#pragma once
#include <unordered_map>
#include <vector>
#include <string>
#include <mutex>
#include <memory>

class Session; // Forward declaration
class PubSubBroker {
private:
    std::unordered_map<std::string, std::vector<std::weak_ptr<Session>>> m_subscribers;
    std::mutex m_mutex;

    static PubSubBroker* s_instance;

public:
    static PubSubBroker& get_instance();
    // Set the per-server instance (server should call this during initialization)
    static void set_instance(PubSubBroker* inst);
    void subscribe(const std::string& topic, Session* session);
    void unsubscribe(const std::string& topic, Session* session);
    void publish(const std::string& topic, const uint8_t* data, size_t size, const int type);
    int subscriber_count(const std::string& topic);
};