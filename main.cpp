#include "tasks.hpp"

#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

int parseInteger(std::string_view text, int minimum, int maximum) {
    int value{};
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    // Проверяем, что вся строка прочитана как целое число и оно в допустимых границах
    if (error != std::errc{} || end != text.data() + text.size()
        || value < minimum || value > maximum) {
        throw std::invalid_argument("Invalid integer: " + std::string(text)
            + " (expected " + std::to_string(minimum) + ".." + std::to_string(maximum) + ")");
    }
    return value;
}

int main(int argc, char* argv[]) {
    if (argc < 3 || std::string_view(argv[1]) != "--task") {
        std::cout << "Usage:\n"
                  << "  lab4 --task 1 [threads [steps [rounds]]]\n"
                  << "  lab4 --task 2 < input.txt\n"
                  << "  lab4 --task 2 --generate count threads\n"
                  << "  lab4 --task 3 [meals]\n";
        return argc == 1 ? 0 : 1;
    }

    try {
        // После --task и номера идут параметры выбранного задания
        std::vector<std::string_view> options(argv + 3, argv + argc);
        switch (parseInteger(argv[2], 1, 3)) {
            case 1: return runTask1(options);
            case 2: return runTask2(options);
            case 3: return runTask3(options);
        }
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
    }
    return 1;
}
