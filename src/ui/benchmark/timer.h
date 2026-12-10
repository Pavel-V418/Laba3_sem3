#pragma once

#include <chrono>

// Секундомер измеряет время выполнения алгоритма (раздел 1 ТЗ).
// Монотонные часы steady_clock продолжают отсчёт при переводе системных часов.
class Timer {

public:
    Timer()
        : start_(Clock::now()) {}

    void restart() {
        start_ = Clock::now();
    }

    double elapsed_ms() const {
        return std::chrono::duration<double, std::milli>(Clock::now() - start_).count(); // Преобразуем длительность в миллисекунды.
    }

    double elapsed_us() const {
        return std::chrono::duration<double, std::micro>(Clock::now() - start_).count();
    }

private:
    using Clock = std::chrono::steady_clock;
    Clock::time_point start_;
};
