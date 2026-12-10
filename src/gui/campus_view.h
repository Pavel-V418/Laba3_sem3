#pragma once

#include <windows.h>
#include <gdiplus.h>

#include "campus/delivery_session.h"

namespace campus_gui {

constexpr int canvas_width = 1524;
constexpr int canvas_height = 910;

// Действие — то, что можно нажать мышью или выбрать клавиатурой.
// Кнопки и поля панели — 0..ControlCount-1, места на карте — place_action + номер места,
// проходы — passage_action + индекс ребра.
enum Control { Shorter, Longer, Scan, Heap, Reset, SourceField, DestinationField, NearestDispatch, ControlCount };
constexpr int place_action = 50;
constexpr int passage_action = 100;
constexpr int no_action = -1;

struct Viewport {
    float scale;
    float left;
    float top;
};

Viewport viewport(int width, int height);
int hit_test(const campus::DeliverySession& session, Gdiplus::PointF point);
void activate(campus::DeliverySession& session, int action);
void paint(Gdiplus::Graphics& graphics, const campus::DeliverySession& session,
           Viewport view, int hovered, int focused);

// Порядок обхода по Tab: кнопки, затем места, затем проходы.
int action_count(const campus::DeliverySession& session);
int action_at_position(const campus::DeliverySession& session, int position);
int position_of_action(const campus::DeliverySession& session, int action);

} // Пространство имён campus_gui
