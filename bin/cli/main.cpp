#include <iostream>
#include <string>
#include <vector>

#include "itmoloops.h"

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cout << "usage: itmoloops <score.txt> [--samples-dir <dir>] <out.wav>\n";
        return 1;
    }

    std::string samples_dir;
    std::vector<std::string> positional;

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];

        if (a == "--samples-dir") {
            if (i + 1 >= argc) {
                std::cerr << "error: --samples-dir requires a value\n";
                return 1;
            }
            samples_dir = argv[++i];
            continue;
        }

        if (a == "--help" || a == "-h") {
            std::cout << "usage: itmoloops <score.txt> [--samples-dir <dir>] <out.wav>\n";
            return 0;
        }

        positional.push_back(a);
    }

    if (positional.size() != 2) {
        std::cerr << "error: expected <score> and <out.wav>\n";
        return 1;
    }

    itmoloops::RenderConfig cfg;
    cfg.samples_dir = samples_dir;

    return itmoloops::RenderToFile(positional[0], positional[1], cfg);
}