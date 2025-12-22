#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <sstream>
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <memory>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class File : public IProcess {
    size_t m_remaining_bytes;
    std::ofstream m_ofs;
public:
    File();
    ~File();
public:
    void start(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;

private:

    void upload_file(std::shared_ptr<Session> session, const std::vector<std::string>& args);
    void download_file(std::shared_ptr<Session> session, const std::string& filepath);
    void list_directory(std::shared_ptr<Session> session, const std::string& dirpath);
    void create_file(std::shared_ptr<Session> session, const std::string& filepath);
    void delete_file(std::shared_ptr<Session> session, const std::string& filepath);
public:
    void load_file(const std::vector<uint8_t>& data);
    size_t get_remaining_bytes();
};