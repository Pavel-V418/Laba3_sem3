#include <gtest/gtest.h>
#include "algorithms/dijkstra.hpp"
#include "campus/delivery_session.hpp"

// Наблюдатель для тестов: запоминает порядок закрытия вершин и число проверенных рёбер
struct CountingObserver : NoDijkstraObserver {
    DynamicArray<int> order{0};
    DynamicArray<int> distances{0};
    int relaxed = 0;
    int improved = 0;

    void settle(int vertex, int distance) {
        const int size = order.get_size();
        order.resize(size + 1);
        distances.resize(size + 1);
        order.set(vertex, size);
        distances.set(distance, size);
    }

    void relax(int, int, bool better, int) {
        ++relaxed;
        if (better)
            ++improved;
    }
};

DirectedGraph<int> sample_graph() {
    DirectedGraph<int> graph(5);
    graph.add_edge(0, 1, 8);
    graph.add_edge(0, 2, 1);
    graph.add_edge(2, 1, 2);
    graph.add_edge(1, 3, 1);
    graph.add_edge(3, 0, 5);
    return graph;
}

TEST(DijkstraObserver, DoesNotChangeTheResultAndSeesEveryStep) {
    const auto graph = sample_graph();
    for (auto method : {DijkstraMethod::Scan, DijkstraMethod::Heap}) {
        CountingObserver observer;
        const auto watched = dijkstra(graph, 0, method, observer);
        const auto plain = dijkstra(graph, 0, method);
        for (int vertex = 0; vertex < 5; ++vertex) {
            EXPECT_EQ(watched.status(vertex), plain.status(vertex));
            if (plain.status(vertex) == PathStatus::Finite)
                EXPECT_EQ(watched.distance(vertex).value, plain.distance(vertex).value);
        }
        // Закрыты все достижимые вершины (0, 2, 1, 3), каждая один раз, по неубыванию расстояния
        ASSERT_EQ(observer.order.get_size(), 4);
        EXPECT_EQ(observer.order.get(0), 0);
        EXPECT_EQ(observer.order.get(1), 2);
        EXPECT_EQ(observer.order.get(2), 1);
        EXPECT_EQ(observer.order.get(3), 3);
        for (int i = 1; i < 4; ++i)
            EXPECT_LE(observer.distances.get(i - 1), observer.distances.get(i));
        EXPECT_EQ(observer.relaxed, 5);  // каждое ребро из достижимых вершин проверено ровно раз
        EXPECT_EQ(observer.improved, 4); // 0->1 (8), 0->2, 2->1 (3), 1->3
    }
}

TEST(SearchTrace, ReplayEndsWithTheSameTimesAsThePlan) {
    campus::CampusMap map;
    for (auto method : {DijkstraMethod::Scan, DijkstraMethod::Heap}) {
        campus::SearchTrace trace(campus::DispatchA);
        const auto plan = map.plan_route(campus::DispatchA, campus::Dormitory, method, trace);
        ASSERT_TRUE(plan.has_route());
        ASSERT_GT(trace.size(), 0);

        const auto before = campus::replay(trace, 0);
        EXPECT_TRUE(before.reached.get(campus::DispatchA)); // в начале в очереди только старт
        EXPECT_FALSE(before.settled.get(campus::DispatchA));
        EXPECT_FALSE(before.reached.get(campus::Dormitory));

        const auto after = campus::replay(trace, trace.size());
        EXPECT_TRUE(after.settled.get(campus::Dormitory));
        EXPECT_EQ(after.distance.get(campus::Dormitory), plan.minutes);
        // Путь по родителям совпадает с маршрутом плана
        int place = campus::Dormitory;
        for (int i = plan.route.get_size() - 1; i > 0; --i) {
            EXPECT_EQ(place, plan.route.get(i));
            place = after.parent.get(place);
        }
        EXPECT_EQ(place, campus::DispatchA);
    }
}

TEST(SearchTrace, SessionRecordsANewSearchForEveryNewPlan) {
    campus::DeliverySession session; // по умолчанию: ближайший пункт отправки до корпуса Б
    EXPECT_TRUE(session.trace().reversed()); // поиск от получателя по развёрнутой карте
    EXPECT_EQ(session.trace().start(), campus::BuildingB);
    const int revision = session.revision();

    session.choose_place(campus::DispatchB);
    session.choose_place(campus::Canteen);
    EXPECT_EQ(session.revision(), revision + 2);
    EXPECT_FALSE(session.trace().reversed());
    EXPECT_EQ(session.trace().start(), campus::DispatchB);
    const auto last = campus::replay(session.trace(), session.trace().size());
    EXPECT_EQ(last.distance.get(campus::Canteen), session.plan().minutes);

    session.change_deadline(1); // срок не меняет план - поиск не перезапускается
    EXPECT_EQ(session.revision(), revision + 2);
}

TEST(SearchTrace, NoSearchUntilBothPlacesAreChosenAndNewMethodRestartsIt) {
    campus::DeliverySession session;
    session.clear_selection(); // так начинает работу окно
    EXPECT_FALSE(session.has_selection());
    EXPECT_EQ(session.trace().size(), 0);

    session.choose_method(DijkstraMethod::Scan); // версию можно выбрать заранее, поиск не начинается
    session.choose_place(campus::DispatchA);     // выбрано только «откуда»
    EXPECT_FALSE(session.has_selection());
    EXPECT_EQ(session.trace().size(), 0);
    EXPECT_FALSE(session.plan().has_route());

    session.choose_place(campus::Dormitory);     // выбрано и «куда» - поиск запущен
    EXPECT_TRUE(session.has_selection());
    EXPECT_GT(session.trace().size(), 0);
    EXPECT_TRUE(session.plan().has_route());
    const int minutes = session.plan().minutes;

    const int revision = session.revision();
    session.choose_method(DijkstraMethod::Heap); // другая версия - новый поиск, ответ тот же
    EXPECT_EQ(session.revision(), revision + 1);
    EXPECT_GT(session.trace().size(), 0);
    EXPECT_EQ(session.plan().minutes, minutes);
}

TEST(SearchTrace, ShowsHowEachVersionChoosesTheNearestPlace) {
    campus::CampusMap map;
    campus::SearchTrace scan(campus::DispatchA);
    campus::SearchTrace heap(campus::DispatchA);
    map.plan_route(campus::DispatchA, campus::Bridge, DijkstraMethod::Scan, scan);
    map.plan_route(campus::DispatchA, campus::Bridge, DijkstraMethod::Heap, heap);
    EXPECT_FALSE(scan.uses_heap());
    EXPECT_TRUE(heap.uses_heap());
    ASSERT_EQ(scan.size(), heap.size()); // порядок шагов одинаковый - отличается только выбор ближайшего

    int settled = 0;
    int pushes = 0;
    int decreases = 0;
    for (int i = 0; i < heap.size(); ++i) {
        const auto& s = scan.step(i);
        const auto& h = heap.step(i);
        EXPECT_EQ(s.from, h.from);
        EXPECT_EQ(s.heap, campus::HeapAction::None); // линейная кучей не пользуется
        if (h.kind == campus::SearchStepKind::Settle) {
            ++settled;
            EXPECT_EQ(s.scanned, campus::PlaceCount); // линейная каждый раз смотрит все места
            EXPECT_TRUE(h.popped);                    // куча просто снимает минимум
            EXPECT_EQ(h.scanned, 0);
        } else if (h.improved) {
            EXPECT_NE(h.heap, campus::HeapAction::None); // улучшенный путь всегда попадает в кучу
            (h.heap == campus::HeapAction::Push ? pushes : decreases)++;
        }
    }
    const auto scan_end = campus::replay(scan, scan.size());
    const auto heap_end = campus::replay(heap, heap.size());
    EXPECT_EQ(scan_end.scanned_total, settled * campus::PlaceCount);
    EXPECT_EQ(heap_end.heap_operations, 1 + pushes + decreases + settled); // + push старта
    EXPECT_GT(decreases, 0); // на этом маршруте ключи в куче уменьшаются (например, у Столовой)
    for (int place = 0; place < campus::PlaceCount; ++place)
        EXPECT_FALSE(heap_end.in_heap.get(place)); // в конце куча пуста
}
