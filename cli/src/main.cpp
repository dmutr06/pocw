#include <iostream>
#include <string>
#include <vector>

#include "client.h"

int main(int argc, char** argv) {
    return run_cli(std::vector<std::string>(argv + 1, argv + argc), std::cout, std::cerr);
}
