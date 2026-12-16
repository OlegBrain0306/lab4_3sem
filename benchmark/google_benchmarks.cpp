#include "primitive_benchmarks.hpp"

#include <benchmark/benchmark.h>

#include <chrono>
#include <exception>

namespace {

void measurePrimitive(benchmark::State& state, lab4::PrimitiveBenchmark test) {
    // Читаем параметры зарегистрированного сценария: число потоков и раундов
    const auto threads = static_cast<int>(state.range(0));
    const auto rounds = static_cast<int>(state.range(1));

    try {
        // Одна итерация библиотеки запускает один полный опыт
        // В каждом опыте таймер идёт от общего старта до завершения потоков
        for ([[maybe_unused]] auto _ : state) {
            // Google Benchmark принимает время итерации в секундах
            auto elapsed = test.measure(threads, rounds);
            state.SetIterationTime(std::chrono::duration<double>(elapsed).count());
        }
    } catch (const std::exception& error) {
        state.SkipWithError(error.what());
    }
}

void registerPrimitiveBenchmarks() {
    constexpr int rounds = 10000;
    // Для каждого примитива регистрируем замеры с одним и четырьмя потоками
    for (const auto& test : lab4::primitiveBenchmarks) {
        benchmark::RegisterBenchmark(test.name, measurePrimitive, test)
            ->Args({1, rounds})
            ->Args({4, rounds})
            ->ArgNames({"threads", "rounds"})
            // Время вычисляет наш код и передаёт библиотеке через SetIterationTime
            ->UseManualTime()
            ->Unit(benchmark::kMicrosecond);
    }
}

}

int main(int argc, char** argv) {
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) {
        return 1;
    }

    registerPrimitiveBenchmarks();
    // Библиотека запускает выбранные сценарии и выводит статистику
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    return 0;
}
