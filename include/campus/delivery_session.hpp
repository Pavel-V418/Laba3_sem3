#pragma once

#include "campus/delivery.hpp"
#include "campus/search_trace.hpp"

namespace campus {

// Состояние окна доставки: откуда и куда везём, срок, версия Дейкстры, закрытые проходы и текущий план.
// Откуда: конкретное место или «ближайший пункт отправки» (nearest_dispatch) — тогда работает plan_delivery.
class DeliverySession {
public:
    static constexpr int nearest_dispatch = -1;
    static constexpr int no_place = -2; // место ещё не выбрано

    DeliverySession();

    int source() const;
    int destination() const;
    bool choosing_source() const;
    DijkstraMethod method() const;
    int deadline() const;
    const DeliveryPlan& plan() const;
    const DynamicArray<Edge<int>>& passages() const;
    bool is_closed(int index) const;

    // Выбрать корпус-получатель (кнопки и консоль). Не меняет, откуда везём.
    bool choose_destination(int destination);

    // Клик по месту на карте: заполняет то поле, которое сейчас выбирается («откуда» или «куда»).
    // После «откуда» следующим выбирается «куда», после «куда» — снова «откуда»:
    // два клика подряд задают маршрут из первого места во второе.
    bool choose_place(int vertex);

    // Какое поле заполнит следующий клик по карте
    void pick_source();
    void pick_destination();

    // Вернуться к выбору ближайшего пункта отправки
    void use_nearest_dispatch();

    void choose_method(DijkstraMethod method);

    void change_deadline(int delta);

    void toggle_passage(int index);

    void reset_passages();

    bool is_on_route(int index) const;

    // Сбросить выбор мест: «откуда» и «куда» не выбраны, плана и поиска нет.
    // Поиск запустится, когда пользователь выберет оба места (окно так начинает работу).
    void clear_selection();

    // Выбраны ли оба места (только тогда строится план)
    bool has_selection() const;

    // Шаги Дейкстры, которой построен текущий план (для пошагового показа)
    const SearchTrace& trace() const;

    // Растёт при каждом пересчёте плана: окно по нему понимает, что пора заново показать поиск
    int revision() const;

private:
    static DeliveryPlan make_plan(const CampusMap& map, int source, int destination, DijkstraMethod method,
                                  SearchTrace& trace);

    // Пересчитать план и записать шаги поиска; если места ещё не выбраны - только запомнить пустой план
    void replan(const CampusMap& map, int source, int destination, DijkstraMethod method);

    CampusMap current_map() const;

    void open_all();

    CampusMap original_;
    DynamicArray<bool> closed_;
    int source_ = nearest_dispatch;
    int destination_ = BuildingB;
    bool choosing_source_ = true;
    DijkstraMethod method_ = DijkstraMethod::Heap;
    int deadline_ = 8;
    DeliveryPlan plan_;
    SearchTrace trace_;
    int revision_ = 0;
};

} // Пространство имён campus

#include "delivery_session.tpp"
