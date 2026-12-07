#ifndef LABA2_IENUMERATE_H
#define LABA2_IENUMERATE_H

// Позволяет обходить элементы последовательности независимо от её внутреннего устройства.
template<class T>
class IEnumerator {

public:
    virtual ~IEnumerator() = default;

    // Проверяет, остались ли элементы.
    virtual bool has_more_elements() = 0;

    // Возвращает текущий элемент и переходит к следующему.
    virtual const T& next() = 0;

};

#endif // Конец защиты от повторного включения LABA2_IENUMERATE_H
