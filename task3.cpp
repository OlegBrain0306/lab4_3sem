#include "tasks.hpp"
#include "workers.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <mutex>
#include <random>
#include <stdexcept>
#include <syncstream>
#include <thread>

int runTask3(Arguments arguments) {
    if (arguments.size() > 1) {
        throw std::invalid_argument("Task 3 expects at most one argument");
    }

    constexpr int philosophers = 5;
    int meals = arguments.empty() ? 3 : parseInteger(arguments[0], 1, 100);
    // Каждая вилка представлена своим мьютексом
    std::array<std::mutex, philosophers> forks;
    std::array<int, philosophers> eaten{};

    runWorkers(philosophers, [&](int id) {
        std::mt19937 random(static_cast<unsigned>(id + 23));
        std::uniform_int_distribution<int> delay(1, 9);
        // Вилка с индексом id слева, следующая справа
        // Остаток от деления замыкает круг: после последней вилки идёт нулевая
        int right = (id + 1) % philosophers;

        for (int meal = 1; meal <= meals; ++meal) {
            // osyncstream выводит целое сообщение без перемешивания со строками других потоков
            std::osyncstream(std::cout) << "Philosopher " << id + 1 << " is thinking\n";
            // Пока философ думает, обе вилки доступны соседям, если их никто не занял
            std::this_thread::sleep_for(std::chrono::milliseconds(delay(random)));

            // scoped_lock получает обе вилки без взаимной блокировки
            std::scoped_lock utensils(forks[id], forks[right]);
            std::osyncstream(std::cout) << "Philosopher " << id + 1 << " is eating "
                                       << meal << '/' << meals << '\n';
            std::this_thread::sleep_for(std::chrono::milliseconds(delay(random)));
            // У каждого философа свой счётчик, а в конце итерации обе вилки освободятся
            ++eaten[id];
        }
    });

    // Главный поток читает счётчики после завершения всех философов
    std::cout << "Meals per philosopher:";
    for (int count : eaten) {
        std::cout << ' ' << count;
    }
    std::cout << '\n';
    return std::all_of(eaten.begin(), eaten.end(),
        [meals](int count) { return count == meals; }) ? 0 : 1;
}
