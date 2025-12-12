#pragma once
#include <string>
#include <vector>

#include "common/iprocess.hpp"

class Server; // Forward declaration
class File; // Forward declaration
class TextEditor : public IProcess {
    Server* m_server;
    File* m_fileprocess;
    std::vector<std::string> m_buffer;
    std::string m_filepath;
    bool m_running;

    size_t m_curx, m_cury;
    bool key_pressed[256] = { false };
    bool is_capslock;
public:
    TextEditor(Server* server);
    ~TextEditor();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
private:
    char resolve_key(int vk, bool shift);
private:
    void update_buffer(const std::string& cmd);
private:
    void stream_write();
    int execute_cmd(const std::string& sub_action, const std::vector<std::string>& args);
};
