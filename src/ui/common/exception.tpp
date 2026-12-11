// Реализация исключений словаря. Подключается в конце exception.hpp.
// Классы не шаблонные, поэтому конструкторы помечены inline (файл подключается во многие единицы трансляции).

inline KeyNotFoundException::KeyNotFoundException(const std::string& message)
    : std::out_of_range(message) {}

inline DuplicateKeyException::DuplicateKeyException(const std::string& message)
    : std::invalid_argument(message) {}

inline IteratorOutOfRangeException::IteratorOutOfRangeException(const std::string& message)
    : std::out_of_range(message) {}
