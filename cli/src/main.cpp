#include <iostream>
#include <string>
#include <vector>

#include "args.h"

int main(int argc, char** argv) {
    auto opts = parse_args(std::vector<std::string>(argv + 1, argv + argc));
    if (!opts) {
        std::cerr << "usage: search [--server URL] QUERY\n";
        return 2;
    }
    std::cout << "query: " << opts->query << "\nserver: " << opts->server << "\n";
    return 0;
}
