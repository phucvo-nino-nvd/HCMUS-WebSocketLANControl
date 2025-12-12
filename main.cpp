#include "core/server.hpp"

int main() {
    Server server(8080);
    server.start();
    server.run();
    server.block();
}