#include "core/pubsub_broker.hpp"
#include "core/session.hpp"
#include <iostream>
#include <algorithm>

PubSubBroker* PubSubBroker::s_instance = nullptr;

PubSubBroker& PubSubBroker::get_instance() {
    static PubSubBroker instance;
    return instance;
}
void PubSubBroker::subscribe(const std::string& topic, const std::shared_ptr<Session>& session) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto& subscribers = m_subscribers[topic];
    
    // Avoid duplicate subscriptions
    for (const auto& weak_sess : subscribers) {
        if (auto shared_sess = weak_sess.lock()) {
            if (shared_sess.get() == session.get()) {
                return; // Already subscribed
            }
        }
    }
    subscribers.push_back(session);
}
void PubSubBroker::unsubscribe(const std::string& topic, const std::shared_ptr<Session>& session) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_subscribers.find(topic);
    if (it != m_subscribers.end()) {
        auto& subscribers = it->second;
        subscribers.erase(
            std::remove_if(subscribers.begin(), subscribers.end(),
                [session](const std::weak_ptr<Session>& weak_sess) {
                    auto shared_sess = weak_sess.lock();
                    return !shared_sess || shared_sess.get() == session.get();
                }),
            subscribers.end()
        );
    }
}
void PubSubBroker::publish(const std::string& topic, const uint8_t* data, size_t size, bool is_text) {
    std::vector<std::shared_ptr<Session>> alive;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_subscribers.find(topic);
        if (it != m_subscribers.end()) {
            auto& subscribers = it->second;
            for (auto it = subscribers.begin(); it != subscribers.end(); ) {
                if (auto session = it->lock()) {
                    alive.push_back(session);
                    ++it;
                } else {
                    it = subscribers.erase(it); // Remove expired weak_ptr
                }
            }
        }
    }
    for (auto& session : alive) session->on_notify(data, size, is_text);
}
int PubSubBroker::subscriber_count(const std::string& topic) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_subscribers.find(topic);
    if (it == m_subscribers.end()) return 0;

    int count = 0;
    for (auto& w : it->second)
        if (w.lock()) ++count;
    return count;
}