// Реализация журнала шагов Дейкстры. Подключается в конце search_trace.hpp.
// Класс не шаблонный, поэтому функции помечены inline (файл подключается во многие единицы трансляции).

namespace campus {

inline SearchTrace::SearchTrace(int start, bool reversed)
    : start_(start), reversed_(reversed) {}

inline int SearchTrace::start() const { return start_; }

inline bool SearchTrace::reversed() const { return reversed_; }

inline bool SearchTrace::uses_heap() const { return uses_heap_; }

inline int SearchTrace::size() const { return steps_.get_length(); }

inline const SearchStep& SearchTrace::step(int index) const { return steps_.get(index); }

inline void SearchTrace::settle(int vertex, int distance)
{
    SearchStep step{SearchStepKind::Settle, vertex, vertex, false, distance};
    step.scanned = pending_scanned_;
    step.popped = pending_popped_;
    pending_scanned_ = 0;
    pending_popped_ = false;
    steps_.append(step);
}

inline void SearchTrace::relax(int from, int to, bool improved, int distance){
    steps_.append({SearchStepKind::Relax, from, to, improved, distance});
}

inline void SearchTrace::scanned(int count) { pending_scanned_ = count; }

inline void SearchTrace::heap_push(int vertex, int)
{
    uses_heap_ = true;
    if (size() > 0) // самый первый push - старт, он до всех шагов
        mark_heap(vertex, HeapAction::Push);
}

inline void SearchTrace::heap_decrease(int vertex, int) { mark_heap(vertex, HeapAction::Decrease); }

inline void SearchTrace::heap_pop(int)
{
    uses_heap_ = true;
    pending_popped_ = true;
}

inline void SearchTrace::mark_heap(int vertex, HeapAction action){
    const int last = size() - 1;
    if (last < 0 || steps_.get(last).kind != SearchStepKind::Relax || steps_.get(last).to != vertex)
        throw std::logic_error("SearchTrace: heap change without the edge that caused it");
    SearchStep step = steps_.get(last);
    step.heap = action;
    steps_.set(step, last);
}

inline SearchSnapshot replay(const SearchTrace& trace, int count){
    SearchSnapshot snapshot;
    for (int place = 0; place < PlaceCount; ++place){
        snapshot.settled.set(false, place);
        snapshot.reached.set(false, place);
        snapshot.distance.set(0, place);
        snapshot.parent.set(-1, place);
        snapshot.in_heap.set(false, place);
    }
    if (trace.start() >= 0 && trace.start() < PlaceCount)
    {
        snapshot.reached.set(true, trace.start()); // до начала шагов в очереди лежит только старт (время 0)
        snapshot.queued = 1;
        if (trace.uses_heap())
        {
            snapshot.in_heap.set(true, trace.start());
            snapshot.heap_operations = 1; // push старта
        }
    }

    const int steps = count < trace.size() ? count : trace.size();
    for (int index = 0; index < steps; ++index)
    {
        const auto& step = trace.step(index);
        if (step.kind == SearchStepKind::Settle)
        {
            snapshot.settled.set(true, step.from);
            snapshot.reached.set(true, step.from);
            snapshot.distance.set(step.distance, step.from);
            snapshot.queued--;
            snapshot.scanned_total += step.scanned;
            if (step.popped)
            {
                snapshot.in_heap.set(false, step.from);
                snapshot.heap_operations++;
            }
        }
        else if (step.improved)
        {
            if (!snapshot.reached.get(step.to))
                snapshot.queued++;
            snapshot.reached.set(true, step.to);
            snapshot.distance.set(step.distance, step.to);
            snapshot.parent.set(step.from, step.to);
            if (step.heap != HeapAction::None)
            {
                snapshot.in_heap.set(true, step.to);
                snapshot.heap_operations++;
            }
        }
    }
    return snapshot;
}

} // Пространство имён campus
