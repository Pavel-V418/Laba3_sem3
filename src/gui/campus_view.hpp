#pragma once

#include <windows.h>
#include <gdiplus.h>

#include "campus/delivery_session.hpp"

namespace campus_gui {

constexpr int canvas_width = 1524;
constexpr int canvas_height = 1046;

// Действие — то, что можно нажать мышью или выбрать клавиатурой.
// Кнопки и поля панели — 0..ControlCount-1, места на карте — place_action + номер места,
// проходы — passage_action + индекс ребра.
enum Control { Shorter, Longer, Scan, Heap, Reset, SourceField, DestinationField, NearestDispatch,
               StepBack, PlayPause, StepForward, ShowResult, ControlCount };
constexpr int place_action = 50;
constexpr int passage_action = 100;
constexpr int no_action = -1;

// Пошаговый показ Дейкстры: сколько шагов журнала поиска уже показано и идёт ли проигрывание.
// Каждый новый план (выбрали места, закрыли проход, сменили версию) показывается с начала.
struct Animation {
    int shown = 0;
    bool playing = false;
    int revision = -1; // какой план сессии показываем
};
constexpr int animation_interval_ms = 650; // пауза между шагами

// Новый план в сессии -> начать показ сначала. Возвращает true, если показ перезапущен.
bool sync(Animation& animation, const campus::DeliverySession& session);
// Следующий шаг по таймеру; в конце проигрывание останавливается
void advance(Animation& animation, const campus::DeliverySession& session);
bool finished(const Animation& animation, const campus::DeliverySession& session);

struct Viewport {
    float scale;
    float left;
    float top;
};

Viewport viewport(int width, int height);
int hit_test(const campus::DeliverySession& session, Gdiplus::PointF point);
void activate(campus::DeliverySession& session, Animation& animation, int action);
void paint(Gdiplus::Graphics& graphics, const campus::DeliverySession& session, const Animation& animation,
           Viewport view, int hovered, int focused);

// Порядок обхода по Tab: кнопки, затем места, затем проходы.
int action_count(const campus::DeliverySession& session);
int action_at_position(const campus::DeliverySession& session, int position);
int position_of_action(const campus::DeliverySession& session, int action);

} // Пространство имён campus_gui
