#include "app/application.hpp"

int main(int argc, char** argv) {
    alya::Application app;
    if (!app.init(argc, argv)) {
        return 1;
    }
    app.run();
    app.shutdown();
    return 0;
}
