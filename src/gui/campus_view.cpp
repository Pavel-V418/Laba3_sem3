#include "campus_view.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace campus_gui {
namespace {

using namespace Gdiplus;

const Color ink(0xff162e36);
const Color muted(0xff496168);
const Color background(0xfff0f3f0);
const Color paper(0xffffffff);
const Color map_background(0xfff4f7f4);
const Color border(0xffdbe5e1);
const Color quiet_edge(0xff829d98);
const Color teal(0xff006d59);
const Color teal_tint(0xffe3f3eb);
const Color rust(0xffa43f2d);
const Color rust_tint(0xffffece7);
const Color focus_ring(0xff284f9b);
// Цвета пошагового показа Дейкстры
const Color settled_ink(0xff2f5d9e);   // место закрыто: время окончательное
const Color settled_tint(0xffdde8f7);
const Color queue_ink(0xffb26a00);     // место в очереди: путь найден, но может улучшиться
const Color queue_tint(0xfffff0d2);
const Color improved_edge(0xff1f9d55); // проверенный проход улучшил путь
const Color rejected_edge(0xffc0392b); // проверенный проход не улучшил путь

// Центры мест на карте (порядок как в campus::PlaceId). Сетка: 5 столбцов через 220, 4 ряда через 160.
const PointF points[campus::PlaceCount] = {
    {150, 285},  // Пункт А
    {590, 765},  // Пункт Б
    {1030, 285}, // Пункт В
    {370, 285},  // Центральный проход
    {150, 445},  // Парковка
    {370, 605},  // Библиотека
    {590, 445},  // Площадь
    {810, 605},  // Мост
    {810, 285},  // Аллея
    {590, 285},  // Корпус Б
    {370, 445},  // Мастерская
    {810, 445},  // Столовая
    {1030, 445}, // Общежитие
    {1030, 605}  // Спортзал
};

const wchar_t* const labels[campus::PlaceCount] = {
    L"Пункт А", L"Пункт Б", L"Пункт В",
    L"Центр. проход", L"Парковка", L"Библиотека", L"Площадь", L"Мост", L"Аллея",
    L"Корпус Б", L"Мастерская", L"Столовая", L"Общежитие", L"Спортзал"
};

// Место на карте рисуется прямоугольником с подписью внутри
constexpr float node_half_width = 64;
constexpr float node_half_height = 20;

const RectF controls[ControlCount] = {
    {1172, 374, 42, 42},  // Shorter
    {1428, 374, 42, 42},  // Longer
    {1172, 460, 146, 43}, // Scan
    {1324, 460, 146, 43}, // Heap
    {950, 141, 158, 36},  // Reset
    {1172, 200, 232, 40}, // SourceField
    {1172, 274, 298, 40}, // DestinationField
    {1412, 200, 58, 40},  // NearestDispatch
    {1080, 922, 52, 44},  // StepBack
    {1140, 922, 132, 44}, // PlayPause
    {1280, 922, 52, 44},  // StepForward
    {1340, 922, 130, 44}  // ShowResult
};

RectF node_box(int vertex)
{
    const PointF p = points[vertex];
    return {p.X - node_half_width, p.Y - node_half_height, 2 * node_half_width, 2 * node_half_height};
}

struct PassageGeometry {
    PointF start;
    PointF end;
    RectF label;
};

// Есть ли на карте встречное ребро (проход открыт в обе стороны)
bool has_reverse(const DynamicArray<Edge<int>>& passages, const Edge<int>& edge)
{
    for (int index = 0; index < passages.get_size(); ++index)
    {
        const auto& other = passages.get(index);
        if (other.from == edge.to && other.to == edge.from)
            return true;
    }
    return false;
}

// На каком расстоянии от центра места луч в направлении (ux, uy) выходит за его прямоугольник
float exit_distance(float ux, float uy)
{
    const float by_x = std::fabs(ux) < 1e-6f ? 1e9f : node_half_width / std::fabs(ux);
    const float by_y = std::fabs(uy) < 1e-6f ? 1e9f : node_half_height / std::fabs(uy);
    return std::min(by_x, by_y);
}

PassageGeometry geometry(const campus::DeliverySession& session, int index)
{
    const auto& edge = session.passages().get(index);
    PointF start = points[edge.from];
    PointF end = points[edge.to];
    const float length = std::hypot(end.X - start.X, end.Y - start.Y);
    const float ux = (end.X - start.X) / length;
    const float uy = (end.Y - start.Y) / length;
    const float nx = -uy; // перпендикуляр: у встречных рёбер он смотрит в разные стороны
    const float ny = ux;

    // Встречные рёбра разводим на две полосы, чтобы стрелки не накладывались
    const bool two_way = has_reverse(session.passages(), edge);
    const float lane = two_way ? 8.0f : 0.0f;
    start.X += lane * nx;
    start.Y += lane * ny;
    end.X += lane * nx;
    end.Y += lane * ny;

    // Линия начинается и заканчивается у границы прямоугольников мест
    const float trim = exit_distance(ux, uy);
    start.X += (trim + 4) * ux;
    start.Y += (trim + 4) * uy;
    end.X -= (trim + 6) * ux;
    end.Y -= (trim + 6) * uy;

    // Плашка с номером и временем: у горизонтальных рёбер — над/под линией,
    // у встречных вертикальных — ближе к своему началу, у встречных диагональных — сбоку от линии.
    const bool horizontal = std::fabs(uy) < 0.3f;
    const bool vertical = std::fabs(ux) < 0.3f;
    PointF pill((start.X + end.X) / 2, (start.Y + end.Y) / 2);
    if (horizontal)
    {
        if (two_way)
        {
            pill.X += 21 * nx;
            pill.Y += 21 * ny;
        }
        else
        {
            pill.Y -= 21;
        }
    }
    else if (two_way && vertical)
    {
        pill.X = start.X + 0.35f * (end.X - start.X);
        pill.Y = start.Y + 0.35f * (end.Y - start.Y);
    }
    else if (two_way)
    {
        pill.X += 16 * nx;
        pill.Y += 16 * ny;
    }
    return {start, end, {pill.X - 40, pill.Y - 12, 80, 24}};
}

float line_distance(PointF point, PassageGeometry edge)
{
    const float dx = edge.end.X - edge.start.X;
    const float dy = edge.end.Y - edge.start.Y;
    const float projected = std::clamp(((point.X - edge.start.X) * dx + (point.Y - edge.start.Y) * dy)
                                      / (dx * dx + dy * dy), 0.0f, 1.0f);
    return std::hypot(point.X - edge.start.X - projected * dx, point.Y - edge.start.Y - projected * dy);
}

void rounded(Graphics& graphics, const RectF& rect, float radius, Color fill,
             Color outline = Color(0), float stroke = 1)
{
    const float d = 2 * radius;
    GraphicsPath path;
    path.AddArc(rect.X, rect.Y, d, d, 180, 90);
    path.AddArc(rect.GetRight() - d, rect.Y, d, d, 270, 90);
    path.AddArc(rect.GetRight() - d, rect.GetBottom() - d, d, d, 0, 90);
    path.AddArc(rect.X, rect.GetBottom() - d, d, d, 90, 90);
    path.CloseFigure();
    const SolidBrush brush(fill);
    graphics.FillPath(&brush, &path);
    if (outline.GetAlpha() != 0)
    {
        const Pen pen(outline, stroke);
        graphics.DrawPath(&pen, &path);
    }
}

void text(Graphics& graphics, const std::wstring& value, const RectF& rect, float size,
          Color color, bool bold = false, bool centered = false)
{
    const FontFamily segoe(L"Segoe UI");
    const FontFamily* family = segoe.IsAvailable() ? &segoe : FontFamily::GenericSansSerif();
    const Font font(family, size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    const SolidBrush brush(color);
    StringFormat format;
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    format.SetLineAlignment(StringAlignmentCenter);
    if (centered)
        format.SetAlignment(StringAlignmentCenter);
    graphics.DrawString(value.c_str(), static_cast<INT>(value.size()), &font, rect, &format, &brush);
}

void circle(Graphics& graphics, PointF center, float radius, Color fill, Color outline, float stroke = 1)
{
    const RectF bounds(center.X - radius, center.Y - radius, 2 * radius, 2 * radius);
    const SolidBrush brush(fill);
    graphics.FillEllipse(&brush, bounds);
    if (outline.GetAlpha() != 0)
    {
        const Pen pen(outline, stroke);
        graphics.DrawEllipse(&pen, bounds);
    }
}

void line(Graphics& graphics, PointF from, PointF to, Color color, float width, bool dashed = false)
{
    Pen pen(color, width);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    if (dashed)
        pen.SetDashStyle(DashStyleDash);
    graphics.DrawLine(&pen, from, to);
}

void arrow(Graphics& graphics, PassageGeometry edge, Color color, float width, bool dashed)
{
    line(graphics, edge.start, edge.end, color, width, dashed);
    const float dx = edge.end.X - edge.start.X;
    const float dy = edge.end.Y - edge.start.Y;
    const float length = std::hypot(dx, dy);
    const float ux = dx / length;
    const float uy = dy / length;
    const PointF points[] = {
        edge.end,
        {edge.end.X - 10 * ux + 5 * uy, edge.end.Y - 10 * uy - 5 * ux},
        {edge.end.X - 10 * ux - 5 * uy, edge.end.Y - 10 * uy + 5 * ux}
    };
    const SolidBrush brush(color);
    graphics.FillPolygon(&brush, points, 3);
}

void button(Graphics& graphics, const RectF& bounds, int action, const std::wstring& label, bool active,
            int hovered, int focused)
{
    const Color fill = active ? teal : hovered == action ? teal_tint : paper;
    const Color stroke = focused == action ? focus_ring : active ? teal : border;
    rounded(graphics, bounds, 9, fill, stroke, focused == action ? 2 : 1);
    text(graphics, label, bounds, 15, active ? paper : ink, true, true);
}

// Значок типа места: склад (пункт отправки), здание (получатель) или три точки (перекрёсток)
void kind_icon(Graphics& graphics, PointF p, campus::PlaceKind kind, Color color)
{
    const Pen pen(color, 1.6f);
    if (kind == campus::PlaceKind::Dispatch)
    {
        graphics.DrawRectangle(&pen, p.X - 7, p.Y - 6, 14.0f, 12.0f);
        line(graphics, {p.X, p.Y - 6}, {p.X, p.Y + 1}, color, 1.6f);
        line(graphics, {p.X - 3, p.Y - 2}, {p.X + 3, p.Y - 2}, color, 1.6f);
    }
    else if (kind == campus::PlaceKind::Destination)
    {
        graphics.DrawRectangle(&pen, p.X - 6, p.Y - 8, 12.0f, 15.0f);
        line(graphics, {p.X - 3, p.Y - 3}, {p.X + 3, p.Y - 3}, color, 1.6f);
        line(graphics, {p.X - 3, p.Y + 2}, {p.X + 3, p.Y + 2}, color, 1.6f);
    }
    else
    {
        circle(graphics, {p.X - 5, p.Y}, 1.8f, color, Color(0));
        circle(graphics, {p.X, p.Y}, 1.8f, color, Color(0));
        circle(graphics, {p.X + 5, p.Y}, 1.8f, color, Color(0));
    }
}

bool on_route(const campus::DeliverySession& session, int vertex)
{
    const auto& route = session.plan().route;
    for (int i = 0; i < route.get_size(); ++i)
    {
        if (route.get(i) == vertex)
            return true;
    }
    return false;
}

// Идёт ли сейчас пошаговый показ (результат ещё не показан)
bool searching(const campus::DeliverySession& session, const Animation& animation)
{
    return session.trace().size() > 0 && animation.shown < session.trace().size();
}

// Индекс открытого прохода, по которому Дейкстра прошла from -> to.
// Если поиск шёл по развёрнутой карте, на настоящей карте это проход to -> from.
int passage_of(const campus::DeliverySession& session, int from, int to)
{
    if (session.trace().reversed())
        std::swap(from, to);
    for (int index = 0; index < session.passages().get_size(); ++index)
    {
        const auto& edge = session.passages().get(index);
        if (edge.from == from && edge.to == to && !session.is_closed(index))
            return index;
    }
    return -1;
}

std::wstring quoted(int place)
{
    return L"«" + std::wstring(labels[place]) + L"»";
}

std::wstring minutes(int value)
{
    return std::to_wstring(value) + L" мин";
}

void paint_header(Graphics& graphics)
{
    rounded(graphics, {32, 32, 52, 52}, 14, teal);
    line(graphics, {45, 70}, {57, 48}, paper, 2.4f);
    line(graphics, {57, 48}, {71, 61}, paper, 2.4f);
    circle(graphics, {45, 70}, 3.5f, paper, Color(0));
    circle(graphics, {57, 48}, 3.5f, paper, Color(0));
    circle(graphics, {71, 61}, 3.5f, paper, Color(0));
    text(graphics, L"Доставка по кампусу", {101, 27, 600, 40}, 32, ink, true);
    text(graphics, L"Планирование маршрута и времени доставки", {102, 69, 620, 23}, 16, muted);
    rounded(graphics, {1312, 45, 180, 29}, 14, teal_tint);
    text(graphics, L"Учебная карта", {1312, 45, 180, 29}, 14, teal, true, true);
}

void paint_passages(Graphics& graphics, const campus::DeliverySession& session, const Animation& animation,
                    const campus::SearchSnapshot& snapshot, int hovered, int focused)
{
    const int count = session.passages().get_size();
    const bool search = searching(session, animation);
    // Пока идёт показ, итоговый маршрут не выделяем: его ещё "не нашли"
    const auto on_final_route = [&](int index) { return !search && session.is_on_route(index); };

    int current = -1; // проход, который проверяется на текущем шаге
    bool current_improved = false;
    if (search)
    {
        // Лучшие известные пути: подложка под проходами, по которым сейчас дошли до мест
        for (int place = 0; place < campus::PlaceCount; ++place)
        {
            const int parent = snapshot.parent.get(place);
            const int index = parent < 0 ? -1 : passage_of(session, parent, place);
            if (index >= 0)
            {
                const auto shape = geometry(session, index);
                line(graphics, shape.start, shape.end, snapshot.settled.get(place) ? settled_tint : queue_tint, 12);
            }
        }
        if (animation.shown > 0)
        {
            const auto& step = session.trace().step(animation.shown - 1);
            if (step.kind == campus::SearchStepKind::Relax)
            {
                current = passage_of(session, step.from, step.to);
                current_improved = step.improved;
            }
        }
    }

    for (int index = 0; index < count; ++index)
    {
        const auto shape = geometry(session, index);
        if (on_final_route(index))
            line(graphics, shape.start, shape.end, Color(0xffc7e9dc), 12);
    }
    for (int index = 0; index < count; ++index)
    {
        const bool closed = session.is_closed(index);
        const bool selected = on_final_route(index);
        if (index == current)
        {
            arrow(graphics, geometry(session, index), current_improved ? improved_edge : rejected_edge, 4.5f, false);
            continue;
        }
        const bool hovered_edge = hovered == passage_action + index;
        const Color color = closed ? rust : selected || hovered_edge ? teal : quiet_edge;
        arrow(graphics, geometry(session, index), color, selected ? 4 : 2.2f, closed);
    }
    for (int index = 0; index < count; ++index)
    {
        const auto& edge = session.passages().get(index);
        const auto shape = geometry(session, index);
        const bool closed = session.is_closed(index);
        const bool selected = on_final_route(index);
        const bool highlighted = hovered == passage_action + index || focused == passage_action + index;
        const Color fill = closed ? rust_tint : selected ? teal : hovered == passage_action + index ? teal_tint : paper;
        const Color outline = focused == passage_action + index ? focus_ring
            : closed ? rust : selected || highlighted ? teal : border;
        rounded(graphics, shape.label, 11, fill, outline, highlighted ? 2 : 1);
        const auto label = L"#" + std::to_wstring(edge.id) + L" · " + std::to_wstring(edge.weight) + L" мин";
        text(graphics, label, shape.label, 11, closed ? rust : selected ? paper : ink, true, true);
    }
}

// Метка над местом: откуда или куда везём
void place_tag(Graphics& graphics, int vertex, bool is_start, bool is_finish)
{
    const PointF p = points[vertex];
    const RectF box = node_box(vertex);
    const wchar_t* tag = is_start && is_finish ? L"Откуда и куда" : is_start ? L"Откуда" : L"Куда";
    const float width = is_start && is_finish ? 104.0f : 64.0f;
    const RectF bounds(p.X - width / 2, box.Y - 27, width, 20);
    rounded(graphics, bounds, 10, is_finish && !is_start ? rust : ink);
    text(graphics, tag, bounds, 11, paper, true, true);
}

void distance_badge(Graphics& graphics, const campus::SearchSnapshot& snapshot, int vertex);

// Место во время показа: цвет по состоянию в алгоритме (закрыто / в очереди / ещё не найдено)
void paint_search_node(Graphics& graphics, const campus::DeliverySession& session, const Animation& animation,
                       const campus::SearchSnapshot& snapshot, int vertex, int hovered, int focused)
{
    const int action = place_action + vertex;
    const bool nearest = session.source() == campus::DeliverySession::nearest_dispatch;
    const bool is_start = !nearest && vertex == session.source();
    const bool is_finish = vertex == session.destination();
    const bool interactive = hovered == action || focused == action;
    const bool settled = snapshot.settled.get(vertex);
    const bool queued = snapshot.reached.get(vertex) && !settled;

    // Место, которое сейчас закрыли (последний показанный шаг)
    bool current = false;
    if (animation.shown > 0)
    {
        const auto& step = session.trace().step(animation.shown - 1);
        current = step.from == vertex;
    }

    const RectF box = node_box(vertex);
    if (current || interactive)
    {
        const RectF halo(box.X - 6, box.Y - 6, box.Width + 12, box.Height + 12);
        rounded(graphics, halo, 15, current ? queue_tint : teal_tint,
                focused == action ? focus_ring : current ? queue_ink : teal_tint, 2.5f);
    }
    const Color fill = settled ? settled_tint : queued ? queue_tint : paper;
    const Color outline = settled ? settled_ink : queued ? queue_ink : interactive ? teal : quiet_edge;
    rounded(graphics, box, 10, fill, outline, settled || queued || interactive ? 2 : 1.3f);

    const PointF p = points[vertex];
    kind_icon(graphics, {p.X - 48, p.Y}, campus::places[vertex].kind, settled ? settled_ink : teal);
    text(graphics, labels[vertex], {p.X - 36, p.Y - 12, 98, 24}, 13, ink, true, true);
    if (is_start || is_finish)
        place_tag(graphics, vertex, is_start, is_finish);
    distance_badge(graphics, snapshot, vertex);
}

// Время до места на текущем шаге показа: плашка под местом
void distance_badge(Graphics& graphics, const campus::SearchSnapshot& snapshot, int vertex)
{
    const RectF box = node_box(vertex);
    const RectF bounds(box.X + box.Width / 2 - 30, box.GetBottom() + 3, 60, 18);
    if (!snapshot.reached.get(vertex))
    {
        rounded(graphics, bounds, 9, paper, border);
        text(graphics, L"∞", bounds, 12, muted, true, true);
        return;
    }
    const bool settled = snapshot.settled.get(vertex);
    rounded(graphics, bounds, 9, settled ? settled_ink : queue_tint, settled ? settled_ink : queue_ink);
    text(graphics, minutes(snapshot.distance.get(vertex)), bounds, 12, settled ? paper : queue_ink, true, true);
}

void paint_node(Graphics& graphics, const campus::DeliverySession& session, const Animation& animation,
                const campus::SearchSnapshot& snapshot, int vertex, int hovered, int focused)
{
    if (searching(session, animation))
    {
        paint_search_node(graphics, session, animation, snapshot, vertex, hovered, focused);
        return;
    }

    const auto kind = campus::places[vertex].kind;
    const int action = place_action + vertex;
    const bool is_start = vertex == session.plan().dispatch ||
                          (session.plan().dispatch < 0 && vertex == session.source());
    const bool is_finish = vertex == session.destination();
    const bool emphasized = is_start || is_finish;
    const bool passing = !emphasized && on_route(session, vertex);
    const bool interactive = hovered == action || focused == action;

    const RectF box = node_box(vertex);
    if (emphasized || interactive)
    {
        const RectF halo(box.X - 5, box.Y - 5, box.Width + 10, box.Height + 10);
        rounded(graphics, halo, 14, teal_tint, focused == action ? focus_ring : teal_tint, 2);
    }
    const Color fill = emphasized ? teal : passing ? teal_tint : paper;
    const Color outline = emphasized || passing || interactive ? teal : quiet_edge;
    rounded(graphics, box, 10, fill, outline, emphasized || interactive ? 2 : 1.3f);

    const PointF p = points[vertex];
    const Color content = emphasized ? paper : teal;
    kind_icon(graphics, {p.X - 48, p.Y}, kind, content);
    text(graphics, labels[vertex], {p.X - 36, p.Y - 12, 98, 24}, 13, emphasized ? paper : ink, true, true);

    // Метка над местом: откуда или куда везём
    if (emphasized)
        place_tag(graphics, vertex, is_start, is_finish);
}

void paint_map(Graphics& graphics, const campus::DeliverySession& session, const Animation& animation,
               const campus::SearchSnapshot& snapshot, int hovered, int focused)
{
    rounded(graphics, {32, 114, 1098, 772}, 18, paper, border);
    text(graphics, L"Карта кампуса", {54, 135, 340, 34}, 23, ink, true);
    // Подсказка: какое поле заполнит следующий клик по месту
    const std::wstring step = session.choosing_source()
        ? L"Нажмите на место, ОТКУДА везём, затем на место, КУДА."
        : L"Теперь нажмите на место, КУДА везём.";
    text(graphics, step, {54, 173, 470, 24}, 14, teal, true);
    text(graphics, L"Клик по проходу закрывает или открывает его.", {526, 173, 410, 24}, 14, muted);
    button(graphics, controls[Reset], Reset, L"Сбросить карту", false, hovered, focused);
    rounded(graphics, {53, 211, 1056, 600}, 13, map_background, border);

    const SolidBrush grid(Color(0xffdce7e1));
    for (int y = 225; y < 805; y += 17)
    {
        for (int x = 68; x < 1103; x += 17)
            graphics.FillEllipse(&grid, static_cast<float>(x), static_cast<float>(y), 2.0f, 2.0f);
    }
    paint_passages(graphics, session, animation, snapshot, hovered, focused);
    for (int vertex = 0; vertex < campus::PlaceCount; ++vertex)
        paint_node(graphics, session, animation, snapshot, vertex, hovered, focused);

    // Легенда
    line(graphics, {56, 846}, {79, 846}, teal, 4);
    text(graphics, L"Текущий маршрут", {88, 835, 160, 22}, 14, muted);
    line(graphics, {255, 846}, {278, 846}, quiet_edge, 2);
    text(graphics, L"Открыт", {287, 835, 80, 22}, 14, muted);
    line(graphics, {369, 846}, {392, 846}, rust, 2.5f, true);
    text(graphics, L"Закрыт", {401, 835, 80, 22}, 14, muted);
    kind_icon(graphics, {500, 846}, campus::PlaceKind::Dispatch, teal);
    text(graphics, L"Пункт отправки", {513, 835, 140, 22}, 14, muted);
    kind_icon(graphics, {672, 846}, campus::PlaceKind::Junction, teal);
    text(graphics, L"Перекрёсток", {685, 835, 120, 22}, 14, muted);
    kind_icon(graphics, {822, 846}, campus::PlaceKind::Destination, teal);
    text(graphics, L"Получатель", {835, 835, 120, 22}, 14, muted);
}

// Поле «Откуда»/«Куда»: показывает выбранное место, подсвечено, пока его ждёт клик по карте
void field(Graphics& graphics, Control control, const std::wstring& value, bool waiting, int hovered, int focused)
{
    const RectF& bounds = controls[control];
    const Color fill = waiting ? teal_tint : hovered == control ? map_background : paper;
    const Color stroke = focused == control ? focus_ring : waiting ? teal : border;
    rounded(graphics, bounds, 9, fill, stroke, waiting || focused == control ? 2 : 1);
    text(graphics, value, {bounds.X + 12, bounds.Y, bounds.Width - 24, bounds.Height}, 15, ink, true);
}

void paint_settings(Graphics& graphics, const campus::DeliverySession& session, int hovered, int focused)
{
    rounded(graphics, {1150, 114, 342, 410}, 18, paper, border);
    text(graphics, L"Параметры доставки", {1172, 135, 298, 34}, 23, ink, true);

    const bool nearest = session.source() == campus::DeliverySession::nearest_dispatch;
    text(graphics, session.choosing_source() ? L"Откуда  · выберите на карте" : L"Откуда",
         {1172, 176, 298, 23}, 14, session.choosing_source() ? teal : muted, true);
    const bool no_source = session.source() == campus::DeliverySession::no_place;
    const bool no_destination = session.destination() == campus::DeliverySession::no_place;
    field(graphics, SourceField, nearest ? L"Ближайший пункт" : no_source ? L"Не выбрано" : labels[session.source()],
          session.choosing_source(), hovered, focused);
    button(graphics, controls[NearestDispatch], NearestDispatch, L"Авто", nearest, hovered, focused);
    text(graphics, !session.choosing_source() ? L"Куда  · выберите на карте" : L"Куда",
         {1172, 250, 298, 23}, 14, !session.choosing_source() ? teal : muted, true);
    field(graphics, DestinationField, no_destination ? L"Не выбрано" : labels[session.destination()],
          !session.choosing_source(), hovered, focused);

    text(graphics, L"Срок доставки", {1172, 346, 298, 23}, 14, muted, true);
    rounded(graphics, {1222, 374, 198, 42}, 9, map_background);
    text(graphics, std::to_wstring(session.deadline()) + L" мин", {1222, 374, 198, 42}, 18, ink, true, true);
    button(graphics, controls[Shorter], Shorter, L"−", false, hovered, focused);
    button(graphics, controls[Longer], Longer, L"+", false, hovered, focused);
    text(graphics, L"Версия Дейкстры", {1172, 432, 298, 23}, 14, muted, true);
    button(graphics, controls[Scan], Scan, L"Линейная", session.method() == DijkstraMethod::Scan, hovered, focused);
    button(graphics, controls[Heap], Heap, L"С кучей", session.method() == DijkstraMethod::Heap, hovered, focused);
}

void paint_result(Graphics& graphics, const campus::DeliverySession& session, const Animation& animation)
{
    rounded(graphics, {1150, 540, 342, 346}, 18, paper, border);
    text(graphics, L"Результат", {1172, 558, 162, 34}, 23, ink, true);
    if (!session.has_selection())
    {
        text(graphics, L"Места не выбраны", {1172, 620, 298, 35}, 24, ink, true);
        text(graphics, L"Нажмите на карте место, откуда везём,", {1172, 663, 298, 24}, 13, muted);
        text(graphics, L"затем место, куда. Можно выбрать «Авто»:", {1172, 687, 298, 24}, 13, muted);
        text(graphics, L"тогда везём из ближайшего пункта.", {1172, 711, 298, 24}, 13, muted);
        return;
    }
    if (searching(session, animation))
    {
        text(graphics, L"Идёт поиск…", {1172, 620, 298, 35}, 24, ink, true);
        text(graphics, L"Ответ появится, когда Дейкстра", {1172, 663, 298, 24}, 13, muted);
        text(graphics, L"закроет все достижимые места.", {1172, 687, 298, 24}, 13, muted);
        text(graphics, L"«К результату» — показать сразу.", {1172, 711, 298, 24}, 13, muted);
        return;
    }
    const auto& plan = session.plan();
    const bool on_time = plan.meets_deadline(session.deadline());
    const RectF badge(1354, 561, 116, 28);
    rounded(graphics, badge, 13, on_time ? teal_tint : rust_tint);
    text(graphics, !plan.has_route() ? L"Нет пути" : on_time ? L"В срок" : L"Опаздывает",
         badge, 13, on_time ? teal : rust, true, true);
    if (plan.status == campus::DeliveryStatus::InvalidDestination)
    {
        text(graphics, L"Нужен корпус", {1172, 620, 298, 35}, 24, ink, true);
        text(graphics, L"Ближайший пункт ищется только для корпусов.", {1172, 663, 298, 24}, 13, muted);
        text(graphics, L"Выберите корпус или укажите, откуда везём.", {1172, 687, 298, 24}, 13, muted);
        return;
    }
    if (!plan.has_route())
    {
        text(graphics, L"Пути нет", {1172, 620, 298, 35}, 24, ink, true);
        text(graphics, L"Откройте проход или выберите другие места.", {1172, 663, 298, 24}, 13, muted);
        return;
    }

    text(graphics, std::to_wstring(plan.minutes) + L" мин", {1172, 597, 298, 47}, 36, ink, true);
    const std::wstring timing = on_time
        ? L"Лимит " + std::to_wstring(session.deadline()) + L" мин"
        : L"Опоздание: " + std::to_wstring(plan.minutes - session.deadline()) + L" мин";
    text(graphics, timing, {1172, 644, 298, 22}, 14, on_time ? muted : rust);
    line(graphics, {1174, 675}, {1468, 675}, border, 1);
    text(graphics, L"Маршрут", {1172, 684, 298, 20}, 14, muted, true);
    const int steps = plan.route.get_size();
    const float step = std::min(19.0f, 160.0f / static_cast<float>(steps)); // длинный маршрут сжимаем
    for (int i = 0; i < steps; ++i)
    {
        const float y = 713.0f + step * i;
        circle(graphics, {1178, y + 7}, 3, teal, Color(0));
        text(graphics, labels[plan.route.get(i)], {1191, y - 2, 279, 19}, 14, ink, i == 0);
    }
}

// Что произошло на последнем показанном шаге
std::wstring step_text(const campus::DeliverySession& session, const Animation& animation,
                       const campus::SearchSnapshot& snapshot)
{
    const auto& trace = session.trace();
    if (!session.has_selection())
        return L"Выберите на карте, откуда и куда везём, — после этого поиск покажется по шагам.";
    if (trace.size() == 0)
        return L"Поиск не запускался: ближайший пункт ищется только для корпусов-получателей.";
    if (animation.shown == 0)
        return L"Старт: в очереди только " + quoted(trace.start()) + L" со временем 0 мин, до остальных мест — ∞.";
    if (animation.shown >= trace.size())
        return session.plan().has_route()
            ? L"Готово: все достижимые места закрыты. Кратчайший маршрут выделен на карте."
            : L"Готово: все достижимые места закрыты, а до цели пути нет.";

    const auto& step = trace.step(animation.shown - 1);
    if (step.kind == campus::SearchStepKind::Settle)
        return L"Берём " + quoted(step.from) + L" — ближайшее из мест в очереди (" + minutes(step.distance)
            + L"). Его время окончательное, проверяем проходы из него.";

    // На развёрнутой карте проход идёт в обратную сторону
    const int from = trace.reversed() ? step.to : step.from;
    const int to = trace.reversed() ? step.from : step.to;
    const int index = passage_of(session, step.from, step.to);
    const int weight = index < 0 ? 0 : session.passages().get(index).weight;
    const int through = snapshot.distance.get(step.from) + weight;
    const std::wstring sum = minutes(snapshot.distance.get(step.from)) + L" + " + std::to_wstring(weight)
        + L" = " + minutes(through);
    const std::wstring head = L"Проход " + quoted(from) + L" → " + quoted(to) + L": " + sum;
    if (step.improved)
        return head + L" — короче, обновляем время " + quoted(step.to) + L".";
    return head + L" — не короче уже найденных " + minutes(step.distance) + L", оставляем.";
}

// Места в куче: «Площадь 9, Аллея 10» (по возрастанию ключа)
std::wstring heap_contents(const campus::SearchSnapshot& snapshot)
{
    std::wstring result;
    DynamicArray<bool> listed(campus::PlaceCount);
    for (int place = 0; place < campus::PlaceCount; ++place)
        listed.set(false, place);
    while (true)
    {
        int best = -1;
        for (int place = 0; place < campus::PlaceCount; ++place)
        {
            if (snapshot.in_heap.get(place) && !listed.get(place) &&
                (best < 0 || snapshot.distance.get(place) < snapshot.distance.get(best)))
                best = place;
        }
        if (best < 0)
            break;
        listed.set(true, best);
        result += (result.empty() ? L"" : L", ") + std::wstring(labels[best]) + L" "
            + std::to_wstring(snapshot.distance.get(best));
    }
    return result.empty() ? L"пусто" : result;
}

// Чем на этом шаге занята выбранная версия: перебор всех мест или операции с кучей
std::wstring method_text(const campus::DeliverySession& session, const Animation& animation,
                         const campus::SearchSnapshot& snapshot)
{
    const auto& trace = session.trace();
    const bool heap = trace.uses_heap();
    if (animation.shown == 0 || animation.shown >= trace.size())
        return heap ? L"Куча: " + heap_contents(snapshot) + L"."
                    : L"Линейная: очереди нет, ближайшее место каждый раз ищется перебором всех мест.";

    const auto& step = trace.step(animation.shown - 1);
    if (step.kind == campus::SearchStepKind::Settle)
    {
        if (heap)
            return L"Куча: pop_min снял с верха кучи " + quoted(step.from)
                + L" за O(log n), остальные места не просматривали. В куче: " + heap_contents(snapshot) + L".";
        return L"Линейная: чтобы выбрать " + quoted(step.from) + L", просмотрели все " + std::to_wstring(step.scanned)
            + L" мест (а ждали обработки только " + std::to_wstring(snapshot.queued + 1) + L") — O(V).";
    }
    if (!step.improved)
        return heap ? L"Куча не меняется: путь не улучшился. В куче: " + heap_contents(snapshot) + L"."
                    : L"Линейная: путь не улучшился, ничего не меняем.";
    if (!heap)
        return L"Линейная: новое время просто записали в массив — O(1); выбирать ближайшее будем перебором.";
    const std::wstring action = step.heap == campus::HeapAction::Push
        ? L"push: положили " + quoted(step.to) + L" в кучу"
        : L"decrease_key: уменьшили ключ " + quoted(step.to) + L" и подняли его вверх по куче";
    return L"Куча: " + action + L" — O(log n). В куче: " + heap_contents(snapshot) + L".";
}

void paint_search(Graphics& graphics, const campus::DeliverySession& session, const Animation& animation,
                  const campus::SearchSnapshot& snapshot, int hovered, int focused)
{
    rounded(graphics, {32, 902, 1460, 132}, 18, paper, border);
    const auto& trace = session.trace();
    const std::wstring method = session.method() == DijkstraMethod::Scan ? L"линейная" : L"с кучей";
    text(graphics, L"Ход алгоритма Дейкстры", {54, 910, 300, 32}, 20, ink, true);
    text(graphics, L"версия: " + method + L" · шаг " + std::to_wstring(animation.shown) + L" из "
         + std::to_wstring(trace.size()), {318, 912, 300, 30}, 14, muted, true);
    if (trace.reversed())
        text(graphics, L"Ищем ближайший пункт: поиск идёт от получателя по проходам назад.",
             {560, 912, 510, 30}, 13, muted);
    text(graphics, step_text(session, animation, snapshot), {54, 942, 1016, 26}, 15, ink, true);
    if (session.has_selection() && trace.size() > 0)
    {
        text(graphics, method_text(session, animation, snapshot), {54, 970, 1016, 24}, 14, settled_ink, true);
        // Итог, по которому видна разница в работе версий
        const std::wstring total = trace.uses_heap()
            ? L"Всего операций с кучей: " + std::to_wstring(snapshot.heap_operations)
            : L"Всего просмотрено мест при выборе ближайшего: " + std::to_wstring(snapshot.scanned_total);
        text(graphics, total, {1080, 976, 392, 24}, 13, ink, true);
    }

    // Легенда показа
    rounded(graphics, {56, 1008, 18, 14}, 4, settled_tint, settled_ink, 1.5f);
    text(graphics, L"закрыто (время окончательное)", {80, 1004, 230, 22}, 13, muted);
    rounded(graphics, {316, 1008, 18, 14}, 4, queue_tint, queue_ink, 1.5f);
    text(graphics, L"в очереди", {340, 1004, 90, 22}, 13, muted);
    line(graphics, {438, 1015}, {462, 1015}, improved_edge, 4);
    text(graphics, L"проход улучшил путь", {468, 1004, 160, 22}, 13, muted);
    line(graphics, {634, 1015}, {658, 1015}, rejected_edge, 4);
    text(graphics, L"не улучшил", {664, 1004, 100, 22}, 13, muted);
    text(graphics, L"∞ — путь ещё не найден", {772, 1004, 200, 22}, 13, muted);

    const bool done = finished(animation, session);
    button(graphics, controls[StepBack], StepBack, L"◀", false, hovered, focused);
    button(graphics, controls[PlayPause], PlayPause,
           animation.playing ? L"Пауза" : done ? L"Заново" : L"Пуск", animation.playing, hovered, focused);
    button(graphics, controls[StepForward], StepForward, L"▶", false, hovered, focused);
    button(graphics, controls[ShowResult], ShowResult, L"К результату", done, hovered, focused);
}

} // Безымянное пространство имён

bool finished(const Animation& animation, const campus::DeliverySession& session)
{
    return animation.shown >= session.trace().size();
}

bool sync(Animation& animation, const campus::DeliverySession& session)
{
    if (animation.revision == session.revision())
        return false;
    animation.revision = session.revision();
    animation.shown = 0;
    animation.playing = session.trace().size() > 0;
    return true;
}

void advance(Animation& animation, const campus::DeliverySession& session)
{
    if (!animation.playing)
        return;
    if (!finished(animation, session))
        ++animation.shown;
    if (finished(animation, session))
        animation.playing = false;
}

Viewport viewport(int width, int height)
{
    const float scale = std::min(static_cast<float>(width) / canvas_width,
                                 static_cast<float>(height) / canvas_height);
    return {scale, (width - canvas_width * scale) / 2, (height - canvas_height * scale) / 2};
}

int hit_test(const campus::DeliverySession& session, PointF point)
{
    for (int index = 0; index < ControlCount; ++index)
    {
        if (controls[index].Contains(point))
            return index;
    }
    for (int vertex = 0; vertex < campus::PlaceCount; ++vertex)
    {
        if (node_box(vertex).Contains(point))
            return place_action + vertex;
    }
    for (int index = 0; index < session.passages().get_size(); ++index)
    {
        if (geometry(session, index).label.Contains(point))
            return passage_action + index;
    }
    for (int index = 0; index < session.passages().get_size(); ++index)
    {
        if (line_distance(point, geometry(session, index)) < 7)
            return passage_action + index;
    }
    return no_action;
}

void activate(campus::DeliverySession& session, Animation& animation, int action)
{
    const int steps = session.trace().size();
    switch (action)
    {
        case StepBack:
            animation.playing = false;
            animation.shown = animation.shown > 0 ? animation.shown - 1 : 0;
            break;
        case PlayPause:
            if (finished(animation, session))
            {
                animation.shown = 0;
                animation.playing = steps > 0;
            }
            else
            {
                animation.playing = !animation.playing;
            }
            break;
        case StepForward:
            animation.playing = false;
            animation.shown = animation.shown < steps ? animation.shown + 1 : steps;
            break;
        case ShowResult:
            animation.playing = false;
            animation.shown = steps;
            break;
        case Shorter: session.change_deadline(-1); break;
        case Longer: session.change_deadline(1); break;
        case Scan: session.choose_method(DijkstraMethod::Scan); break;
        case Heap: session.choose_method(DijkstraMethod::Heap); break;
        case Reset: session.reset_passages(); break;
        case SourceField: session.pick_source(); break;
        case DestinationField: session.pick_destination(); break;
        case NearestDispatch: session.use_nearest_dispatch(); break;
        default:
            if (action >= passage_action)
                session.toggle_passage(action - passage_action);
            else if (action >= place_action)
                session.choose_place(action - place_action);
            break;
    }
}

int action_count(const campus::DeliverySession& session)
{
    return ControlCount + campus::PlaceCount + session.passages().get_size();
}

int action_at_position(const campus::DeliverySession& session, int position)
{
    if (position < ControlCount)
        return position;
    position -= ControlCount;
    if (position < campus::PlaceCount)
        return place_action + position;
    position -= campus::PlaceCount;
    return position < session.passages().get_size() ? passage_action + position : no_action;
}

int position_of_action(const campus::DeliverySession& session, int action)
{
    for (int position = 0; position < action_count(session); ++position)
    {
        if (action_at_position(session, position) == action)
            return position;
    }
    return no_action;
}

void paint(Graphics& graphics, const campus::DeliverySession& session, const Animation& animation,
           Viewport view, int hovered, int focused)
{
    const auto snapshot = campus::replay(session.trace(), animation.shown);
    graphics.Clear(background);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    const auto state = graphics.Save();
    graphics.TranslateTransform(view.left, view.top);
    graphics.ScaleTransform(view.scale, view.scale);
    paint_header(graphics);
    paint_map(graphics, session, animation, snapshot, hovered, focused);
    paint_settings(graphics, session, hovered, focused);
    paint_result(graphics, session, animation);
    paint_search(graphics, session, animation, snapshot, hovered, focused);
    graphics.Restore(state);
}

} // Пространство имён campus_gui
