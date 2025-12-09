#pragma once
#include <windows.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>

// Get disk usage of C: drive
std::string get_disk_usage() {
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

// Convert FILETIME to ULONGLONG
static ULONGLONG FileTimeToULL(const FILETIME& ft) {
    return (((ULONGLONG)ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

// Get CPU usage percentage
int get_cpu_usage() {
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


class SystemInfo {
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;

public:
    SystemInfo(std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> ws)
        : m_ws(ws) {}

    void send_info() {

        // 1. RAM
        MEMORYSTATUSEX memInfo;
        memInfo.dwLength = sizeof(MEMORYSTATUSEX);
        GlobalMemoryStatusEx(&memInfo);

        int ramLoad = memInfo.dwMemoryLoad;
        double totalPhys = memInfo.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);

        // 2. PC Name + Username
        char computerName[MAX_PATH];
        char userName[MAX_PATH];
        DWORD size = MAX_PATH;

        GetComputerNameA(computerName, &size);
        size = MAX_PATH;
        GetUserNameA(userName, &size);

        // 3. Disk info
        std::string diskInfo = get_disk_usage();

        // 4. CPU realtime
        int cpuLoad = get_cpu_usage();

        // 5. Build JSON
        std::stringstream ss;
        ss << "{";
        ss << "\"type\":\"sys_info\",";
        ss << "\"ram_load\":" << ramLoad << ",";
        ss << "\"ram_total\":" << std::fixed << std::setprecision(1) << totalPhys << ",";
        ss << "\"cpu_load\":" << cpuLoad << ",";
        ss << "\"disk_info\":\"" << diskInfo << "\",";
        ss << "\"username\":\"" << userName << "\",";
        ss << "\"pcname\":\"" << computerName << "\"";
        ss << "}";

        std::string payload = ss.str();

        // 6. Send via WebSocket
        m_ws->binary(false);
        m_ws->write(boost::asio::buffer(payload));
    }
};
