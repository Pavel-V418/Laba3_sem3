#include "campus_view.h"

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

const PointF points[campus::PlaceCount] = {
    {123, 291}, {705, 600}, {337, 291},
    {631, 506}, {631, 291}, {337, 506}
};

const wchar_t* const labels[campus::PlaceCount] = {
    L"Пункт А", L"Пункт Б", L"Центральный проход",
    L"Библиотека", L"Корпус Б", L"Мастерская"
};

const RectF controls[ControlCount] = {
    {848, 204, 143, 40}, {1000, 204, 146, 40},
    {848, 286, 42, 42}, {1104, 286, 42, 42},
    {848, 377, 143, 43}, {1000, 377, 146, 43},
    {628, 141, 146, 36}
};

struct PassageGeometry {
    PointF start;
    PointF end;
    RectF label;
};

PassageGeometry geometry(const Edge<int>& edge)
{
    PointF start = points[edge.from];
    PointF end = points[edge.to];
    const bool across_library =
        (edge.from == campus::Library && edge.to == campus::Workshop) ||
        (edge.from == campus::Workshop && edge.to == campus::Library);
    if (across_library)
    {
        const float lane = edge.from == campus::Library ? -19.0f : 19.0f;
        start.Y += lane;
        end.Y += lane;
    }

    PointF pill((start.X + end.X) / 2, (start.Y + end.Y) / 2);
    if (edge.from == campus::DispatchB)
    {
        pill.X += 39;
        pill.Y -= 12;
    }

    const float dx = end.X - start.X;
    const float dy = end.Y - start.Y;
    const float length = std::hypot(dx, dy);
    const float trim = across_library ? 22.0f : 29.0f;
    start.X += trim * dx / length;
    start.Y += trim * dy / length;
    end.X -= trim * dx / length;
    end.Y -= trim * dy / length;
    return {start, end, {pill.X - 43, pill.Y - 13, 86, 26}};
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

void button(Graphics& graphics, Control control, const wchar_t* label, bool active,
            int hovered, int focused)
{
    const RectF& bounds = controls[control];
    const Color fill = active ? teal : hovered == control ? teal_tint : paper;
    const Color stroke = focused == control ? focus_ring : active ? teal : border;
    rounded(graphics, bounds, 9, fill, stroke, focused == control ? 2 : 1);
    text(graphics, label, bounds, 15, active ? paper : ink, true, true);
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
    rounded(graphics, {988, 45, 180, 29}, 14, teal_tint);
    text(graphics, L"Учебная карта", {988, 45, 180, 29}, 14, teal, true, true);
}

void paint_passages(Graphics& graphics, const campus::DeliverySession& session, int hovered, int focused)
{
    for (int index = 0; index < session.passages().get_size(); ++index)
    {
        const auto shape = geometry(session.passages().get(index));
        if (session.is_on_route(index))
            line(graphics, shape.start, shape.end, Color(0xffc7e9dc), 12);
    }
    for (int index = 0; index < session.passages().get_size(); ++index)
    {
        const bool closed = session.is_closed(index);
        const bool selected = session.is_on_route(index);
        const bool hovered_edge = hovered == passage_action + index;
        const Color color = closed ? rust : selected || hovered_edge ? teal : quiet_edge;
        arrow(graphics, geometry(session.passages().get(index)), color, selected ? 4 : 2.2f, closed);
    }
    for (int index = 0; index < session.passages().get_size(); ++index)
    {
        const auto& edge = session.passages().get(index);
        const auto shape = geometry(edge);
        const bool closed = session.is_closed(index);
        const bool selected = session.is_on_route(index);
        const bool highlighted = hovered == passage_action + index || focused == passage_action + index;
        const Color fill = closed ? rust_tint : selected ? teal : hovered == passage_action + index ? teal_tint : paper;
        const Color outline = focused == passage_action + index ? focus_ring
            : closed ? rust : selected || highlighted ? teal : border;
        rounded(graphics, shape.label, 12, fill, outline, highlighted ? 2 : 1);
        const auto label = L"#" + std::to_wstring(edge.id) + L" · " + std::to_wstring(edge.weight) + L" мин";
        text(graphics, label, shape.label, 12, closed ? rust : selected ? paper : ink, true, true);
    }
}

void paint_node(Graphics& graphics, const campus::DeliverySession& session, int vertex,
                int hovered, int focused)
{
    const auto p = points[vertex];
    const auto kind = campus::places[vertex].kind;
    const bool destination = kind == campus::PlaceKind::Destination;
    const int action = vertex == campus::BuildingB ? Building : Workshop;
    const bool emphasized = vertex == session.destination() || vertex == session.plan().dispatch;
    const bool interactive = destination && (hovered == action || focused == action);

    if (emphasized || interactive)
        circle(graphics, p, 31, teal_tint, destination && focused == action ? focus_ring : teal_tint, 2);
    const Color node_color = emphasized ? teal : paper;
    const Color icon_color = emphasized ? paper : teal;
    circle(graphics, p, 23, node_color, emphasized || interactive ? teal : border, 2);

    const Pen pen(icon_color, 1.8f);
    if (kind == campus::PlaceKind::Dispatch)
    {
        graphics.DrawRectangle(&pen, p.X - 9, p.Y - 8, 18.0f, 16.0f);
        line(graphics, {p.X, p.Y - 8}, {p.X, p.Y + 1}, icon_color, 1.8f);
        line(graphics, {p.X - 4, p.Y - 3}, {p.X + 4, p.Y - 3}, icon_color, 1.8f);
    }
    else if (destination)
    {
        graphics.DrawRectangle(&pen, p.X - 8, p.Y - 10, 16.0f, 19.0f);
        line(graphics, {p.X - 4, p.Y - 3}, {p.X + 4, p.Y - 3}, icon_color, 1.8f);
        line(graphics, {p.X - 4, p.Y + 3}, {p.X + 4, p.Y + 3}, icon_color, 1.8f);
    }
    else
    {
        circle(graphics, {p.X - 6, p.Y}, 2, icon_color, Color(0));
        circle(graphics, {p.X, p.Y}, 2, icon_color, Color(0));
        circle(graphics, {p.X + 6, p.Y}, 2, icon_color, Color(0));
    }

    const bool top = vertex == campus::DispatchA || vertex == campus::Passage || vertex == campus::BuildingB;
    const float label_center = vertex == campus::Library ? p.X - 25 : p.X;
    const RectF label(label_center - 104, p.Y + (top ? -61.0f : 29.0f), 208, 23);
    text(graphics, labels[vertex], label, 14, emphasized ? teal : ink, true, true);
}

void paint_map(Graphics& graphics, const campus::DeliverySession& session, int hovered, int focused)
{
    rounded(graphics, {32, 114, 770, 610}, 18, paper, border);
    text(graphics, L"Карта кампуса", {54, 135, 340, 34}, 23, ink, true);
    text(graphics, L"Выберите корпус и нажмите на проход, чтобы изменить его доступность.",
         {54, 173, 680, 24}, 14, muted);
    button(graphics, Reset, L"Сбросить карту", false, hovered, focused);
    rounded(graphics, {53, 211, 728, 446}, 13, map_background, border);

    const SolidBrush grid(Color(0xffdce7e1));
    for (int y = 225; y < 650; y += 17)
    {
        for (int x = 68; x < 775; x += 17)
            graphics.FillEllipse(&grid, static_cast<float>(x), static_cast<float>(y), 2.0f, 2.0f);
    }
    paint_passages(graphics, session, hovered, focused);
    for (int vertex = 0; vertex < campus::PlaceCount; ++vertex)
        paint_node(graphics, session, vertex, hovered, focused);

    line(graphics, {56, 691}, {79, 691}, teal, 4);
    text(graphics, L"Текущий маршрут", {88, 680, 167, 22}, 14, muted);
    line(graphics, {255, 691}, {278, 691}, quiet_edge, 2);
    text(graphics, L"Открыт", {287, 680, 90, 22}, 14, muted);
    line(graphics, {369, 691}, {392, 691}, rust, 2.5f, true);
    text(graphics, L"Закрыт", {401, 680, 90, 22}, 14, muted);
}

void paint_settings(Graphics& graphics, const campus::DeliverySession& session, int hovered, int focused)
{
    rounded(graphics, {826, 114, 342, 324}, 18, paper, border);
    text(graphics, L"Параметры доставки", {848, 135, 298, 34}, 23, ink, true);
    text(graphics, L"Пункт назначения", {848, 176, 298, 23}, 14, muted, true);
    button(graphics, Building, labels[campus::BuildingB], session.destination() == campus::BuildingB, hovered, focused);
    button(graphics, Workshop, labels[campus::Workshop], session.destination() == campus::Workshop, hovered, focused);
    text(graphics, L"Срок доставки", {848, 257, 298, 23}, 14, muted, true);
    rounded(graphics, {898, 286, 198, 42}, 9, map_background);
    text(graphics, std::to_wstring(session.deadline()) + L" мин", {898, 286, 198, 42}, 18, ink, true, true);
    button(graphics, Shorter, L"−", false, hovered, focused);
    button(graphics, Longer, L"+", false, hovered, focused);
    text(graphics, L"Версия Дейкстры", {848, 350, 298, 23}, 14, muted, true);
    button(graphics, Scan, L"Линейная", session.method() == DijkstraMethod::Scan, hovered, focused);
    button(graphics, Heap, L"С кучей", session.method() == DijkstraMethod::Heap, hovered, focused);
}

void paint_result(Graphics& graphics, const campus::DeliverySession& session)
{
    rounded(graphics, {826, 454, 342, 270}, 18, paper, border);
    text(graphics, L"Результат", {848, 472, 162, 34}, 23, ink, true);
    const auto& plan = session.plan();
    const bool on_time = plan.meets_deadline(session.deadline());
    const RectF badge(1030, 475, 116, 28);
    rounded(graphics, badge, 13, on_time ? teal_tint : rust_tint);
    text(graphics, !plan.has_route() ? L"Нет пути" : on_time ? L"В срок" : L"Опаздывает",
         badge, 13, on_time ? teal : rust, true, true);
    if (!plan.has_route())
    {
        text(graphics, L"Корпус недоступен", {848, 536, 298, 35}, 24, ink, true);
        text(graphics, L"Откройте проход или выберите другой корпус.", {848, 579, 298, 24}, 13, muted);
        return;
    }

    text(graphics, std::to_wstring(plan.minutes) + L" мин", {848, 513, 298, 47}, 36, ink, true);
    const std::wstring timing = on_time
        ? L"Лимит " + std::to_wstring(session.deadline()) + L" мин"
        : L"Опоздание: " + std::to_wstring(plan.minutes - session.deadline()) + L" мин";
    text(graphics, timing, {848, 560, 298, 22}, 14, on_time ? muted : rust);
    line(graphics, {850, 591}, {1144, 591}, border, 1);
    text(graphics, L"Маршрут", {848, 600, 298, 20}, 14, muted, true);
    for (int i = 0; i < plan.route.get_size(); ++i)
    {
        const float y = 629.0f + 17 * i;
        circle(graphics, {854, y + 7}, 3, teal, Color(0));
        text(graphics, labels[plan.route.get(i)], {867, y - 2, 279, 19}, 14, ink, i == 0);
    }
}

} // Безымянное пространство имён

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
    for (int vertex : {campus::BuildingB, campus::Workshop})
    {
        if (std::hypot(point.X - points[vertex].X, point.Y - points[vertex].Y) <= 32)
            return vertex == campus::BuildingB ? Building : Workshop;
    }
    for (int index = 0; index < session.passages().get_size(); ++index)
    {
        if (geometry(session.passages().get(index)).label.Contains(point))
            return passage_action + index;
    }
    for (int index = 0; index < session.passages().get_size(); ++index)
    {
        if (line_distance(point, geometry(session.passages().get(index))) < 7)
            return passage_action + index;
    }
    return no_action;
}

void activate(campus::DeliverySession& session, int action)
{
    switch (action)
    {
        case Building: session.choose_destination(campus::BuildingB); break;
        case Workshop: session.choose_destination(campus::Workshop); break;
        case Shorter: session.change_deadline(-1); break;
        case Longer: session.change_deadline(1); break;
        case Scan: session.choose_method(DijkstraMethod::Scan); break;
        case Heap: session.choose_method(DijkstraMethod::Heap); break;
        case Reset: session.reset_passages(); break;
        default:
            if (action >= passage_action)
                session.toggle_passage(action - passage_action);
            break;
    }
}

void paint(Graphics& graphics, const campus::DeliverySession& session, Viewport view,
           int hovered, int focused)
{
    graphics.Clear(background);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    const auto state = graphics.Save();
    graphics.TranslateTransform(view.left, view.top);
    graphics.ScaleTransform(view.scale, view.scale);
    paint_header(graphics);
    paint_map(graphics, session, hovered, focused);
    paint_settings(graphics, session, hovered, focused);
    paint_result(graphics, session);
    graphics.Restore(state);
}

} // Пространство имён campus_gui
