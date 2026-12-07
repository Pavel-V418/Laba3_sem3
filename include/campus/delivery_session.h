#pragma once

#include "campus/delivery.h"

namespace campus {

class DeliverySession {
public:
    DeliverySession()
        : closed_(passages().get_size()),
          plan_(original_.plan_delivery(destination_, method_))
    {
        open_all();
    }

    int destination() const { return destination_; }
    DijkstraMethod method() const { return method_; }
    int deadline() const { return deadline_; }
    const DeliveryPlan& plan() const { return plan_; }
    const DynamicArray<Edge<int>>& passages() const { return original_.graph().edges(); }
    bool is_closed(int index) const { return closed_.get(index); }

    bool choose_destination(int destination)
    {
        if (!is_destination(destination))
            return false;
        plan_ = current_map().plan_delivery(destination, method_);
        destination_ = destination;
        return true;
    }

    void choose_method(DijkstraMethod method)
    {
        plan_ = current_map().plan_delivery(destination_, method);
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
            plan_ = current_map().plan_delivery(destination_, method_);
        } catch (...) {
            closed_.set(previous, index);
            throw;
        }
    }

    void reset_passages()
    {
        plan_ = original_.plan_delivery(destination_, method_);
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
    int destination_ = BuildingB;
    DijkstraMethod method_ = DijkstraMethod::Heap;
    int deadline_ = 8;
    DeliveryPlan plan_;
};

} // Пространство имён campus
