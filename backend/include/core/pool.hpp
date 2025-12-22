#pragma once
#include <boost/beast/core/flat_buffer.hpp>
#include <thread>
#include <vector>
#include <queue>
#include <condition_variable>
#include <mutex>
#include <functional>
#include <atomic>
#include <unordered_map>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class Pool {
    struct Task {
        std::weak_ptr<Session> session;
        bool is_text;
        std::string cmd;
        std::vector<uint8_t> data;
    };

    std::queue<Task> m_tasks;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::vector<std::thread> m_workers;
    std::atomic<bool> m_running;

public:
    Pool();
    ~Pool();

public:
    void start(size_t count);
    void stop();

public:
    void enqueue_text(std::weak_ptr<Session> session, const std::string& cmd);
    void enqueue_binary(std::weak_ptr<Session> session, std::vector<uint8_t> data);

private:
    void worker_thread();
    void process_task(const Task& task);
};

    