#pragma once
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32

#include <winsock2.h>
#include <windows.h>
#endif
#include <sstream>
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <memory>
#include <boost/beast/core/flat_buffer.hpp>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class File : public IProcess {
    std::weak_ptr<Session> m_session;

    size_t m_remaining_bytes;
    std::ofstream m_ofs;
public:
    File(std::weak_ptr<Session> session);
    ~File();
public:
    void start(const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(const std::string& sub_action, const std::vector<std::string>& args) override;
private:
    void upload_file(const std::vector<std::string>& args);
    void download_file(const std::string& filepath);
    void list_directory(const std::string& dirpath);
    void create_file(const std::string& filepath);
    void delete_file(const std::string& filepath);
public:
    void load_file(const boost::beast::flat_buffer& buffer);
    size_t get_remaining_bytes();
};