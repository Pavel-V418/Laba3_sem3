#pragma once

#include "campus/delivery.hpp"

namespace campus {

// Журнал одного запуска Дейкстры на карте кампуса: нужен окну, чтобы показать работу алгоритма по шагам.
// Передаётся в dijkstra как наблюдатель (см. NoDijkstraObserver в dijkstra.hpp) и записывает каждый шаг.
// Вершины - номера мест (в графе карты номер места совпадает с индексом вершины).

enum class SearchStepKind {
    Settle, // место закрыто: время до него окончательное
    Relax   // проверен проход from -> to
};

// Что сделали с кучей после улучшения пути (только версия с кучей)
enum class HeapAction { None, Push, Decrease };

struct SearchStep {
    SearchStepKind kind;
    int from;      // для Settle - закрытое место
    int to;        // для Settle совпадает с from
    bool improved; // для Relax: путь до to стал короче
    int distance;  // Settle - окончательное время; Relax - лучшее известное время до to после проверки
    // Чем отличаются версии:
    int scanned = 0;                     // Settle, линейная: сколько мест просмотрели, чтобы выбрать ближайшее
    bool popped = false;                 // Settle, куча: место снято с кучи (pop_min)
    HeapAction heap = HeapAction::None;  // Relax, куча: push или decrease_key
};

class SearchTrace {
public:
    // start - место, с которого начат поиск;
    // reversed - поиск шёл по развёрнутой карте (поиск ближайшего пункта отправки от получателя),
    // тогда шаг Relax from -> to соответствует проходу to -> from на настоящей карте
    explicit SearchTrace(int start = -1, bool reversed = false);

    int start() const;
    bool reversed() const;
    bool uses_heap() const; // поиск шёл версией с кучей
    int size() const;
    const SearchStep& step(int index) const;

    // Вызываются из Дейкстры
    void settle(int vertex, int distance);
    void relax(int from, int to, bool improved, int distance);
    void scanned(int count);
    void heap_push(int vertex, int key);
    void heap_decrease(int vertex, int key);
    void heap_pop(int vertex);

private:
    // Отметить, что сделали с кучей на последнем шаге Relax
    void mark_heap(int vertex, HeapAction action);

    int start_;
    bool reversed_;
    bool uses_heap_ = false;
    int pending_scanned_ = 0;  // scanned и heap_pop приходят перед settle - запоминаем до него
    bool pending_popped_ = false;
    MutableArraySequence<SearchStep> steps_;
};

// Что известно о местах после первых count шагов поиска
struct SearchSnapshot {
    DynamicArray<bool> settled = DynamicArray<bool>(PlaceCount); // место закрыто
    DynamicArray<bool> reached = DynamicArray<bool>(PlaceCount); // до места уже найден какой-то путь (закрыто или ждёт в очереди)
    DynamicArray<int> distance = DynamicArray<int>(PlaceCount); // лучшее известное время (если reached)
    DynamicArray<int> parent = DynamicArray<int>(PlaceCount);   // откуда пришли по лучшему известному пути, -1 - нет
    DynamicArray<bool> in_heap = DynamicArray<bool>(PlaceCount); // версия с кучей: место лежит в куче
    int queued = 0;          // сколько мест ждут обработки (путь найден, но не закрыты)
    int scanned_total = 0;   // линейная: сколько мест просмотрено при выборе ближайшего за все шаги
    int heap_operations = 0; // куча: сколько было push, decrease_key и pop_min
};

SearchSnapshot replay(const SearchTrace& trace, int count);

} // Пространство имён campus

#include "search_trace.tpp"
