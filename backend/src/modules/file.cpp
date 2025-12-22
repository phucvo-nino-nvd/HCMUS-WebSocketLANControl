#include "modules/file.hpp"
#include "core/session.hpp"
#include <chrono>
#include <thread>

File::File() : m_remaining_bytes(0) {}
File::~File() {
    if (m_ofs.is_open()) m_ofs.close();
}

void File::start(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) {}
void File::stop(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) {}
void File::run(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) {
    // List command - can work without args (defaults to drives)
    if (sub_action == "list") {
        std::string path = args.empty() ? "" : args[0];
        list_directory(session, path);
        return;
    }
    
    if (sub_action.empty() || args.empty()) return;

    if (sub_action == "upload")         upload_file(session, args);
    else if (sub_action == "download")  download_file(session, args[0]);
    else if (sub_action == "create")    create_file(session, args[0]);
    else if (sub_action == "delete")    delete_file(session, args[0]);
}

// -------------------------------- PRIVATE METHODS --------------------------------

void File::upload_file(std::shared_ptr<Session> session, const std::vector<std::string>& args) {
    if (args.size() < 2) return;
    
    std::string filepath = args.empty() ? "uploaded_file.bin" : args[0];
    m_ofs.open(filepath, std::ios::binary);
    if (!m_ofs) return;

    m_remaining_bytes = std::stoull(args[1]);
}
void File::download_file(std::shared_ptr<Session> session, const std::string& filepath) {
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

    session->send_binary(header.data(), header.size());
        constexpr size_t CHUNK = 32 * 1024;
    std::vector<uint8_t> buffer(CHUNK);

    while (ifs) {
        ifs.read((char*)buffer.data(), buffer.size());
        size_t n = ifs.gcount();
        if (n > 0) {
            session->send_binary(buffer.data(), n);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}
void File::list_directory(std::shared_ptr<Session> session, const std::string& dirpath) {
    std::ostringstream json;
    json << "file_list:{\"path\":\"";
    
    // Escape backslashes in path
    for (char c : dirpath) {
        if (c == '\\') json << "\\\\";
        else if (c == '"') json << "\\\"";
        else json << c;
    }
    json << "\",\"files\":[";
    
    bool first = true;
    
    // If path is empty, list available drives (Windows)
    if (dirpath.empty()) {
#ifdef _WIN32
        DWORD drives = GetLogicalDrives();
        for (char letter = 'A'; letter <= 'Z'; ++letter) {
            if (drives & (1 << (letter - 'A'))) {
                if (!first) json << ",";
                first = false;
                
                std::string drivePath = std::string(1, letter) + ":\\";
                json << "{\"name\":\"" << letter << ":\\\\\"";
                json << ",\"path\":\"" << letter << ":\\\\\"";
                json << ",\"is_directory\":true,\"size\":0}";
            }
        }
#endif
        json << "]}";
        std::string result = json.str();
        session->send_text((uint8_t*)result.c_str(), result.size());
        return;
    }
    
    try {
        for (const auto& entry : std::filesystem::directory_iterator(dirpath)) {
#ifdef _WIN32
            // Skip hidden/system files
            DWORD attrs = GetFileAttributesA(entry.path().string().c_str());

            if (attrs == INVALID_FILE_ATTRIBUTES ||
                (attrs & FILE_ATTRIBUTE_HIDDEN) ||
                (attrs & FILE_ATTRIBUTE_SYSTEM)) {
                continue;
            }
#endif
            if (!first) json << ",";
            first = false;
            
            std::string name = entry.path().filename().string();
            std::string fullpath = entry.path().string();
            bool is_dir = entry.is_directory();
            uint64_t size = 0;
            
            if (!is_dir) {
                try { size = std::filesystem::file_size(entry.path()); } catch (...) {}
            }
            
            json << "{\"name\":\"";
            for (char c : name) {
                if (c == '\\') json << "\\\\";
                else if (c == '"') json << "\\\"";
                else json << c;
            }
            json << "\",\"path\":\"";
            for (char c : fullpath) {
                if (c == '\\') json << "\\\\";
                else if (c == '"') json << "\\\"";
                else json << c;
            }
            json << "\",\"is_directory\":" << (is_dir ? "true" : "false");
            json << ",\"size\":" << size << "}";
        }
    } catch (const std::exception& e) {
        std::string error = "file_list:{\"error\":\"" + std::string(e.what()) + "\",\"files\":[]}";
        session->send_text((uint8_t*)error.c_str(), error.size());
        return;
    }
    
    json << "]}";
    std::string result = json.str();
    session->send_text((uint8_t*)result.c_str(), result.size());
}
void File::create_file(std::shared_ptr<Session> session, const std::string& filepath) {
    std::ofstream ofs(filepath);
    bool ok = ofs.good();
    if (ofs) ofs.close();
    
    std::string msg = ok 
        ? "file_create:{\"success\":true,\"path\":\"" + filepath + "\"}"
        : "file_create:{\"success\":false,\"error\":\"Failed to create\"}";
    session->send_text((uint8_t*)msg.c_str(), msg.size());
}
void File::delete_file(std::shared_ptr<Session> session, const std::string& filepath) {
    std::error_code ec;
    bool success = false;
    
    if (std::filesystem::is_directory(filepath)) {
        success = std::filesystem::remove_all(filepath, ec) > 0;
    } else {
        success = std::filesystem::remove(filepath, ec);
    }
    
    std::ostringstream json;
    json << "file_delete:{\"success\":" << (success ? "true" : "false");
    if (success) {
        json << ",\"path\":\"";
        for (char c : filepath) {
            if (c == '\\') json << "\\\\";
            else if (c == '"') json << "\\\"";
            else json << c;
        }
        json << "\"";
    } else {
        json << ",\"error\":\"" << ec.message() << "\"";
    }
    json << "}";
    
    std::string result = json.str();
    session->send_text((uint8_t*)result.c_str(), result.size());
}

// file upload helper
void File::load_file(const std::vector<uint8_t>& data) {
    if (!m_ofs.is_open()) return;

    size_t to_write = std::min(m_remaining_bytes, data.size());
    m_ofs.write((const char*)data.data(), to_write);
    m_remaining_bytes -= to_write;

    if (m_remaining_bytes == 0) m_ofs.close();
}
// file upload helper
size_t File::get_remaining_bytes() {
    return m_remaining_bytes;
}