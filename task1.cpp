#include "primitive_benchmarks.hpp"
#include "tasks.hpp"
#include "workers.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {
using Microseconds = std::chrono::duration<double, std::micro>;

void race(int threads, int steps) {
    // Мьютекс и счётчик финишных мест общие для всех участников
    std::mutex output;
    int place = 0;

    runWorkers(threads, [&](int id) {
        std::mt19937 random(static_cast<unsigned>(id + 1));
        std::uniform_int_distribution<int> ascii(33, 126);
        std::uniform_int_distribution<int> delay(5, 20);
        // У каждого потока своя строка, её можно менять без блокировки
        std::string track;
        track.reserve(steps);

        for (int step = 0; step < steps; ++step) {
            // Пауза перед добавлением символа даёт другим потокам время сделать свой шаг
            std::this_thread::sleep_for(std::chrono::milliseconds(delay(random)));
            track.push_back(static_cast<char>(ascii(random)));
            // Блокировка защищает всю строку вывода и выдачу места на финише
            // На закрывающей скобке цикла lock_guard отпускает мьютекс
            std::lock_guard guard(output);
            std::cout << "Thread " << id + 1 << " [" << track
                      << std::string(steps - track.size(), '.') << ']';
            // Место выдаётся на последнем шаге в порядке захвата мьютекса
            if (step + 1 == steps) {
                std::cout << " finish #" << ++place;
            }
            std::cout << '\n';
        }
    });
}

void printBenchmark(const lab4::PrimitiveBenchmark& test, int threads, int rounds) {
    constexpr int repetitions = 5;
    std::vector<double> trials;
    // Первый запуск нужен для прогрева, его время не сохраняется
    test.measure(threads, rounds);
    for (int trial = 0; trial < repetitions; ++trial) {
        trials.push_back(Microseconds(test.measure(threads, rounds)).count());
    }
    // После сортировки средний по порядку результат даёт медиану
    std::sort(trials.begin(), trials.end());
    std::cout << std::left << std::setw(13) << test.name << std::right
              << std::setw(12) << trials[repetitions / 2] << '\n';
}
}

int runTask1(Arguments arguments) {
    if (arguments.size() > 3) {
        throw std::invalid_argument("Task 1 expects at most three arguments");
    }
    int threads = arguments.empty() ? 4 : parseInteger(arguments[0], 1, 64);
    int steps = arguments.size() < 2 ? 8 : parseInteger(arguments[1], 1, 40);
    int rounds = arguments.size() < 3 ? 10000 : parseInteger(arguments[2], 1, 1000000);

    std::cout << "ASCII race (" << threads << " threads)\n";
    // Гонка идёт один раз, каждый участник собирает steps символов
    race(threads, steps);
    std::cout << "\nSynchronization (" << threads << " threads, " << rounds
              << " rounds per thread, median of 5 runs)\n"
              << std::left << std::setw(13) << "Primitive" << std::right
              << std::setw(12) << "Time, us" << '\n'
              << std::fixed << std::setprecision(2);
    // После гонки запускаем отдельный замер для каждого примитива
    for (const auto& test : lab4::primitiveBenchmarks) {
        printBenchmark(test, threads, rounds);
    }
    return 0;
}
