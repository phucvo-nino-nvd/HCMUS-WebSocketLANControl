#include "core/server.hpp"

int main() {
    Server server(8080);
    server.run();  // Server chạy mãi mãi, hỗ trợ nhiều client
    return 0;
}