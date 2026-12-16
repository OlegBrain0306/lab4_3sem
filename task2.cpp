#include "tasks.hpp"
#include "workers.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;

struct Time {
    int hours;
    int minutes;
    int seconds;
};

struct Record {
    Time time{};
    // Флаг показывает, удалось ли прочитать все три числа из строки
    bool parsed = false;
};

bool parseComponent(std::string_view text, int& value) {
    if (text.empty()) {
        return false;
    }
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc{} && end == text.data() + text.size();
}

Record parseTime(std::string_view text) {
    Record record;
    // Два двоеточия отделяют часы, минуты и секунды
    auto first = text.find(':');
    if (first == std::string_view::npos) {
        return record;
    }
    auto second = text.find(':', first + 1);
    if (second == std::string_view::npos) {
        return record;
    }

    record.parsed = parseComponent(text.substr(0, first), record.time.hours)
        && parseComponent(text.substr(first + 1, second - first - 1), record.time.minutes)
        && parseComponent(text.substr(second + 1), record.time.seconds);
    return record;
}

bool isValid(const Record& record) {
    const auto& [hours, minutes, seconds] = record.time;
    // Валидная запись должна пройти разбор и проверку диапазонов
    return record.parsed && hours >= 0 && hours < 24
        && minutes >= 0 && minutes < 60 && seconds >= 0 && seconds < 60;
}

std::string formatTime(const Time& time) {
    return std::to_string(time.hours) + ':' + std::to_string(time.minutes)
        + ':' + std::to_string(time.seconds);
}

void fillGenerated(std::vector<Record>& data) {
    std::mt19937 random(23);
    std::uniform_int_distribution<int> hours(0, 23);
    std::uniform_int_distribution<int> minutesAndSeconds(0, 59);
    for (std::size_t i = 0; i < data.size(); ++i) {
        data[i] = {{hours(random), minutesAndSeconds(random), minutesAndSeconds(random)}, true};
        // Специально портим минуты у записей с индексами 0, 25000 и далее
        if (i % 25000 == 0) {
            data[i].time.minutes = 60 + static_cast<int>(i % 41);
        }
    }
}

void checkRange(const std::vector<Record>& data, std::vector<unsigned char>& invalid,
                std::size_t begin, std::size_t end) {
    for (std::size_t i = begin; i < end; ++i) {
        // При ошибке записываем 1, при корректном времени записываем 0
        invalid[i] = !isValid(data[i]);
    }
}
}

int runTask2(Arguments arguments) {
    bool generate = arguments.size() == 3 && arguments[0] == "--generate";
    int count, requestedThreads;

    if (generate) {
        count = parseInteger(arguments[1], 0, 10000000);
        requestedThreads = parseInteger(arguments[2], 1, 256);
    } else {
        if (!arguments.empty()) {
            throw std::invalid_argument("Use --generate count threads or provide input on stdin");
        }
        std::string header, sizeText, threadsText, extra;
        std::getline(std::cin, header);
        std::istringstream fields(header);
        if (!(fields >> sizeText >> threadsText) || (fields >> extra)) {
            throw std::invalid_argument("First line must contain record count and thread count");
        }
        count = parseInteger(sizeText, 0, 10000000);
        requestedThreads = parseInteger(threadsText, 1, 256);
    }

    std::vector<Record> data(count);
    std::vector<std::string> input;

    if (generate) {
        fillGenerated(data);
    } else {
        input.resize(count);
        for (int i = 0; i < count; ++i) {
            if (!std::getline(std::cin, input[i])) {
                throw std::invalid_argument("Missing time on line " + std::to_string(i + 2));
            }
            if (!input[i].empty() && input[i].back() == '\r') {
                input[i].pop_back();
            }
            data[i] = parseTime(input[i]);
        }
    }

    // Флаги храним отдельными байтами, чтобы потоки писали в разные ячейки
    std::vector<unsigned char> sequential(data.size());
    std::vector<unsigned char> parallel(data.size());
    // Ограничиваем число потоков числом записей, чтобы участки были непустыми
    int workers = std::min(requestedThreads, count);

    auto start = Clock::now();
    // Главный поток проверяет весь массив тем же циклом, что и рабочие потоки
    checkRange(data, sequential, 0, data.size());
    auto sequentialTime = Clock::now() - start;

    // Параллельный замер включает создание рабочих потоков и ожидание их завершения
    start = Clock::now();
    if (workers > 0) {
        std::size_t block = data.size() / workers;
        std::size_t extra = data.size() % workers;
        runWorkers(workers, [&](int id) {
            // Остаток распределяется по первым потокам
            auto index = static_cast<std::size_t>(id);
            auto first = index * block + std::min(index, extra);
            // Правая граница не входит в участок, с неё начинается следующий участок
            auto last = first + block + (index < extra);
            checkRange(data, parallel, first, last);
        });
    }
    auto parallelTime = Clock::now() - start;

    // После join сверяем флаги для каждой записи в обоих режимах
    if (sequential != parallel) {
        throw std::logic_error("Sequential and parallel results differ");
    }

    std::cout << "Records: " << count << ", threads requested: " << requestedThreads
              << ", threads used: " << workers << '\n'
              << std::fixed << std::setprecision(6)
              << "Sequential: " << Milliseconds(sequentialTime).count() << " ms\n"
              << "Parallel:   " << Milliseconds(parallelTime).count() << " ms\n"
              << "Invalid timestamps:\n";

    std::size_t invalidCount = 0;
    for (std::size_t i = 0; i < data.size(); ++i) {
        if (parallel[i]) {
            // Показываем номер с единицы и исходную строку при ручном вводе
            std::cout << i + 1 << ": "
                      << std::quoted(generate ? formatTime(data[i].time) : input[i]) << '\n';
            ++invalidCount;
        }
    }
    std::cout << "Invalid count: " << invalidCount << '\n';
    return 0;
}
