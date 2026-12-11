#include "campus_view.hpp"

#include <algorithm>
#include <exception>
#include <windowsx.h>

namespace {

using namespace campus_gui;

constexpr UINT_PTR animation_timer = 1;

struct WindowState {
    campus::DeliverySession session;
    Animation animation;
    int hovered = no_action;
    int focused = no_action;
};

Viewport window_viewport(HWND window)
{
    RECT rect{};
    GetClientRect(window, &rect);
    return viewport(rect.right, rect.bottom);
}

int action_at(HWND window, const WindowState& state, LPARAM coordinates)
{
    const auto view = window_viewport(window);
    if (view.scale <= 0)
        return no_action;
    const Gdiplus::PointF point((GET_X_LPARAM(coordinates) - view.left) / view.scale,
                                (GET_Y_LPARAM(coordinates) - view.top) / view.scale);
    return hit_test(state.session, point);
}

void redraw(HWND window)
{
    InvalidateRect(window, nullptr, FALSE);
}

// Таймер шагов работает, только пока идёт проигрывание
void update_timer(HWND window, const WindowState& state)
{
    if (state.animation.playing)
        SetTimer(window, animation_timer, animation_interval_ms, nullptr);
    else
        KillTimer(window, animation_timer);
}

void run_action(HWND window, WindowState& state, int action)
{
    try {
        activate(state.session, state.animation, action);
    } catch (const std::exception&) {
        MessageBoxW(window, L"Не удалось пересчитать маршрут. Попробуйте ещё раз.",
                    L"Доставка по кампусу", MB_OK | MB_ICONERROR);
    }
    sync(state.animation, state.session); // новый план -> показываем поиск с начала
    update_timer(window, state);
    redraw(window);
}

void cycle_focus(WindowState& state, bool backward)
{
    const int count = action_count(state.session);
    int position = position_of_action(state.session, state.focused);
    if (position == no_action)
        position = backward ? count - 1 : 0;
    else
        position = (position + (backward ? count - 1 : 1)) % count;
    state.focused = action_at_position(state.session, position);
}

void render(HWND window, HDC target, const WindowState& state)
{
    RECT rect{};
    GetClientRect(window, &rect);
    if (rect.right <= 0 || rect.bottom <= 0)
        return;

    Gdiplus::Graphics surface(target);
    Gdiplus::Bitmap buffer(rect.right, rect.bottom, PixelFormat32bppPARGB);
    const int focused = GetFocus() == window ? state.focused : no_action;
    const auto view = viewport(rect.right, rect.bottom);
    if (buffer.GetLastStatus() != Gdiplus::Ok)
    {
        paint(surface, state.session, state.animation, view, state.hovered, focused);
        return;
    }
    {
        Gdiplus::Graphics frame(&buffer);
        paint(frame, state.session, state.animation, view, state.hovered, focused);
    }
    surface.DrawImage(&buffer, 0, 0);
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCCREATE)
    {
        const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
    }

    auto* state = reinterpret_cast<WindowState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!state)
        return DefWindowProcW(window, message, wparam, lparam);

    switch (message)
    {
        case WM_GETMINMAXINFO:
        {
            auto* limits = reinterpret_cast<MINMAXINFO*>(lparam);
            limits->ptMinTrackSize = {900, 560};
            return 0;
        }
        case WM_PAINT:
        {
            PAINTSTRUCT context{};
            const HDC dc = BeginPaint(window, &context);
            render(window, dc, *state);
            EndPaint(window, &context);
            return 0;
        }
        case WM_PRINTCLIENT:
            render(window, reinterpret_cast<HDC>(wparam), *state);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            redraw(window);
            return 0;
        case WM_MOUSEMOVE:
        {
            TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT), TME_LEAVE, window, 0};
            TrackMouseEvent(&tracking);
            const int action = action_at(window, *state, lparam);
            SetCursor(LoadCursorW(nullptr, action == no_action ? IDC_ARROW : IDC_HAND));
            if (action != state->hovered)
            {
                state->hovered = action;
                redraw(window);
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            state->hovered = no_action;
            redraw(window);
            return 0;
        case WM_LBUTTONUP:
        {
            const int action = action_at(window, *state, lparam);
            if (action != no_action)
            {
                SetFocus(window);
                state->focused = action;
                run_action(window, *state, action);
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (wparam == VK_TAB)
            {
                cycle_focus(*state, GetKeyState(VK_SHIFT) < 0);
                redraw(window);
                return 0;
            }
            if (wparam == VK_RETURN || wparam == VK_SPACE)
            {
                if (state->focused != no_action)
                    run_action(window, *state, state->focused);
                return 0;
            }
            break;
        case WM_TIMER:
            if (wparam == animation_timer)
            {
                advance(state->animation, state->session);
                update_timer(window, *state);
                redraw(window);
                return 0;
            }
            break;
        case WM_DESTROY:
            KillTimer(window, animation_timer);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

int run_window(HINSTANCE instance, int show)
{
    WindowState state;
    constexpr wchar_t class_name[] = L"Laba3CampusDelivery";
    WNDCLASSEXW description{};
    description.cbSize = sizeof(WNDCLASSEXW);
    description.hInstance = instance;
    description.lpfnWndProc = WindowProc;
    description.lpszClassName = class_name;
    description.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    description.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    if (!RegisterClassExW(&description))
        return 1;

    RECT work_area{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work_area, 0);
    const int width = std::min<LONG>(canvas_width + 30, work_area.right - work_area.left);
    const int height = std::min<LONG>(canvas_height + 50, work_area.bottom - work_area.top);
    const int x = work_area.left + (work_area.right - work_area.left - width) / 2;
    const int y = work_area.top + (work_area.bottom - work_area.top - height) / 2;
    const HWND window = CreateWindowExW(0, class_name, L"Доставка по кампусу", WS_OVERLAPPEDWINDOW,
                                       x, y, width, height, nullptr, nullptr, instance, &state);
    if (!window)
        return 1;

    state.session.clear_selection(); // при запуске места не выбраны: поиск начнётся после выбора
    sync(state.animation, state.session);
    update_timer(window, state);
    ShowWindow(window, show);
    UpdateWindow(window);
    MSG message{};
    BOOL result;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return result < 0 ? 1 : static_cast<int>(message.wParam);
}

} // Безымянное пространство имён

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show)
{
    SetProcessDPIAware();
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok)
    {
        MessageBoxW(nullptr, L"Не удалось запустить графический интерфейс.", L"Доставка по кампусу",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    int result = 1;
    try {
        result = run_window(instance, show);
    } catch (const std::exception&) {
        MessageBoxW(nullptr, L"Не удалось загрузить учебную карту.", L"Доставка по кампусу",
                    MB_OK | MB_ICONERROR);
    }
    Gdiplus::GdiplusShutdown(token);
    return result;
}
