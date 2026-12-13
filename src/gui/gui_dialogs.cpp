#include "gui/gui_dialogs.h"
#ifdef _WIN32
#include "gui/gui_internal.h"
#include "transfers/transfer_market.h"
#include "utils/utils.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace gui_win32::dialogs {
namespace {

constexpr COLORREF edge = RGB(39, 69, 82);
constexpr COLORREF mint = RGB(84, 221, 161);
constexpr COLORREF blue = RGB(108, 175, 250);
constexpr COLORREF red = RGB(255, 132, 127);
constexpr int headerHeight = 62;
constexpr int saleList = 8811;
constexpr int messageBody = 8812;
constexpr UINT_PTR frameId = 0xF100;

RECT workArea(HWND owner) {
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor)) return monitor.rcWork;
    RECT area{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    return area;
}

std::wstring caption(HWND window) {
    std::wstring value(GetWindowTextLengthW(window) + 1, L'\0');
    value.resize(GetWindowTextW(window, value.data(), static_cast<int>(value.size())));
    return value;
}

HFONT font(int pixels, int weight) {
    return CreateFontW(-pixels, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH, L"Segoe UI");
}

void fill(HDC dc, RECT r, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void text(HDC dc, RECT r, const std::wstring& value, HFONT face, COLORREF color, UINT align = DT_LEFT) {
    auto old = SelectObject(dc, face);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, value.c_str(), -1, &r, align | DT_NOPREFIX | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(dc, old);
}

struct Frame {
    Panel panel;
    double scale;
    int px(int n) const { return static_cast<int>(std::lround(n * scale)); }
    int top() const { return panel == Panel::Edit ? 1 : panel == Panel::Main ? px(31) : px(headerHeight); }
    HFONT regular = font(px(15), FW_NORMAL);
    HFONT bold = font(px(15), FW_SEMIBOLD);
    HFONT small = font(px(12), FW_BOLD);
    HFONT heading = font(px(21), FW_SEMIBOLD);
    HBRUSH surface = CreateSolidBrush(kThemePanel);
    HBRUSH input = CreateSolidBrush(kThemeInput);
    HWND primary = nullptr;
    int hover = 0;
    Frame(Panel p, double s) : panel(p), scale(s) {}
    ~Frame() {
        for (HFONT face : {regular, bold, small, heading}) DeleteObject(face);
        DeleteObject(surface);
        DeleteObject(input);
    }
    bool resizable() const {
        return panel == Panel::Main || panel == Panel::Summary || panel == Panel::Archive || panel == Panel::Report;
    }
    COLORREF accent() const {
        switch (panel) {
            case Panel::Error: return red;
            case Panel::Warning: case Panel::Question: return kThemeAccent;
            case Panel::Notice: case Panel::Archive: case Panel::World: case Panel::Report: return blue;
            default: return mint;
        }
    }
    const wchar_t* section() const {
        switch (panel) {
            case Panel::Notice: return L"INFORMACI\u00d3N";
            case Panel::Warning: return L"AVISO";
            case Panel::Question: return L"CONFIRMACI\u00d3N";
            case Panel::Error: return L"ERROR";
            case Panel::Job: return L"CARRERA";
            case Panel::Archive: case Panel::World: return L"HISTORIAL";
            case Panel::Summary: case Panel::Report: return L"PARTIDO";
            case Panel::Renewal: return L"PLANTILLA";
            default: return L"FICHAJES";
        }
    }
};

int windowHit(HWND window, const Frame& frame, LPARAM lp) {
    RECT r{};
    GetWindowRect(window, &r);
    const int x = static_cast<short>(LOWORD(lp)) - r.left;
    const int y = static_cast<short>(HIWORD(lp)) - r.top;
    const int w = r.right - r.left;
    const int h = r.bottom - r.top;
    if (frame.resizable() && !IsZoomed(window)) {
        const int grip = frame.px(5);
        if (y < grip) return x < grip ? HTTOPLEFT : x >= w - grip ? HTTOPRIGHT : HTTOP;
        if (y >= h - grip) return x < grip ? HTBOTTOMLEFT : x >= w - grip ? HTBOTTOMRIGHT : HTBOTTOM;
        if (x < grip) return HTLEFT;
        if (x >= w - grip) return HTRIGHT;
    }
    if (y >= frame.top()) return HTNOWHERE;
    if (frame.panel == Panel::Main) {
        if (x >= w-frame.px(44)) return HTCLOSE;
        if (x >= w-frame.px(88)) return HTMAXBUTTON;
        if (x >= w-frame.px(132)) return HTMINBUTTON;
        return HTCAPTION;
    }
    if (y >= frame.px(13) && y < frame.px(49)) {
        if (x >= w - frame.px(52) && x < w - frame.px(16)) return HTCLOSE;
        if (frame.resizable() && x >= w - frame.px(94) && x < w - frame.px(58)) return HTMAXBUTTON;
    }
    return HTCAPTION;
}

void paintHeader(HWND window, const Frame& frame, HDC supplied = nullptr) {
    RECT bounds{};
    GetWindowRect(window, &bounds);
    const int w = bounds.right - bounds.left, h = bounds.bottom - bounds.top;
    if (w <= 2 || h <= 2 || IsIconic(window)) return;
    HDC dc = supplied ? supplied : GetWindowDC(window);
    if (!dc) return;
    const int saved = SaveDC(dc);
    auto s = [&](int n){ return frame.px(n); };
    auto title = caption(window);
    const std::wstring prefix = L"Footballito - ";
    if (title.find(prefix) == 0) title.erase(0, prefix.size());
    if (title.empty() || title == L"Footballito") title = L"Footballito";
    const int top = frame.top();
    fill(dc, {0, 0, w, top}, kThemeHeader);
    fill(dc, {0, 0, w, 1}, edge);
    fill(dc, {0, 0, 1, h}, edge);
    fill(dc, {w-1, 0, w, h}, edge);
    fill(dc, {0, h-1, w, h}, edge);
    fill(dc, {0, top-1, w, top}, edge);
    if (frame.panel == Panel::Edit) {
        RestoreDC(dc, saved);
        if (!supplied) ReleaseDC(window,dc);
        return;
    }
    const bool main = frame.panel == Panel::Main;
    if (main) {
        const auto icon = reinterpret_cast<HICON>(GetClassLongPtrW(window,GCLP_HICONSM));
        if (icon) DrawIconEx(dc,s(11),s(6),icon,s(19),s(19),0,nullptr,DI_NORMAL);
        text(dc, {s(39), 0, w-s(136), top}, L"FOOTBALLITO", frame.small, mint);
    } else {
        fill(dc, {s(17), s(13), s(20), s(49)}, frame.accent());
        const int right = w - s(frame.resizable() ? 104 : 62);
        const std::wstring eyebrow = std::wstring(L"FOOTBALLITO   /   ") + frame.section();
        text(dc, {s(31), s(7), right, s(26)}, eyebrow, frame.small, frame.accent());
        text(dc, {s(30), s(24), right, s(54)}, title, frame.heading, kThemeText);
    }
    for (int hit : {HTCLOSE, HTMAXBUTTON, HTMINBUTTON}) {
        if (hit == HTMINBUTTON && !main) continue;
        if (hit == HTMAXBUTTON && !frame.resizable()) continue;
        const int x = w - s(main ? (hit == HTCLOSE ? 44 : hit == HTMAXBUTTON ? 88 : 132)
                                 : (hit == HTCLOSE ? 52 : 94));
        RECT button = main ? RECT{x,1,x+s(44),top-1} : RECT{x, s(13), x + s(36), s(49)};
        const bool hovered = frame.hover == hit;
        if (main) fill(dc,button,hovered ? (hit==HTCLOSE ? RGB(143,45,54) : edge) : kThemeHeader);
        else drawRoundedPanel(dc, button, hovered ? (hit == HTCLOSE ? RGB(95,38,49) : kThemeSelection)
                                              : kThemePanelAlt, hovered ? frame.accent() : edge, s(10));
        HPEN pen = CreatePen(PS_SOLID, std::max(1,s(2)), hovered ? kThemeText : RGB(177,202,216));
        auto old = SelectObject(dc, pen);
        const int cx = x+s(main ? 22 : 18), cy = top/2, d = s(main ? 5 : 6);
        if (hit == HTCLOSE) {
            MoveToEx(dc, cx-d, cy-d, nullptr); LineTo(dc, cx+d, cy+d);
            MoveToEx(dc, cx-d, cy+d, nullptr); LineTo(dc, cx+d, cy-d);
        } else if (hit == HTMINBUTTON) {
            MoveToEx(dc,cx-d,cy,nullptr); LineTo(dc,cx+d,cy);
        } else {
            auto brush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
            Rectangle(dc, cx-d, cy-d, cx+d+1, cy+d+1);
            if (IsZoomed(window)) {
                MoveToEx(dc, cx-d, cy-d+3, nullptr); LineTo(dc, cx+d, cy-d+3);
            }
            SelectObject(dc, brush);
        }
        SelectObject(dc, old);
        DeleteObject(pen);
    }
    RestoreDC(dc, saved);
    if (!supplied) ReleaseDC(window, dc);
}

void drawButton(const DRAWITEMSTRUCT& item, const Frame& frame) {
    const bool primary = item.hwndItem == frame.primary;
    const bool enabled = !(item.itemState & ODS_DISABLED);
    const bool pressed = item.itemState & ODS_SELECTED;
    const bool focus = item.itemState & ODS_FOCUS;
    POINT pointer{};
    GetCursorPos(&pointer);
    ScreenToClient(item.hwndItem, &pointer);
    const bool hot = enabled && (pressed || PtInRect(&item.rcItem, pointer));
    const COLORREF accent = primary ? mint : blue;
    const COLORREF bg = !enabled ? RGB(24,34,42) :
        primary ? (pressed ? RGB(14,61,48) : hot ? RGB(19,108,76) : RGB(14,76,58)) :
                  (pressed ? kThemeInput : hot ? RGB(32,57,77) : kThemePanelAlt);
    fill(item.hDC, item.rcItem, kThemePanel);
    drawRoundedPanel(item.hDC, item.rcItem, bg, enabled && (hot || focus) ? accent :
                     primary && enabled ? kThemeAccentGreen : edge, frame.px(11));
    RECT label = item.rcItem;
    if (pressed) OffsetRect(&label, 0, 1);
    text(item.hDC, label, caption(item.hwndItem), frame.bold, enabled ? kThemeText : kThemeMuted, DT_CENTER);
    if (enabled && focus) fill(item.hDC, {frame.px(10),label.bottom-3,label.right-frame.px(10),label.bottom-1},accent);
}

LRESULT CALLBACK buttonProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR) {
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(hwnd, buttonProc, id);
    if (msg == WM_MOUSEMOVE) {
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
        TrackMouseEvent(&track);
        InvalidateRect(hwnd, nullptr, FALSE);
    }
    if (msg == WM_MOUSELEAVE) InvalidateRect(hwnd, nullptr, FALSE);
    if (msg == WM_GETDLGCODE) return DLGC_BUTTON | DLGC_DEFPUSHBUTTON;
    if (msg == BM_SETSTYLE) return 0;
    return DefSubclassProc(hwnd, msg, wp, lp);
}

void drawRow(const DRAWITEMSTRUCT& item, const Frame& frame) {
    RECT r = item.rcItem;
    const bool selected = item.itemState & ODS_SELECTED;
    fill(item.hDC, r, selected ? RGB(14,69,57) : (item.itemID % 2 ? kThemePanelAlt : kThemeInput));
    if (item.itemID == static_cast<UINT>(-1)) return;
    if (selected) fill(item.hDC, {r.left, r.top, r.left+frame.px(3), r.bottom}, mint);
    const LRESULT len = SendMessageW(item.hwndItem, LB_GETTEXTLEN, item.itemID, 0);
    if (len < 0) return;
    std::wstring line(static_cast<size_t>(len)+1, L'\0');
    SendMessageW(item.hwndItem, LB_GETTEXT, item.itemID, reinterpret_cast<LPARAM>(line.data()));
    line.resize(static_cast<size_t>(len));
    r.left += frame.px(12);
    r.right -= frame.px(12);
    if (item.CtlID == saleList) {
        const auto a = line.find(L'\t'), b = line.rfind(L'\t');
        const bool unavailable = !SendMessageW(item.hwndItem, LB_GETITEMDATA, item.itemID, 0);
        const auto color = unavailable ? kThemeMuted : selected ? mint : kThemeText;
        text(item.hDC, {r.left, r.top, r.left+frame.px(66), r.bottom}, line.substr(0,a),frame.small,unavailable?kThemeMuted:blue);
        text(item.hDC, {r.left+frame.px(70), r.top, r.right-frame.px(146), r.bottom},
             line.substr(a+1,b-a-1),frame.bold,color);
        text(item.hDC, r,line.substr(b+1),frame.bold,unavailable?kThemeMuted:kThemeAccent,DT_RIGHT);
    } else {
        text(item.hDC,r,line,frame.regular,selected ? mint : kThemeText);
    }
}

bool isType(HWND hwnd, const wchar_t* type) {
    wchar_t name[32]{};
    GetClassNameW(hwnd, name, 32);
    return lstrcmpiW(name, type) == 0;
}

LRESULT CALLBACK frameProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
    auto& frame = *reinterpret_cast<Frame*>(ref);
    const bool main = frame.panel == Panel::Main;
    if (main && msg != WM_NCDESTROY) {
        // F11 removes WS_SYSMENU. Leave the entire monitor to the game in that mode.
        if (!(GetWindowLongPtrW(hwnd,GWL_STYLE) & WS_SYSMENU) ||
            (msg != WM_GETMINMAXINFO && msg != WM_PRINT && msg != WM_NCMOUSELEAVE &&
             (msg < WM_NCCALCSIZE || msg > WM_NCMBUTTONDBLCLK))) {
            return DefSubclassProc(hwnd,msg,wp,lp);
        }
    }
    switch (msg) {
        case WM_NCDESTROY: {
            RemoveWindowSubclass(hwnd, frameProc, id);
            const auto result = DefSubclassProc(hwnd, msg, wp, lp);
            delete &frame;
            return result;
        }
        case WM_NCCALCSIZE: {
            auto& rect = *reinterpret_cast<RECT*>(lp);
            rect.top += frame.top();
            ++rect.left;
            --rect.right;
            --rect.bottom;
            if (main || frame.panel == Panel::Summary) return DefSubclassProc(hwnd, msg, wp, lp);
            return 0;
        }
        case WM_NCHITTEST: {
            const int hit = windowHit(hwnd, frame, lp);
            if (hit != HTNOWHERE) return hit;
            break;
        }
        case WM_NCLBUTTONDOWN:
            if (wp == HTMINBUTTON) { ShowWindow(hwnd,SW_MINIMIZE); return 0; }
            if (wp == HTCLOSE) { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
            if (wp >= HTLEFT && wp <= HTBOTTOMRIGHT) {
                SendMessageW(hwnd, WM_SYSCOMMAND, SC_SIZE | (wp-HTLEFT+WMSZ_LEFT), lp);
                return 0;
            }
            if (wp == HTMAXBUTTON) {
                ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
                return 0;
            }
            break;
        case WM_NCLBUTTONDBLCLK:
            if (wp == HTCAPTION && frame.resizable()) {
                ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
            }
            return 0;
        case WM_NCRBUTTONUP:
            if (wp == HTCAPTION) return 0;
            break;
        case WM_NCMOUSEMOVE:
        case WM_NCMOUSELEAVE: {
            const int hover = msg == WM_NCMOUSEMOVE && (wp == HTCLOSE || wp == HTMAXBUTTON || wp == HTMINBUTTON)
                                ? static_cast<int>(wp) : 0;
            if (frame.hover != hover) {
                frame.hover = hover;
                if (hover) {
                    TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE | TME_NONCLIENT, hwnd, 0};
                    TrackMouseEvent(&track);
                }
                paintHeader(hwnd, frame);
            }
            if (hover) return 0;
            break;
        }
        case WM_GETMINMAXINFO:
            if (frame.resizable()) {
                auto& info = *reinterpret_cast<MINMAXINFO*>(lp);
                const RECT area = workArea(hwnd);
                info.ptMinTrackSize = {std::min<LONG>(area.right-area.left,frame.panel == Panel::Archive ? 838 : 580),
                                       std::min<LONG>(area.bottom-area.top, 340)};
                info.ptMaxSize = {area.right-area.left, area.bottom-area.top};
                MONITORINFO monitor{};
                monitor.cbSize = sizeof(monitor);
                GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST), &monitor);
                info.ptMaxPosition = {area.left-monitor.rcMonitor.left, area.top-monitor.rcMonitor.top};
                return 0;
            }
            break;
        case WM_NCACTIVATE:
        case WM_NCPAINT:
            if ((main || frame.panel == Panel::Summary) && msg == WM_NCPAINT) DefSubclassProc(hwnd,msg,wp,lp);
            paintHeader(hwnd, frame);
            return TRUE;
        case WM_PRINT: {
            const auto result = DefSubclassProc(hwnd, msg, wp, lp);
            if (lp & PRF_NONCLIENT) paintHeader(hwnd,frame,reinterpret_cast<HDC>(wp));
            return result;
        }
        case WM_ERASEBKGND:
        case WM_PRINTCLIENT:
            if (frame.panel != Panel::Summary) {
                RECT client{};
                GetClientRect(hwnd, &client);
                FillRect(reinterpret_cast<HDC>(wp), &client, frame.surface);
                return TRUE;
            }
            break;
        case WM_CTLCOLORDLG:
            return reinterpret_cast<LRESULT>(frame.surface);
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC dc = reinterpret_cast<HDC>(wp);
            HWND child = reinterpret_cast<HWND>(lp);
            const bool input = msg != WM_CTLCOLORSTATIC || isType(child,L"Edit");
            SetTextColor(dc, IsWindowEnabled(child) ? kThemeText : kThemeMuted);
            SetBkColor(dc, input ? kThemeInput : kThemePanel);
            return reinterpret_cast<LRESULT>(input ? frame.input : frame.surface);
        }
        case WM_DRAWITEM: {
            const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (!item) break;
            if (item->CtlType == ODT_BUTTON) { drawButton(*item, frame); return TRUE; }
            if (item->CtlType == ODT_LISTBOX) { drawRow(*item, frame); return TRUE; }
            break;
        }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

// Forms use a logical pixel grid. Scale their children once, before showing the dialog.
double scaleFor(HWND owner, int width, int height) {
    const RECT work = workArea(owner);
    HDC dc = GetDC(owner);
    const double dpi = dc ? GetDeviceCaps(dc, LOGPIXELSY) / 96.0 : 1.0;
    if (dc) ReleaseDC(owner,dc);
    return std::min({dpi, (work.right-work.left-18.0)/width,
                          (work.bottom-work.top-18.0)/(height+headerHeight)});
}

void attach(HWND window, Panel panel, int width, int height, double scale) {
    auto style = std::make_unique<Frame>(panel,scale);
    Frame& frame = *style;
    if (!SetWindowSubclass(window,frameProc,frameId,reinterpret_cast<DWORD_PTR>(style.get()))) return;
    style.release(); // frameProc owns the fonts and brushes until WM_NCDESTROY.
    const bool dynamic = frame.resizable();
    for (HWND child=GetWindow(window,GW_CHILD); child; child=GetWindow(child,GW_HWNDNEXT)) {
        RECT r{};
        GetWindowRect(child,&r);
        MapWindowPoints(HWND_DESKTOP,window,reinterpret_cast<POINT*>(&r),2);
        const bool button = isType(child,L"Button");
        const bool edit = isType(child,L"Edit");
        const bool list = isType(child,L"ListBox");
        const bool combo = isType(child,L"ComboBox");
        auto bits = GetWindowLongPtrW(child,GWL_STYLE);
        if (button || list || combo || edit) bits |= WS_TABSTOP;
        if (button) {
            if (!frame.primary && panel!=Panel::Edit && GetDlgCtrlID(child)!=IDNO) frame.primary=child;
            bits = (bits & ~BS_TYPEMASK) | BS_OWNERDRAW;
        }
        if (edit || list) {
            bits &= ~WS_BORDER;
            SetWindowLongPtrW(child,GWL_EXSTYLE,GetWindowLongPtrW(child,GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);
        }
        if (isType(child,L"Static")) bits |= SS_NOPREFIX;
        SetWindowLongPtrW(child,GWL_STYLE,bits);
        if (button) SetWindowSubclass(child,buttonProc,frameId,0);
        const bool lead = isType(child,L"Static") && r.top < 25;
        HFONT face = button || lead ? frame.bold : frame.regular;
        SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(face),FALSE);
        const auto fit = [&](int value){return dynamic ? value : frame.px(value);};
        const int inset = edit && !(bits & ES_MULTILINE) ? frame.px(3) : 0;
        SetWindowPos(child,nullptr,fit(r.left),fit(r.top)+inset,fit(r.right-r.left),
                     combo ? frame.px(248) : fit(r.bottom-r.top)-inset,
                     SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
        if (list) SendMessageW(child, LB_SETITEMHEIGHT,0,frame.px(panel==Panel::Sale ? 34 : 28));
        if (edit) {
            SendMessageW(child,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(frame.px(9),frame.px(9)));
            if (GetDlgCtrlID(child)==messageBody) {
                RECT inside{};
                GetClientRect(child,&inside);
                InflateRect(&inside,-frame.px(13),-frame.px(10));
                SendMessageW(child,EM_SETRECTNP,0,reinterpret_cast<LPARAM>(&inside));
            }
        }
        if (edit || list) styleScrollbar(child);
        if (edit || combo) styleInput(child);
    }
    const RECT area = workArea(window);
    const int w=std::min<int>(area.right-area.left,(dynamic ? width : frame.px(width))+2);
    const int h=std::min<int>(area.bottom-area.top,(dynamic ? height : frame.px(height))+frame.top()+1);
    RECT owner = area;
    if (HWND parent = GetWindow(window, GW_OWNER)) GetWindowRect(parent,&owner);
    const int x=std::clamp<LONG>((owner.left+owner.right-w)/2,area.left,area.right-w);
    const int y=std::clamp<LONG>((owner.top+owner.bottom-h)/2,area.top,area.bottom-h);
    SetWindowPos(window,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    if (panel==Panel::Summary) styleScrollbar(window);
}

struct EditMenu {
    HWND edit;
    POINT point;
    bool readOnly;
};

struct Form {
    Panel panel;
    int width;
    int height;
    DLGPROC proc;
    LPARAM data;
};

INT_PTR CALLBACK dispatch(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* f = reinterpret_cast<Form*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if (msg == WM_INITDIALOG) {
        f = reinterpret_cast<Form*>(lp);
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,lp);
        SetWindowPos(hwnd,nullptr,0,0,f->width,f->height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        const auto result = f->proc(hwnd,msg,wp,f->data);
        if (IsWindow(hwnd)) {
            attach(hwnd,f->panel,f->width,f->height,scaleFor(GetWindow(hwnd,GW_OWNER),f->width,f->height));
            if (f->panel==Panel::Edit) {
                const auto& menu=*reinterpret_cast<EditMenu*>(f->data);
                RECT rect{};
                GetWindowRect(hwnd,&rect);
                const auto area=workArea(menu.edit);
                const auto x=std::clamp<LONG>(menu.point.x,area.left,area.right-(rect.right-rect.left));
                const auto y=std::clamp<LONG>(menu.point.y,area.top,area.bottom-(rect.bottom-rect.top));
                SetWindowPos(hwnd,nullptr,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
            }
        }
        return result;
    }
    return f ? f->proc(hwnd,msg,wp,lp) : FALSE;
}

INT_PTR run(HWND owner, Form f) {
    struct alignas(DWORD) Template {
        DLGTEMPLATE dialog{};
        WORD menu=0, windowClass=0, title=0;
    } layout;
    layout.dialog.style=WS_POPUP|WS_CLIPCHILDREN|DS_CENTER;
    layout.dialog.cx=210;
    layout.dialog.cy=140;
    return DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&layout.dialog,owner,
                                   dispatch,reinterpret_cast<LPARAM>(&f));
}

HWND control(HWND parent, const wchar_t* type, const wchar_t* label, int id,
             DWORD style, int x, int y, int w, int h) {
    return CreateWindowExW(0,type,label,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
}

struct Notice {
    std::wstring body;
    std::wstring title;
    bool question;
    bool scroll;
    int preferred;
};

INT_PTR CALLBACK noticeProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        const auto& notice=*reinterpret_cast<Notice*>(lp);
        SetWindowTextW(hwnd,notice.title.c_str());
        RECT r{};
        GetClientRect(hwnd,&r);
        const int right=r.right-18, y=r.bottom-53;
        auto body=control(hwnd,L"EDIT",L"",messageBody,ES_READONLY|ES_MULTILINE|ES_AUTOVSCROLL|
            (notice.scroll ? WS_VSCROLL : 0),18,16,right-18,y-32);
        SendMessageW(body,EM_LIMITTEXT,notice.body.size()+1,0);
        SetWindowTextW(body,notice.body.c_str());
        SendMessageW(body,EM_SETSEL,0,0);
        if (notice.question) {
            control(hwnd,L"BUTTON",L"No",IDNO,WS_TABSTOP,right-274,y,130,36);
            control(hwnd,L"BUTTON",L"S\u00ed",IDYES,WS_TABSTOP,right-134,y,134,36);
        } else {
            control(hwnd,L"BUTTON",L"Aceptar",IDOK,WS_TABSTOP,right-134,y,134,36);
        }
        SendMessageW(hwnd,DM_SETDEFID,notice.preferred,0);
        SetFocus(GetDlgItem(hwnd,notice.preferred));
        return FALSE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(hwnd,GetDlgItem(hwnd,IDNO)?IDNO:IDOK);
        return TRUE;
    }
    if (msg==WM_COMMAND && HIWORD(wp)==BN_CLICKED) {
        int result=LOWORD(wp);
        if (result==IDYES || result==IDNO || result==IDOK) {
            EndDialog(hwnd,result);
            return TRUE;
        }
    }
    return FALSE;
}

INT_PTR CALLBACK saleProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        const auto& career=*reinterpret_cast<const Career*>(lp);
        const auto& team=*career.myTeam;
        SetWindowTextW(hwnd,L"Vender jugador");
        control(hwnd,L"STATIC",L"Elige un jugador de tu plantilla para revisar la venta.",0,SS_LEFT,18,14,580,26);
        auto list=control(hwnd,L"LISTBOX",L"",saleList,WS_VSCROLL|LBS_HASSTRINGS|LBS_OWNERDRAWFIXED|
            LBS_NOINTEGRALHEIGHT|LBS_NOTIFY|WS_TABSTOP,18,48,584,306);
        auto button=control(hwnd,L"BUTTON",L"Revisar venta",IDOK,WS_TABSTOP,432,369,170,35);
        control(hwnd,L"BUTTON",L"Cancelar",IDCANCEL,WS_TABSTOP,288,369,134,35);
        bool found=false;
        for (const auto& player: team.players) {
            const bool available=!player.onLoan &&
                !transfer_market::hasPendingPreContract(career,team.name,player.name);
            const auto line=utf8ToWide(player.position+"\t"+player.name+"\t"+
                (available ? formatMoneyValue(transfer_market::directSaleFee(player)) : "No disponible"));
            const auto index=SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(line.c_str()));
            if (index<0) { EndDialog(hwnd,0); return TRUE; }
            SendMessageW(list,LB_SETITEMDATA,index,available);
            if (!found && available) {
                SendMessageW(list,LB_SETCURSEL,index,0);
                found=true;
            }
        }
        EnableWindow(button,found);
        SendMessageW(hwnd,DM_SETDEFID,IDOK,0);
        return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(hwnd,0);
        return TRUE;
    }
    if (msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==saleList)) {
        HWND list=GetDlgItem(hwnd,saleList);
        const auto row=SendMessageW(list,LB_GETCURSEL,0,0);
        const bool valid=row>=0 && SendMessageW(list,LB_GETITEMDATA,row,0)==TRUE;
        EnableWindow(GetDlgItem(hwnd,IDOK),valid);
        if (valid && (LOWORD(wp)==IDOK || HIWORD(wp)==LBN_DBLCLK)) EndDialog(hwnd,row+1);
        return TRUE;
    }
    return FALSE;
}

} // namespace

int message(HWND owner,const wchar_t* body,const wchar_t* title,UINT flags) {
    const bool question=(flags&MB_TYPEMASK)==MB_YESNO;
    Panel panel=question ? Panel::Question : Panel::Notice;
    if ((flags&MB_ICONMASK)==MB_ICONWARNING) panel=Panel::Warning;
    if ((flags&MB_ICONMASK)==MB_ICONERROR) panel=Panel::Error;
    Notice notice{{},title ? title : L"Footballito",question,false,
                  question ? ((flags&MB_DEFMASK)==MB_DEFBUTTON2 ? IDNO : IDYES) : IDOK};
    for (auto p=body; p && *p; ++p) {
        if (*p==L'\n' && (p==body || p[-1]!=L'\r')) notice.body+=L'\r';
        notice.body+=*p;
    }
    const int width=notice.body.size()>310 ? 662 : 528;
    HDC dc=GetDC(owner);
    HFONT face=font(15,FW_NORMAL);
    auto old=SelectObject(dc,face);
    RECT size{0,0,width-85,0};
    DrawTextW(dc,notice.body.c_str(),-1,&size,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX|DT_EDITCONTROL);
    SelectObject(dc,old);
    DeleteObject(face);
    ReleaseDC(owner,dc);
    const RECT area=workArea(owner);
    const int limit=std::clamp<int>((area.bottom-area.top)*2/3-120,165,470);
    const int needed=std::max<int>(62,size.bottom+34);
    notice.scroll=needed>limit || size.right>width-85;
    const auto result=run(owner,{panel,width,std::min(needed,limit)+85,noticeProc,reinterpret_cast<LPARAM>(&notice)});
    return result==-1 ? (question?IDNO:IDCANCEL) : static_cast<int>(result);
}

INT_PTR form(HWND owner, Panel panel, DLGPROC proc, LPARAM data) {
    int w=640,h=508;
    switch(panel) {
        case Panel::Incoming: w=572; h=309; break;
        case Panel::Job: w=610; h=425; break;
        case Panel::Club: h=315; break;
        default: break;
    }
    return run(owner,{panel,w,h,proc,data});
}

std::string pickSalePlayer(HWND owner, const Career& career) {
    if (!career.myTeam) return {};
    const auto chosen=run(owner,{Panel::Sale,620,420,saleProc,reinterpret_cast<LPARAM>(&career)});
    if (!career.myTeam || chosen<=0 || static_cast<size_t>(chosen)>career.myTeam->players.size()) return {};
    return career.myTeam->players[static_cast<size_t>(chosen-1)].name;
}

namespace {

INT_PTR CALLBACK editProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        const auto& menu = *reinterpret_cast<EditMenu*>(lp);
        const auto selection = SendMessageW(menu.edit, EM_GETSEL, 0, 0);
        const bool selected = LOWORD(selection) != HIWORD(selection);
        int y = 6;
        auto add = [&](int command, const wchar_t* label, bool enabled) {
            auto button = control(hwnd,L"BUTTON",label,command,WS_TABSTOP,6,y,192,29);
            EnableWindow(button,enabled);
            y += 32;
        };
        if (!menu.readOnly) {
            add(WM_UNDO,L"Deshacer",SendMessageW(menu.edit,EM_CANUNDO,0,0));
            add(WM_CUT,L"Cortar",selected);
        }
        add(WM_COPY,L"Copiar",selected);
        if (!menu.readOnly) {
            add(WM_PASTE,L"Pegar",IsClipboardFormatAvailable(CF_UNICODETEXT));
            add(WM_CLEAR,L"Eliminar",selected);
        }
        add(EM_SETSEL,L"Seleccionar todo",GetWindowTextLengthW(menu.edit)>0);
        return TRUE;
    }
    if (GetWindowLongPtrW(hwnd,DWLP_USER)) return FALSE;
    if (msg == WM_COMMAND && HIWORD(wp) == BN_CLICKED) {
        SetWindowLongPtrW(hwnd,DWLP_USER,1);
        EndDialog(hwnd,LOWORD(wp)==IDCANCEL ? 0 : LOWORD(wp));
        return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_ACTIVATE && LOWORD(wp)==WA_INACTIVE)) {
        SetWindowLongPtrW(hwnd,DWLP_USER,1);
        EndDialog(hwnd,0);
        return TRUE;
    }
    return FALSE;
}

LRESULT CALLBACK inputProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR combo) {
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(hwnd,inputProc,id);
    if (!combo && msg == WM_CONTEXTMENU) {
        POINT origin{static_cast<short>(LOWORD(lp)),static_cast<short>(HIWORD(lp))};
        if (lp==-1) {
            GetCaretPos(&origin);
            ClientToScreen(hwnd,&origin);
        }
        EditMenu menu{hwnd,origin,(GetWindowLongPtrW(hwnd,GWL_STYLE)&ES_READONLY)!=0};
        const auto command=run(GetAncestor(hwnd,GA_ROOT),{Panel::Edit,204,menu.readOnly ? 73 : 201,
                                                        editProc,reinterpret_cast<LPARAM>(&menu)});
        if (IsWindow(hwnd)) {
            SetFocus(hwnd);
            if (command==EM_SETSEL) SendMessageW(hwnd,EM_SETSEL,0,-1);
            else if (command==WM_COPY || command==WM_PASTE || command==WM_CUT || command==WM_CLEAR || command==WM_UNDO)
                SendMessageW(hwnd,static_cast<UINT>(command),0,0);
        }
        return 0;
    }
    if (combo && (msg==WM_PAINT || msg==WM_PRINTCLIENT)) {
        PAINTSTRUCT ps{};
        HDC dc = msg==WM_PAINT ? BeginPaint(hwnd,&ps) : reinterpret_cast<HDC>(wp);
        RECT r{};
        GetClientRect(hwnd,&r);
        const bool open = SendMessageW(hwnd,CB_GETDROPPEDSTATE,0,0);
        const bool enabled = IsWindowEnabled(hwnd);
        const bool focused = GetFocus()==hwnd || open;
        const int saved = SaveDC(dc);
        fill(dc,r,kThemePanel);
        drawRoundedPanel(dc,r,kThemeInput,focused ? mint : edge,8);
        const int x=r.right-15, y=r.bottom/2;
        text(dc,{9,1,r.right-29,r.bottom-1},caption(hwnd),
             reinterpret_cast<HFONT>(SendMessageW(hwnd,WM_GETFONT,0,0)),enabled ? kThemeText : kThemeMuted);
        HPEN pen=CreatePen(PS_SOLID,2,focused ? mint : kThemeMuted);
        auto old=SelectObject(dc,pen);
        const int d=open ? -2 : 2;
        MoveToEx(dc,x-5,y-d,nullptr);
        LineTo(dc,x,y+d);
        LineTo(dc,x+5,y-d);
        SelectObject(dc,old);
        DeleteObject(pen);
        RestoreDC(dc,saved);
        if (msg==WM_PAINT) EndPaint(hwnd,&ps);
        return 0;
    }
    if (combo && msg==WM_ERASEBKGND) return 1;
    const auto result = DefSubclassProc(hwnd,msg,wp,lp);
    if (combo && (msg==CB_SETCURSEL || msg==CB_SHOWDROPDOWN || msg==WM_KILLFOCUS ||
                  msg==WM_SETFOCUS || msg==WM_ENABLE || msg==WM_KEYDOWN || msg==WM_LBUTTONUP))
        InvalidateRect(hwnd,nullptr,FALSE);
    return result;
}

} // namespace

void styleInput(HWND control) {
    const bool combo=isType(control,L"ComboBox");
    if (combo && (GetWindowLongPtrW(control,GWL_STYLE)&3)!=CBS_DROPDOWNLIST) return;
    SetWindowSubclass(control,inputProc,frameId,combo);
    if (combo) {
        COMBOBOXINFO info{};
        info.cbSize=sizeof(info);
        if (GetComboBoxInfo(control,&info) && info.hwndList) styleScrollbar(info.hwndList);
    }
}

void styleMain(HWND window) {
    SetWindowTextW(window, L"Footballito");
    auto frame = std::make_unique<Frame>(Panel::Main,scaleFor(window,500,240));
    if (!SetWindowSubclass(window,frameProc,frameId,reinterpret_cast<DWORD_PTR>(frame.get()))) return;
    frame.release();
    SetWindowPos(window,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
}

void styleWindow(HWND window,Panel panel) {
    switch (panel) {
        case Panel::Archive: SetWindowTextW(window,L"Historial de partidos"); break;
        case Panel::World: SetWindowTextW(window,L"Historial global de resultados"); break;
        case Panel::Report: SetWindowTextW(window,L"Informe del partido"); break;
        case Panel::Summary: SetWindowTextW(window,L"Resumen final del partido"); break;
        default: break;
    }
    RECT size{};
    GetWindowRect(window,&size);
    if (panel==Panel::World) attach(window,panel,1072,628,scaleFor(window,1072,628));
    else attach(window,panel,size.right-size.left,size.bottom-size.top-32,1.0);
}

bool routeKey(HWND window,MSG& msg) {
    if (msg.message!=WM_KEYDOWN || (msg.hwnd!=window && !IsChild(window,msg.hwnd))) return false;
    if (isType(msg.hwnd,L"ComboBox") && SendMessageW(msg.hwnd,CB_GETDROPPEDSTATE,0,0)) return false;
    if (msg.wParam==VK_ESCAPE) {
        PostMessageW(window,WM_CLOSE,0,0);
        return true;
    }
    if (msg.wParam==VK_TAB) {
        HWND next=GetNextDlgTabItem(window,GetFocus(),GetKeyState(VK_SHIFT)<0);
        if (next) SetFocus(next);
        return next!=nullptr;
    }
    if (msg.wParam==VK_RETURN && isType(msg.hwnd,L"Button")) {
        SendMessageW(msg.hwnd,BM_CLICK,0,0);
        return true;
    }
    return false;
}

} // namespace gui_win32::dialogs
#endif
