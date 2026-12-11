// Реализация состояния окна доставки. Подключается в конце delivery_session.hpp.
// Класс не шаблонный, поэтому функции помечены inline (файл подключается во многие единицы трансляции).

namespace campus {

inline DeliverySession::DeliverySession()
    : closed_(passages().get_size())
{
    open_all();
    replan(original_, source_, destination_, method_);
}

inline int DeliverySession::source() const { return source_; }

inline int DeliverySession::destination() const { return destination_; }

inline bool DeliverySession::choosing_source() const { return choosing_source_; }

inline DijkstraMethod DeliverySession::method() const { return method_; }

inline int DeliverySession::deadline() const { return deadline_; }

inline const DeliveryPlan& DeliverySession::plan() const { return plan_; }

inline const DynamicArray<Edge<int>>& DeliverySession::passages() const { return original_.graph().edges(); }

inline bool DeliverySession::is_closed(int index) const { return closed_.get(index); }

inline bool DeliverySession::choose_destination(int destination)
{
    if (!is_destination(destination))
        return false;
    replan(current_map(), source_, destination, method_);
    destination_ = destination;
    return true;
}

inline bool DeliverySession::choose_place(int vertex)
{
    if (vertex < 0 || vertex >= PlaceCount)
        return false;
    if (choosing_source_)
    {
        replan(current_map(), vertex, destination_, method_);
        source_ = vertex;
    }
    else
    {
        replan(current_map(), source_, vertex, method_);
        destination_ = vertex;
    }
    choosing_source_ = !choosing_source_;
    return true;
}

inline void DeliverySession::pick_source() { choosing_source_ = true; }

inline void DeliverySession::pick_destination() { choosing_source_ = false; }

inline void DeliverySession::use_nearest_dispatch()
{
    replan(current_map(), nearest_dispatch, destination_, method_);
    source_ = nearest_dispatch;
    choosing_source_ = false;
}

inline void DeliverySession::choose_method(DijkstraMethod method)
{
    replan(current_map(), source_, destination_, method);
    method_ = method;
}

inline void DeliverySession::change_deadline(int delta)
{
    const auto next = static_cast<long long>(deadline_) + delta;
    deadline_ = next < 0 ? 0 : next > 99 ? 99 : static_cast<int>(next);
}

inline void DeliverySession::toggle_passage(int index)
{
    const bool previous = closed_.get(index);
    closed_.set(!previous, index);
    try {
        replan(current_map(), source_, destination_, method_);
    } catch (...) {
        closed_.set(previous, index);
        throw;
    }
}

inline void DeliverySession::reset_passages()
{
    replan(original_, source_, destination_, method_);
    open_all();
}

inline bool DeliverySession::is_on_route(int index) const
{
    if (is_closed(index))
        return false;
    const auto& edge = passages().get(index);
    for (int step = 1; step < plan_.route.get_size(); ++step)
    {
        if (plan_.route.get(step - 1) == edge.from && plan_.route.get(step) == edge.to)
            return true;
    }
    return false;
}

inline const SearchTrace& DeliverySession::trace() const { return trace_; }

inline int DeliverySession::revision() const { return revision_; }

inline DeliveryPlan DeliverySession::make_plan(const CampusMap& map, int source, int destination, DijkstraMethod method,
                                               SearchTrace& trace)
{
    return source == nearest_dispatch
        ? map.plan_delivery(destination, method, trace)
        : map.plan_route(source, destination, method, trace);
}

inline void DeliverySession::clear_selection()
{
    source_ = no_place;
    destination_ = no_place;
    choosing_source_ = true;
    plan_ = DeliveryPlan{};
    trace_ = SearchTrace{};
    ++revision_;
}

inline bool DeliverySession::has_selection() const
{
    return source_ != no_place && destination_ != no_place;
}

inline void DeliverySession::replan(const CampusMap& map, int source, int destination, DijkstraMethod method)
{
    if (source == no_place || destination == no_place)
    {
        // Выбрано только одно место: искать пока нечего
        plan_ = DeliveryPlan{};
        trace_ = SearchTrace{};
        ++revision_;
        return;
    }
    // Ближайший пункт ищется от получателя по развёрнутой карте, поэтому и поиск начинается там
    SearchTrace trace(source == nearest_dispatch ? destination : source, source == nearest_dispatch); // создали объект отслеживания
    DeliveryPlan plan = make_plan(map, source, destination, method, trace); // передаётся в доставку
    plan_ = plan;
    trace_ = trace;
    ++revision_;
}

inline CampusMap DeliverySession::current_map() const
{
    CampusMap map = original_;
    for (int index = 0; index < passages().get_size(); ++index)
    {
        if (closed_.get(index))
            map.close_passage(passages().get(index).id);
    }
    return map;
}

inline void DeliverySession::open_all()
{
    for (int index = 0; index < closed_.get_size(); ++index)
        closed_.set(false, index);
}

} // Пространство имён campus
