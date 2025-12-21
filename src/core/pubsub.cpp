#include "core/pubsub.hpp"
#include "core/session.hpp"
#include <iostream>
#include <algorithm>

PubSub& PubSub::instance() {
    static PubSub ins;
    return ins;
}
void PubSub::subscribe(const std::string& topic, const std::shared_ptr<Session>& session) {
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
void PubSub::unsubscribe(const std::string& topic, const std::shared_ptr<Session>& session) {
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
void PubSub::publish(const std::string& topic, const uint8_t* data, size_t size, bool is_text) {
    std::vector<std::shared_ptr<Session>> alive;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_subscribers.find(topic);
        if (it != m_subscribers.end()) {
            auto& subscribers = it->second;
            for (auto it = subscribers.begin(); it != subscribers.end(); ) {
                if (auto session = it->lock()) {
                    if (!session->is_open()) {
                        it = subscribers.erase(it);
                        continue;
                    }
                    alive.push_back(session);
                    ++it;
                } else {
                    it = subscribers.erase(it); // Remove expired weak_ptr
                    std::cout << "Removed expired subscriber from topic: " << topic << std::endl;
                }
            }
        }
    }

    for (auto& session : alive) {
        if (is_text) session->send_text(data, size);
        else         session->send_binary(data, size);
    }
}
int PubSub::subscriber_count(const std::string& topic) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_subscribers.find(topic);
    if (it == m_subscribers.end()) return 0;

    int count = 0;
    for (auto& w : it->second)
        if (w.lock()) ++count;
    return count;
}