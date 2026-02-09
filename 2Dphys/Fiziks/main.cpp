#include "App.h"
#include <iostream>

int main() {
    try {
        App app(1280, 768, "2D Platformer Engine");
        app.run();
    }
    catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return -1;
    }

    return 0;
}