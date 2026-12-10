#pragma once

#include "campus/delivery.h"

namespace campus {

// Состояние окна доставки: откуда и куда везём, срок, версия Дейкстры, закрытые проходы и текущий план.
// Откуда: конкретное место или «ближайший пункт отправки» (nearest_dispatch) — тогда работает plan_delivery.
class DeliverySession {
public:
    static constexpr int nearest_dispatch = -1;

    DeliverySession()
        : closed_(passages().get_size()),
          plan_(original_.plan_delivery(destination_, method_))
    {
        open_all();
    }

    int source() const { return source_; }
    int destination() const { return destination_; }
    bool choosing_source() const { return choosing_source_; }
    DijkstraMethod method() const { return method_; }
    int deadline() const { return deadline_; }
    const DeliveryPlan& plan() const { return plan_; }
    const DynamicArray<Edge<int>>& passages() const { return original_.graph().edges(); }
    bool is_closed(int index) const { return closed_.get(index); }

    // Выбрать корпус-получатель (кнопки и консоль). Не меняет, откуда везём.
    bool choose_destination(int destination)
    {
        if (!is_destination(destination))
            return false;
        plan_ = make_plan(current_map(), source_, destination, method_);
        destination_ = destination;
        return true;
    }

    // Клик по месту на карте: заполняет то поле, которое сейчас выбирается («откуда» или «куда»).
    // После «откуда» следующим выбирается «куда», после «куда» — снова «откуда»:
    // два клика подряд задают маршрут из первого места во второе.
    bool choose_place(int vertex)
    {
        if (vertex < 0 || vertex >= PlaceCount)
            return false;
        if (choosing_source_)
        {
            plan_ = make_plan(current_map(), vertex, destination_, method_);
            source_ = vertex;
        }
        else
        {
            plan_ = make_plan(current_map(), source_, vertex, method_);
            destination_ = vertex;
        }
        choosing_source_ = !choosing_source_;
        return true;
    }

    // Какое поле заполнит следующий клик по карте
    void pick_source() { choosing_source_ = true; }
    void pick_destination() { choosing_source_ = false; }

    // Вернуться к выбору ближайшего пункта отправки
    void use_nearest_dispatch()
    {
        plan_ = make_plan(current_map(), nearest_dispatch, destination_, method_);
        source_ = nearest_dispatch;
        choosing_source_ = false;
    }

    void choose_method(DijkstraMethod method)
    {
        plan_ = make_plan(current_map(), source_, destination_, method);
        method_ = method;
    }

    void change_deadline(int delta)
    {
        const auto next = static_cast<long long>(deadline_) + delta;
        deadline_ = next < 0 ? 0 : next > 99 ? 99 : static_cast<int>(next);
    }

    void toggle_passage(int index)
    {
        const bool previous = closed_.get(index);
        closed_.set(!previous, index);
        try {
            plan_ = make_plan(current_map(), source_, destination_, method_);
        } catch (...) {
            closed_.set(previous, index);
            throw;
        }
    }

    void reset_passages()
    {
        plan_ = make_plan(original_, source_, destination_, method_);
        open_all();
    }

    bool is_on_route(int index) const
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

private:
    static DeliveryPlan make_plan(const CampusMap& map, int source, int destination, DijkstraMethod method)
    {
        return source == nearest_dispatch
            ? map.plan_delivery(destination, method)
            : map.plan_route(source, destination, method);
    }

    CampusMap current_map() const
    {
        CampusMap map = original_;
        for (int index = 0; index < passages().get_size(); ++index)
        {
            if (closed_.get(index))
                map.close_passage(passages().get(index).id);
        }
        return map;
    }

    void open_all()
    {
        for (int index = 0; index < closed_.get_size(); ++index)
            closed_.set(false, index);
    }

    CampusMap original_;
    DynamicArray<bool> closed_;
    int source_ = nearest_dispatch;
    int destination_ = BuildingB;
    bool choosing_source_ = true;
    DijkstraMethod method_ = DijkstraMethod::Heap;
    int deadline_ = 8;
    DeliveryPlan plan_;
};

} // Пространство имён campus
