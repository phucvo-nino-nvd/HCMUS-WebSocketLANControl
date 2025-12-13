#include "modules/file.hpp"
#include "core/session.hpp"

File::File(Session* session) : m_session(session) {}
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
    std::ifstream ifs(filepath, std::ios::binary);
    if (!ifs) return;

    std::string filename =
        std::filesystem::path(filepath).filename().string();

    ifs.seekg(0, std::ios::end);
    uint64_t filesize = ifs.tellg();
    ifs.seekg(0, std::ios::beg);

    uint32_t name_len = (uint32_t)filename.size();

    std::vector<uint8_t> header(4 + 8 + name_len);
    memcpy(header.data(), &name_len, 4);
    memcpy(header.data() + 4, &filesize, 8);
    memcpy(header.data() + 12, filename.data(), name_len);

    m_session->send_binary(header.data(), header.size());
        constexpr size_t CHUNK = 32 * 1024;
    std::vector<uint8_t> buffer(CHUNK);

    while (ifs) {
        ifs.read((char*)buffer.data(), buffer.size());
        size_t n = ifs.gcount();
        if (n > 0) {
            m_session->send_binary(buffer.data(), n);
        }
    }
}
void File::list_directory(const std::string& dirpath) {
    std::string output;
    for (const auto& entry : std::filesystem::directory_iterator(dirpath)) {
        output += entry.path().string();
        output += (entry.is_directory() ? " [DIR]\n" : " [FILE]\n");
    }
    m_session->send_text((uint8_t*)output.c_str(), output.size());
}

void File::create_file(const std::string& filepath) {
    std::ofstream ofs(filepath);
    if (ofs) ofs.close();
    
    std::string msg = "File created: " + filepath + "\n";
    m_session->send_text((uint8_t*)msg.c_str(), msg.size());
}
void File::delete_file(const std::string& filepath) {
    if (std::remove(filepath.c_str()) == 0) {
        std::string msg = "File deleted: " + filepath + "\n";
        m_session->send_text((uint8_t*)msg.c_str(), msg.size());
    } else {
        std::string msg = "Failed to delete file: " + filepath + "\n";
        m_session->send_text((uint8_t*)msg.c_str(), msg.size());
    }
}

// file upload helper
void File::load_file(const boost::beast::flat_buffer& buffer) {
    if (!m_ofs.is_open()) return;

    size_t to_write = std::min(m_remaining_bytes, buffer.size());
    m_ofs.write((const char*)buffer.data().data(), to_write);
    m_remaining_bytes -= to_write;

    if (m_remaining_bytes == 0) m_ofs.close();
}
// file upload helper
size_t File::get_remaining_bytes() {
    return m_remaining_bytes;
}