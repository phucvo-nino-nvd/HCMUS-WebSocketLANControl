#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <fstream>
#include <boost/beast/core/flat_buffer.hpp>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class TextEditor : public IProcess {
    Session* m_session;
    std::vector<std::string> m_buffer;
    std::string m_filepath;
    
    size_t m_curx, m_cury;
public:
    bool key_pressed[256] = { false };
    bool is_capslock = false;
    bool is_selectall = false;
    bool m_running;
public:
    TextEditor(Session* session);
    ~TextEditor();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
private:
    char resolve_key(int vk, bool shift);
    void stream_write();
public:
    void update_buffer(const boost::beast::flat_buffer& buffer);
    bool is_running();
};
