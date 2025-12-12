#include "modules/text_editor.hpp"
#include "core/server.hpp"
#include "modules/file.hpp"

TextEditor::TextEditor(Server* server)
    : m_server(server), m_fileprocess(new File(server)),
      m_running(false), m_curx(0), m_cury(0), is_capslock(false) {}
TextEditor::~TextEditor() {
    delete m_fileprocess;
}

void TextEditor::start(const std::string& sub_action, const std::vector<std::string>& args) {
    std::string m_filepath = sub_action;
    m_running = true;

    // Load file content into buffer
    m_fileprocess->create_file(m_filepath); // Ensure file exists
    
    boost::beast::flat_buffer buffer;

    // while (m_running) {

        
    // }
}
void TextEditor::stop(const std::string& sub_action, const std::vector<std::string>& args) {
    m_running = false;
}
void TextEditor::run(const std::string& sub_action, const std::vector<std::string>& args) {}

// ------------------------------- PRIVATE METHODS --------------------------------

char TextEditor::resolve_key(int vk, bool shift) {
    if (vk >= '0' && vk <= '9') {
        const char noShift[] = "0123456789";
        const char withShift[] = ")!@#$%^&*(";
        int idx = vk - '0';
        return shift ? withShift[idx] : noShift[idx];
    }
    char res = vk;
    if (vk >= 'A' && vk <= 'Z') {
        res = is_capslock ? (char)vk : (char)(vk + 32);
        if (shift) {
            if (is_capslock) res = (char)(vk + 32);
            else res = (char)vk;
        }
        return res;
    }

    switch (vk) {
        case VK_SPACE: return ' ';
        case VK_OEM_1: return shift ? ':' : ';';
        case VK_OEM_2: return shift ? '?' : '/';
        case VK_OEM_3: return shift ? '~' : '`';
        case VK_OEM_4: return shift ? '{' : '[';
        case VK_OEM_5: return shift ? '|' : '\\';
        case VK_OEM_6: return shift ? '}' : ']';
        case VK_OEM_7: return shift ? '"' : '\'';
        case VK_OEM_PLUS: return shift ? '+' : '=';
        case VK_OEM_COMMA: return shift ? '<' : ',';
        case VK_OEM_MINUS: return shift ? '_' : '-';
        case VK_OEM_PERIOD: return shift ? '>' : '.';
        default: return 0;
    }
}
void TextEditor::update_buffer(const std::string& cmd) {
    int vk = std::stoi(cmd);

    // Ensure cursor is within bounds
    if (m_cury >= m_buffer.size()) m_buffer.resize(m_cury + 1);
    if (m_curx > m_buffer[m_cury].size()) m_curx = m_buffer[m_cury].size();

    if (vk == VK_UP) {
        if (m_cury > 0) {
            m_cury--;
            if (m_curx > m_buffer[m_cury].size()) m_curx = m_buffer[m_cury].size();
        }
    }
    else if (vk == VK_DOWN) {
        if (m_cury + 1 < m_buffer.size()) {
            m_cury++;
            if (m_curx > m_buffer[m_cury].size()) m_curx = m_buffer[m_cury].size();
        }
    }
    else if (vk == VK_LEFT) {
        if (m_curx > 0) m_curx--;
        else if (m_cury > 0) {
            m_cury--;
            m_curx = m_buffer[m_cury].size();
        }
    }
    else if (vk == VK_RIGHT) {
        if (m_curx < m_buffer[m_cury].size()) {
            m_curx++;
        }
        else if (m_cury + 1 < m_buffer.size()) {
            // Move to start of next line
            m_cury++;
            m_curx = 0;
        }
    }
    else if (vk == VK_BACK) {
        if (m_curx > 0) {
            m_buffer[m_cury].erase(m_curx - 1, 1);
            m_curx--;
        }
        else if (m_cury > 0) {
            size_t prev_line_length = m_buffer[m_cury - 1].size();
            m_buffer[m_cury - 1] += m_buffer[m_cury];
            m_buffer.erase(m_buffer.begin() + m_cury);
            m_cury--;
            m_curx = prev_line_length;
        }
    }
    else if (vk == VK_DELETE) {
        if (m_curx < m_buffer[m_cury].size()) {
            m_buffer[m_cury].erase(m_curx, 1);
        }
        else if (m_cury + 1 < m_buffer.size()) {
            m_buffer[m_cury] += m_buffer[m_cury + 1];
            m_buffer.erase(m_buffer.begin() + m_cury + 1);
        }
    }
    else if (vk == VK_RETURN) {
        std::string new_line = m_buffer[m_cury].substr(m_curx);
        m_buffer[m_cury] = m_buffer[m_cury].substr(0, m_curx);
        m_buffer.insert(m_buffer.begin() + m_cury + 1, new_line);
        m_cury++;
        m_curx = 0;
    }
    else if (vk == VK_CAPITAL) {
        is_capslock = !is_capslock;
    }
    else if ((key_pressed[VK_CONTROL] && vk == 'X') || vk == VK_ESCAPE) {
        m_running = false;
    }
    else {
        bool shift = key_pressed[VK_SHIFT];
        char ch = resolve_key(vk, shift);
        if (ch != 0) {
            m_buffer[m_cury].insert(m_curx, 1, ch);
            m_curx++;
        }
    }
}

void TextEditor::stream_write() {
    m_fileprocess->append_file(m_filepath, m_buffer);
}
int TextEditor::execute_cmd(const std::string& sub_action, const std::vector<std::string>& args) {
    int vk = 0;
    if (sub_action == "KEYDOWN")    vk = std::stoi(args[0]);
    else if (sub_action == "KEYUP") vk = std::stoi(args[0]);

    return vk;
}