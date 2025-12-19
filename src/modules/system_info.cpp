#include "modules/system_info.hpp"
#include "core/session.hpp"

SystemInfo::SystemInfo(std::weak_ptr<Session> session) : m_session(session) {}
SystemInfo::~SystemInfo() {}

void SystemInfo::start(const std::string& sub_action, const std::vector<std::string>& args) {}
void SystemInfo::stop(const std::string& sub_action, const std::vector<std::string>& args) {}
void SystemInfo::run(const std::string& sub_action, const std::vector<std::string>& args) {
    auto session = m_session.lock();
    if (!session) return;

    if (sub_action.empty()) return;

    if (sub_action == "getall") {
        // Build JSON
        std::stringstream ss;
        ss << "{";
        ss << "\"type\":\"sys_info\",";
        ss << "\"ram_load\":" << get_ram_usage() << ",";
        ss << "\"ram_total\":" << std::fixed << std::setprecision(1) << get_ram_total() << ",";
        ss << "\"cpu_load\":" << get_cpu_usage() << ",";
        ss << "\"cpu_name\":\"" << get_cpu_name() << "\",";
        ss << "\"disk_info\":\"" << get_disk_usage() << "\",";
        ss << "\"username\":\"" << get_username() << "\",";
        ss << "\"pcname\":\"" << get_pcname() << "\"";
        ss << "}";
        
        std::string payload = ss.str();
        session->send_text((uint8_t*)payload.c_str(), payload.size());
    }
    else if (sub_action == "get" && args.size()) {
        std::string param = args[0];
        std::string payload;

        if (param == "ram_load")        payload = std::to_string(get_ram_usage());
        else if (param == "ram_total")  payload = std::to_string(get_ram_total());
        else if (param == "cpu_load")   payload = std::to_string(get_cpu_usage());
        else if (param == "cpu_name")   payload = get_cpu_name();
        else if (param == "disk_info")  payload = get_disk_usage();
        else if (param == "username")   payload = get_username();
        else if (param == "pcname")     payload = get_pcname();

        session->send_text((uint8_t*)payload.c_str(), payload.size());
    }
}

// -------------------------------- PRIVATE METHODS --------------------------------

ULONGLONG SystemInfo::FileTimeToULL(const FILETIME& ft) {
    return (((ULONGLONG)ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

// Get RAM usage percentage
int SystemInfo::get_ram_usage() const {
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    GlobalMemoryStatusEx(&memInfo);
    return (int)memInfo.dwMemoryLoad;
}

// Get total RAM in GB
double SystemInfo::get_ram_total() const {
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    GlobalMemoryStatusEx(&memInfo);
    return memInfo.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
}

// Get CPU usage percentage
int SystemInfo::get_cpu_usage() const {
    static ULONGLONG lastIdle = 0, lastKernel = 0, lastUser = 0;
    static bool first = true;

    FILETIME idleT, kernelT, userT;
    GetSystemTimes(&idleT, &kernelT, &userT);

    ULONGLONG idle   = FileTimeToULL(idleT);
    ULONGLONG kernel = FileTimeToULL(kernelT);
    ULONGLONG user   = FileTimeToULL(userT);

    if (first) {
        first = false;
        lastIdle = idle;
        lastKernel = kernel;
        lastUser = user;
        return 0;
    }

    ULONGLONG idleDiff   = idle   - lastIdle;
    ULONGLONG kernelDiff = kernel - lastKernel;
    ULONGLONG userDiff   = user   - lastUser;

    lastIdle = idle;
    lastKernel = kernel;
    lastUser = user;

    ULONGLONG total = kernelDiff + userDiff;
    if (total == 0) return 0;

    double cpu = (1.0 - ((double)idleDiff / total)) * 100.0;
    return (int)cpu;
}

// Get CPU name
std::string SystemInfo::get_cpu_name() const {
    HKEY hKey;
    char cpuName[256] = {0};
    DWORD size = sizeof(cpuName);

    if (RegOpenKeyExA(
            HKEY_LOCAL_MACHINE,
            "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
            0,
            KEY_READ,
            &hKey) == ERROR_SUCCESS) {

        RegQueryValueExA(
            hKey,
            "ProcessorNameString",
            nullptr,
            nullptr,
            (LPBYTE)cpuName,
            &size);

        RegCloseKey(hKey);
        return std::string(cpuName);
    }

    return "Unknown CPU";
}

// Get disk usage of C: drive
std::string SystemInfo::get_disk_usage() const {
    ULARGE_INTEGER freeBytes, totalBytes, totalFree;
    if (GetDiskFreeSpaceExA("C:\\", &freeBytes, &totalBytes, &totalFree)) {

        double totalGB = (double)totalBytes.QuadPart / (1024 * 1024 * 1024);
        double freeGB  = (double)freeBytes.QuadPart / (1024 * 1024 * 1024);
        double usedGB  = totalGB - freeGB;

        int percent = (int)((usedGB / totalGB) * 100);

        std::stringstream ss;
        ss << "C:|";
        ss << percent << "|";
        ss << std::fixed << std::setprecision(1) << usedGB << "GB|";
        ss << std::fixed << std::setprecision(1) << totalGB << "GB";
        return ss.str();
    }
    return "Unknown|0|0|0";
}

// Get username
std::string SystemInfo::get_username() const {
    char userName[MAX_PATH];
    DWORD size = MAX_PATH;
    GetUserNameA(userName, &size);
    return std::string(userName);
}

// Get PC name
std::string SystemInfo::get_pcname() const {
    char computerName[MAX_PATH];
    DWORD size = MAX_PATH;
    GetComputerNameA(computerName, &size);
    return std::string(computerName);
}
