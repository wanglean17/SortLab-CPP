// sortlab_cli — console benchmark runner (stage 1 stub).
// Verifies that the executable links against sortlab_core.

#include <cstdio>
#include <iostream>
#include <string_view>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "core/ArrayGenerator.h"

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--help") {
            std::cout << "sortlab_cli — консольный бенчмаркер SortLab (заглушка этапа 1)\n";
            return 0;
        }
    }

    sortlab::GeneratorConfig config;
    config.size = 16;
    config.minValue = -50;
    config.maxValue = 50;
    config.distribution = sortlab::ArrayDistribution::Random;

    std::cout << "SortLab CLI 0.1.0 — пример массива (seed " << config.seed << "):\n";
    for (const auto& item : sortlab::ArrayGenerator::generate(config)) {
        std::cout << item.value << ' ';
    }
    std::cout << '\n';
    return 0;
}
