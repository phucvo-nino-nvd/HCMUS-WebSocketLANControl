#include "core/pool.hpp"
#include "core/session.hpp"
#include "core/dispatcher.hpp"

#include <sstream>
#include <iostream>

Pool::Pool() : m_running(false) {}
Pool::~Pool() {
    stop();
}

void Pool::start(size_t count) {
    if (m_running) return; // Already running
    m_running = true;
    for (size_t i = 0; i < count; ++i) m_workers.emplace_back(&Pool::worker_thread, this);
}
void Pool::stop() {
    if (!m_running) return; // Already stopped
    m_running = false;
    m_cv.notify_all();
    for (auto& worker : m_workers) if (worker.joinable()) worker.join();
    m_workers.clear();
}

void Pool::enqueue_text(std::weak_ptr<Session> session, const std::string& cmd) {
    Task task;
    task.session = session;
    task.is_text = true;
    task.cmd = cmd;

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_tasks.push(std::move(task));
    }
    m_cv.notify_one();
}
void Pool::enqueue_binary(std::weak_ptr<Session> session, std::vector<uint8_t> data) {
    Task task;
    task.session = session;
    task.is_text = false;
    task.data = std::move(data);

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_tasks.push(std::move(task));
    }
    m_cv.notify_one();
}

// ------------------------------PRIVATE METHODS------------------------------

void Pool::worker_thread() {
    while (m_running) {
        Task task;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [this] { return !m_running || !m_tasks.empty(); });
            if (!m_running && m_tasks.empty()) return; // Exit thread
            task = std::move(m_tasks.front());
            m_tasks.pop();
        }
        // Check if session is still valid
        if (auto session = task.session.lock()) {
            process_task(task);
        }
    }
}
void Pool::process_task(const Task& task) {
    if (task.is_text) Dispatcher::instance().handle_cmd(task.session.lock(), task.cmd);
    else              Dispatcher::instance().handle_binary(task.session.lock(), task.data);
}