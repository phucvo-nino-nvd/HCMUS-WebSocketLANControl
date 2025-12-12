#pragma once
#include <fstream>
#include <filesystem>
#include <boost/beast/core/flat_buffer.hpp>

#include "common/iprocess.hpp"

class Server; // Forward declaration
class File : public IProcess {
    Server* m_server;

    size_t m_remaining_bytes;
    std::ofstream m_ofs; // For file upload
public:
    File(Server* server);
    ~File();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
private:
    void upload_file(const std::vector<std::string>& args);
    void download_file(const std::string& filepath);
    void list_directory(const std::string& dirpath);
public:
    void create_file(const std::string& filepath);
    void delete_file(const std::string& filepath);
public:
    void append_file(const std::string& filepath, std::vector<std::string>& buffer);
    void load_file(const boost::beast::flat_buffer& buffer);
    size_t get_remaining_bytes();
};