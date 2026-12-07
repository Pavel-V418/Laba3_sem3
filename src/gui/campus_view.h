#pragma once

#include <windows.h>
#include <gdiplus.h>

#include "campus/delivery_session.h"

namespace campus_gui {

constexpr int canvas_width = 1200;
constexpr int canvas_height = 760;
constexpr int passage_action = 100;
constexpr int no_action = -1;

enum Control { Building, Workshop, Shorter, Longer, Scan, Heap, Reset, ControlCount };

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

} // Пространство имён campus_gui
