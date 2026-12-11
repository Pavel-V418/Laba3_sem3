// Реализация секундомера. Подключается в конце timer.hpp.
// Класс не шаблонный, поэтому функции помечены inline (файл подключается во многие единицы трансляции).

inline Timer::Timer()
    : start_(Clock::now()) {}

inline void Timer::restart() {
    start_ = Clock::now();
}

inline double Timer::elapsed_ms() const {
    return std::chrono::duration<double, std::milli>(Clock::now() - start_).count(); // Преобразуем длительность в миллисекунды.
}

inline double Timer::elapsed_us() const {
    return std::chrono::duration<double, std::micro>(Clock::now() - start_).count();
}
