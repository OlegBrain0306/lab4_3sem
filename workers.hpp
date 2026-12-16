#pragma once

#include <future>
#include <latch>
#include <thread>
#include <vector>

// Все потоки ждут общего старта, при ошибке создания выходят без работы
template <class Work, class BeforeStart>
void runWorkers(int count, Work work, BeforeStart beforeStart) {
    // Счётчик latch показывает, сколько рабочих потоков ещё не отметились
    std::latch ready(count);
    std::promise<bool> start;
    // Один shared_future позволяет всем потокам дождаться общего сигнала
    auto gate = start.get_future().share();
    std::vector<std::jthread> workers;
    workers.reserve(count);

    try {
        for (int id = 0; id < count; ++id) {
            workers.emplace_back([&, id] {
                // Поток отмечает готовность и ждёт разрешения запустить свою работу
                ready.count_down();
                if (gate.get()) {
                    work(id);
                }
            });
        }
        // Главный поток ждёт готовности всех участников, затем может запустить таймер
        ready.wait();
        beforeStart();
    } catch (...) {
        // При ошибке выпускаем уже созданные потоки без выполнения задачи
        start.set_value(false);
        throw;
    }

    // После сигнала true все рабочие потоки могут начинать
    start.set_value(true);
    for (auto& worker : workers) {
        // Главный поток ждёт завершения, прежде чем читать результаты
        worker.join();
    }
}

template <class Work>
void runWorkers(int count, Work work) {
    runWorkers(count, work, [] {});
}
