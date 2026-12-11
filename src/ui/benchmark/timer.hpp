#pragma once

#include <chrono>

// Секундомер измеряет время выполнения алгоритма (раздел 1 ТЗ).
// Монотонные часы steady_clock продолжают отсчёт при переводе системных часов.
class Timer {

public:
    Timer();

    void restart();

    double elapsed_ms() const;

    double elapsed_us() const;

private:
    using Clock = std::chrono::steady_clock;
    Clock::time_point start_;
};

#include "timer.tpp"
