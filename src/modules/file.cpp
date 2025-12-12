#include "modules/file.hpp"
#include "core/server.hpp"

File::File(Server* server) : m_server(server) {}
File::~File() {}

void File::start(const std::string& sub_action, const std::vector<std::string>& args) {}
void File::stop(const std::string& sub_action, const std::vector<std::string>& args) {}
void File::run(const std::string& sub_action, const std::vector<std::string>& args) {
    if (sub_action.empty() || args.empty()) return;

    if (sub_action == "upload")         upload_file(args);
    else if (sub_action == "download")  download_file(args[0]);
    else if (sub_action == "list")      list_directory(args[0]);
    else if (sub_action == "create")    create_file(args[0]);
    else if (sub_action == "delete")    delete_file(args[0]);
}

// -------------------------------- PRIVATE METHODS --------------------------------

void File::upload_file(const std::vector<std::string>& args) {
    if (args.size() < 2) return;
    
    std::string filepath = args.empty() ? "uploaded_file.bin" : args[0];
    m_ofs.open(filepath, std::ios::binary);
    if (!m_ofs) return;

    m_remaining_bytes = std::stoull(args[1]);
}
void File::download_file(const std::string& filepath) {
    
}
void File::list_directory(const std::string& dirpath) {
    std::string output;
    for (const auto& entry : std::filesystem::directory_iterator(dirpath)) {
        output += entry.path().string();
        output += (entry.is_directory() ? " [DIR]\n" : " [FILE]\n");
    }
    m_server->send_text((uint8_t*)output.c_str(), output.size());
}

void File::create_file(const std::string& filepath) {
    std::ofstream ofs(filepath);
    if (ofs) ofs.close();
    
    std::string msg = "File created: " + filepath + "\n";
    m_server->send_text((uint8_t*)msg.c_str(), msg.size());
}
void File::delete_file(const std::string& filepath) {
    if (std::remove(filepath.c_str()) == 0) {
        std::string msg = "File deleted: " + filepath + "\n";
        m_server->send_text((uint8_t*)msg.c_str(), msg.size());
    } else {
        std::string msg = "Failed to delete file: " + filepath + "\n";
        m_server->send_text((uint8_t*)msg.c_str(), msg.size());
    }
}

void File::append_file(const std::string& filepath, std::vector<std::string>& buffer) {
    std::ofstream ofs(filepath, std::ios::app);
    if (!ofs) return;

    for (const auto& line : buffer) {
        ofs << line << "\n";
    }
    ofs.close();
}
void File::load_file(const boost::beast::flat_buffer& buffer) {
    if (!m_ofs.is_open()) return;

    size_t to_write = std::min(m_remaining_bytes, buffer.size());
    m_ofs.write((const char*)buffer.data().data(), to_write);
    m_remaining_bytes -= to_write;

    if (m_remaining_bytes == 0) m_ofs.close();
}
size_t File::get_remaining_bytes() {
    return m_remaining_bytes;
}