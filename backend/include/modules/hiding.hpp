#pragma once
#include <windows.h>
#include <string>
#include <shlobj.h>

class Hiding {
public:
    static void InstallToStartup(const std::string& appName);
    static void HideConsole();
    static bool CheckAndMove(const std::string& folderName, const std::string& fileName);
};