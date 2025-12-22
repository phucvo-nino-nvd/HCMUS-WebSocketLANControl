#pragma once
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <memory>

#include "common/iprocess.hpp"

class Session; // Forward declaration
class SystemInfo : public IProcess {
public:
    SystemInfo();
    ~SystemInfo();
public:
    void start(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void stop(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;
    void run(std::shared_ptr<Session> session, const std::string& sub_action, const std::vector<std::string>& args) override;

private:
    static ULONGLONG FileTimeToULL(const FILETIME& ft);
    int get_ram_usage() const;
    double get_ram_total() const;
    int get_cpu_usage() const;
    std::string get_cpu_name() const;
    std::string get_disk_usage() const;
    std::string get_username() const;
    std::string get_pcname() const;
};