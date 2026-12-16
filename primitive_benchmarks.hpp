#pragma once

#include "workers.hpp"

#include <array>
#include <atomic>
#include <barrier>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <semaphore>
#include <stdexcept>
#include <thread>

namespace lab4 {

using Clock = std::chrono::steady_clock;

class SemaphoreLock {
    // Одно разрешение позволяет войти только одному потоку
    std::binary_semaphore semaphore{1};

public:
    void lock() { semaphore.acquire(); }
    void unlock() { semaphore.release(); }
};

class SpinLock {
    std::atomic_flag busy{};

public:
    void lock() {
        // test_and_set ставит флаг занятости и возвращает его прежнее значение
        // Если флаг уже занят, ждём освобождения с помощью обычных чтений флага
        while (busy.test_and_set(std::memory_order_acquire)) {
            while (busy.test(std::memory_order_relaxed)) {}
        }
    }
    void unlock() { busy.clear(std::memory_order_release); }
};

class SpinWaitLock {
    std::atomic_flag busy{};

public:
    void lock() {
        unsigned attempts = 0;
        while (busy.test_and_set(std::memory_order_acquire)) {
            // Сначала активное ожидание, затем уступаем процессор
            if (++attempts >= 16) {
                std::this_thread::yield();
            }
        }
    }
    void unlock() { busy.clear(std::memory_order_release); }
};

class Monitor {
    std::mutex mutex;
    std::condition_variable available;
    bool busy = false;

public:
    void lock() {
        std::unique_lock guard(mutex);
        // Пока доступ занят, поток ждёт уведомления и отпускает внутренний мьютекс
        available.wait(guard, [this] { return !busy; });
        busy = true;
    }
    void unlock() {
        {
            std::lock_guard guard(mutex);
            busy = false;
        }
        // После освобождения доступа будим одного ожидающего
        available.notify_one();
    }
};

template <class Lock>
Clock::duration measureLock(int threads, int rounds) {
    // Все рабочие потоки в одном опыте используют эту общую блокировку
    Lock lock;
    std::uint64_t total = 0;
    Clock::time_point start;

    runWorkers(threads, [&](int) {
        for (int i = 0; i < rounds; ++i) {
            // Каждое прибавление защищено, в конце итерации блокировка освобождается
            std::lock_guard guard(lock);
            ++total;
        }
    }, [&] { start = Clock::now(); });

    auto elapsed = Clock::now() - start;
    // Ожидаем по rounds прибавлений от каждого участника
    if (total != static_cast<std::uint64_t>(threads) * rounds) {
        throw std::logic_error("Incorrect counter");
    }
    return elapsed;
}

inline Clock::duration measureBarrier(int threads, int rounds) {
    int phases = 0;
    // Функция завершения увеличивает счётчик фаз один раз при сборе всех потоков
    std::barrier barrier(threads, [&]() noexcept { ++phases; });
    Clock::time_point start;

    runWorkers(threads, [&](int) {
        for (int i = 0; i < rounds; ++i) {
            // Поток отмечает своё прибытие и ждёт остальных до следующего раунда
            barrier.arrive_and_wait();
        }
    }, [&] { start = Clock::now(); });

    auto elapsed = Clock::now() - start;
    // Количество завершённых фаз равно числу раундов
    if (phases != rounds) {
        throw std::logic_error("Incorrect phase count");
    }
    return elapsed;
}

struct PrimitiveBenchmark {
    const char* name;
    Clock::duration (*measure)(int threads, int rounds);
};

// Эти же функции вызывают обычный замер и Google Benchmark
inline constexpr std::array primitiveBenchmarks{
    PrimitiveBenchmark{"Mutex", measureLock<std::mutex>},
    PrimitiveBenchmark{"Semaphore", measureLock<SemaphoreLock>},
    PrimitiveBenchmark{"Barrier", measureBarrier},
    PrimitiveBenchmark{"SpinLock", measureLock<SpinLock>},
    PrimitiveBenchmark{"SpinWait", measureLock<SpinWaitLock>},
    PrimitiveBenchmark{"Monitor", measureLock<Monitor>}
};

}
