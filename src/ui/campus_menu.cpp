#include "ui/campus_menu.hpp"

#include <iostream>
#include <limits>

#include "campus/delivery.hpp"
#include "ui/console_input.hpp"

namespace {

void ShowCampus(const campus::CampusMap& map)
{
    std::cout << "Open passages (each arrow shows a direction):\n";
    const auto& edges = map.graph().edges();
    if (edges.get_size() == 0)
        std::cout << "No open passages.\n";

    for (int i = 0; i < edges.get_size(); ++i)
    {
        const auto& edge = edges.get(i);
        std::cout << '#' << edge.id << ": " << campus::places[edge.from].name << " -> "
                  << campus::places[edge.to].name << ", " << edge.weight << " min\n";
    }
}

int ReadDestination()
{
    std::cout << "Destinations:\n";
    for (int vertex = 0; vertex < campus::PlaceCount; ++vertex)
    {
        if (campus::is_destination(vertex))
            std::cout << "  " << vertex << ". " << campus::places[vertex].name << '\n';
    }

    while (true)
    {
        std::cout << "Destination number: ";
        const int vertex = ReadInt();
        if (campus::is_destination(vertex))
            return vertex;
        std::cout << "Choose one of the listed destinations.\n";
    }
}

void PlanDelivery(const campus::CampusMap& map)
{
    const int destination = ReadDestination();
    std::cout << "Delivery time limit (minutes): ";
    const int deadline = ReadIntInRange(0, std::numeric_limits<int>::max());
    std::cout << "Dijkstra version (1 = linear scan, 2 = binary heap): ";
    const auto method = ReadIntInRange(1, 2) == 1 ? DijkstraMethod::Scan : DijkstraMethod::Heap;
    const auto plan = map.plan_delivery(destination, method);

    std::cout << "Destination: " << campus::places[destination].name << '\n';
    if (!plan.has_route())
    {
        std::cout << "No dispatch point can reach the destination.\n";
        return;
    }

    std::cout << "Best dispatch point: " << campus::places[plan.dispatch].name
              << "\nTravel time: " << plan.minutes << " min (limit: " << deadline << " min)\n"
              << "Route: " << campus::places[plan.route.get(0)].name;
    for (int i = 1; i < plan.route.get_size(); ++i)
        std::cout << " -> " << campus::places[plan.route.get(i)].name;
    std::cout << '\n';

    if (plan.meets_deadline(deadline))
        std::cout << "Delivery is within the time limit.\n";
    else
        std::cout << "Delivery is late by " << plan.minutes - deadline << " min.\n";
}

void ClosePassage(campus::CampusMap& map)
{
    ShowCampus(map);
    if (map.graph().edge_count() == 0)
        return;

    std::cout << "Edge ID to close: ";
    const int id = ReadIntInRange(1, std::numeric_limits<int>::max());
    if (map.close_passage(id))
        std::cout << "Closed passage #" << id << ".\n";
    else
        std::cout << "Passage #" << id << " is unknown or already closed.\n";
}

} // Безымянное пространство имён

void RunCampusMenu(campus::CampusMap& map)
{
    while (true)
    {
        std::cout << "\nCampus delivery (demo map)\n"
                  << "1. Show map\n"
                  << "2. Plan delivery\n"
                  << "3. Close a passage direction\n"
                  << "4. Reset map\n"
                  << "0. Back to main menu\n"
                  << "Choice: ";
        switch (ReadIntInRange(0, 4))
        {
            case 0:
                return;
            case 1:
                ShowCampus(map);
                break;
            case 2:
                PlanDelivery(map);
                break;
            case 3:
                ClosePassage(map);
                break;
            case 4:
                map.reset();
                std::cout << "Demo map restored.\n";
                break;
        }
    }
}
