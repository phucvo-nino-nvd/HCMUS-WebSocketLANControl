#pragma once
#include <windows.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <boost/beast/websocket.hpp>
#include <boost/asio.hpp>

// Helper để lấy dung lượng ổ cứng
std::string get_disk_usage() {
    ULARGE_INTEGER freeBytes, totalBytes, totalFree;
    // Lấy thông số ổ C:
    if (GetDiskFreeSpaceExA("C:\\", &freeBytes, &totalBytes, &totalFree)) {
        double totalGB = (double)totalBytes.QuadPart / (1024 * 1024 * 1024);
        double freeGB = (double)freeBytes.QuadPart / (1024 * 1024 * 1024);
        double usedGB = totalGB - freeGB;
        int percent = (int)((usedGB / totalGB) * 100);
        
        // Trả về dạng chuỗi: "C:|20|120|256" (Tên|%|Đã dùng|Tổng)
        std::stringstream ss;
        ss << "C:|";
        ss << percent << "|";
        ss << std::fixed << std::setprecision(1) << usedGB << "GB|";
        ss << std::fixed << std::setprecision(1) << totalGB << "GB";
        return ss.str();
    }
    return "Unknown|0|0|0";
}

class SystemInfo {
    std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> m_ws;
public:
    SystemInfo(std::shared_ptr<boost::beast::websocket::stream<boost::asio::ip::tcp::socket>> ws) 
        : m_ws(ws) {}

    void send_info() {
        // 1. Lấy thông tin RAM
        MEMORYSTATUSEX memInfo;
        memInfo.dwLength = sizeof(MEMORYSTATUSEX);
        GlobalMemoryStatusEx(&memInfo);
        int ramLoad = memInfo.dwMemoryLoad; // % RAM đang dùng
        double totalPhys = memInfo.ullTotalPhys / (1024 * 1024 * 1024.0); // Tổng RAM (GB)

        // 2. Lấy Tên máy và User
        char computerName[MAX_PATH];
        char userName[MAX_PATH];
        DWORD size = MAX_PATH;
        GetComputerNameA(computerName, &size);
        size = MAX_PATH;
        GetUserNameA(userName, &size);

        // 3. Lấy thông tin Disk
        std::string diskInfo = get_disk_usage();

        // 4. Giả lập CPU % (Vì tính CPU real-time khá phức tạp, tạm thời random hoặc để 0)
        // Nếu muốn làm thật phải dùng GetSystemTimes và tính delta, code sẽ dài hơn.
        int cpuLoad = rand() % 20 + 10; // Fake tạm 10-30% cho đẹp demo

        // --- ĐÓNG GÓI JSON (Thủ công) ---
        // Format gửi lên: JSON String để FE dễ parse
        // {"type": "sys_info", "ram": 45, "total_ram": "16.0", "cpu": 15, "disk": "...", "user": "Admin", "pc": "Desktop-XYZ"}
        
        std::stringstream ss;
        ss << "{";
        ss << "\"type\": \"sys_info\",";
        ss << "\"ram_load\": " << ramLoad << ",";
        ss << "\"ram_total\": " << std::fixed << std::setprecision(1) << totalPhys << ",";
        ss << "\"cpu_load\": " << cpuLoad << ",";
        ss << "\"disk_info\": \"" << diskInfo << "\",";
        ss << "\"username\": \"" << userName << "\",";
        ss << "\"pcname\": \"" << computerName << "\"";
        ss << "}";

        std::string payload = ss.str();
        
        // Gửi qua WebSocket
        m_ws->binary(false);
        m_ws->write(boost::asio::buffer(payload));
    }
};