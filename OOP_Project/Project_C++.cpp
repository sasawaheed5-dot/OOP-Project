// Nile Wings Airlines - Win32 GUI version
// Compile:  g++ "Project_C++.cpp" -o Project.exe -lgdi32 -mwindows
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
using namespace std;

// ======================= Globals =======================
HWND mainWindow, outputBox, inputBox, popup;
HWND menuButtons[5];
HWND backButton;
HWND flightButtons[4], flightBack;
bool flightMode = false;
bool bookedOnly = false;   // departures board shows booked flights only
struct BackToMenu {};   // thrown when the user wants to return to the menu
ostringstream screen;
streambuf* oldBuffer = NULL;
bool inputReady = false;
bool menuMode = false;
HBRUSH fieldBrush;

HFONT fTitle, fHead, fSub, fMono, fInput, fBtn, fBtnBig, fLabel, fValue, fValueBig, fBig, fSmall;

const int MAIN_W = 900, MAIN_H = 600, HEADER_H = 96;
const int POPUP_W = 640, POPUP_H = 560;

// ======================= Colors =======================
const COLORREF NAVY     = RGB(16, 46, 100);
const COLORREF NAVY2    = RGB(30, 90, 170);
const COLORREF GOLD     = RGB(245, 176, 40);
const COLORREF WHITE_C  = RGB(255, 255, 255);
const COLORREF INK      = RGB(28, 40, 64);
const COLORREF MUTED    = RGB(118, 132, 156);
const COLORREF LINE_C   = RGB(218, 226, 238);
const COLORREF GREEN_C  = RGB(22, 160, 110);
const COLORREF RED_C    = RGB(222, 76, 68);
const COLORREF PURPLE   = RGB(118, 74, 210);
const COLORREF FIELD_BG = RGB(240, 245, 252);
const COLORREF PAGE_BG  = RGB(234, 241, 250);
const COLORREF SHADOW   = RGB(202, 214, 233);

const UINT CV = DT_CENTER | DT_VCENTER;
const UINT RV = DT_RIGHT | DT_VCENTER;
const UINT LV = DT_LEFT | DT_VCENTER;

// ======================= Small helpers =======================
string upper(string s) {
    for (size_t i = 0; i < s.size(); i++) s[i] = (char)toupper((unsigned char)s[i]);
    return s;
}

string money(double v) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%.2f", v);
    string s = buf;
    size_t dot = s.find('.');
    string ip = s.substr(0, dot), out;
    int cnt = 0;
    for (int i = (int)ip.size() - 1; i >= 0; i--) {
        out.insert(out.begin(), ip[i]);
        if (++cnt % 3 == 0 && i > 0) out.insert(out.begin(), ',');
    }
    return out + s.substr(dot);
}

string cityCode(const string& city) {
    if (city == "Cairo") return "CAI";
    if (city == "Aswan") return "ASW";
    if (city == "Sharm") return "SSH";
    if (city == "Dubai") return "DXB";
    if (city == "London") return "LHR";
    return upper(city.substr(0, 3));
}

string seatCode(int seat) {
    const char* letters = "ABCD";
    return to_string((seat - 1) / 4 + 1) + string(1, letters[(seat - 1) % 4]);
}

string todayStr() {
    const char* months[] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                             "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d %s %d", (int)st.wDay, months[st.wMonth - 1], (int)st.wYear);
    return buf;
}

string boardingTime(int flight) {
    int dep = 6 * 60 + (flight * 97) % (14 * 60);
    dep -= dep % 5;
    int b = dep - 40;
    char buf[16];
    snprintf(buf, sizeof(buf), "%02d:%02d", b / 60, b % 60);
    return buf;
}

string gateOf(int flight, bool intl) {
    return string(1, intl ? 'B' : 'A') + to_string(flight % 100 + (intl ? 10 : 2));
}

string makeRef() {
    const char* chars = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    string r;
    for (int i = 0; i < 6; i++) r += chars[rand() % 32];
    return r;
}

// ======================= Drawing helpers =======================
HFONT makeFont(int size, int weight, const char* face) {
    return CreateFontA(-size, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}

COLORREF mix(COLORREF a, COLORREF b, double t) {
    return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t),
               (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t),
               (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t));
}

void fillRect(HDC dc, int l, int t, int r, int b, COLORREF c) {
    RECT rc = { l, t, r, b };
    HBRUSH br = CreateSolidBrush(c);
    FillRect(dc, &rc, br);
    DeleteObject(br);
}

void gradient(HDC dc, RECT r, COLORREF top, COLORREF bottom) {
    int h = r.bottom - r.top;
    for (int y = 0; y < h; y += 2) {
        COLORREF c = mix(top, bottom, (double)y / h);
        fillRect(dc, r.left, r.top + y, r.right, std::min((int)r.top + y + 2, (int)r.bottom), c);
    }
}

void roundBoxXY(HDC dc, int l, int t, int r, int b, int rw, int rh, COLORREF fill, COLORREF border) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, pen);
    RoundRect(dc, l, t, r, b, rw, rh);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(br);
    DeleteObject(pen);
}

void roundBox(HDC dc, int l, int t, int r, int b, int rad, COLORREF fill, COLORREF border) {
    roundBoxXY(dc, l, t, r, b, rad, rad, fill, border);
}

void card(HDC dc, int l, int t, int r, int b) {
    roundBox(dc, l + 1, t + 4, r + 1, b + 4, 18, SHADOW, SHADOW);
    roundBox(dc, l, t, r, b, 18, WHITE_C, LINE_C);
}

void circle(HDC dc, int cx, int cy, int rad, COLORREF fill, COLORREF border) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, pen);
    Ellipse(dc, cx - rad, cy - rad, cx + rad + 1, cy + rad + 1);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(br);
    DeleteObject(pen);
}

void polygon(HDC dc, POINT* p, int n, COLORREF c) {
    HBRUSH br = CreateSolidBrush(c);
    HPEN pen = CreatePen(PS_SOLID, 1, c);
    HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, pen);
    Polygon(dc, p, n);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(br);
    DeleteObject(pen);
}

void text(HDC dc, const string& s, int l, int t, int r, int b, HFONT f, COLORREF c, UINT fmt = DT_LEFT) {
    RECT rc = { l, t, r, b };
    HGDIOBJ of = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, c);
    DrawTextA(dc, s.c_str(), -1, &rc, fmt | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, of);
}

int textWidth(HDC dc, const string& s, HFONT f) {
    SIZE sz;
    HGDIOBJ of = SelectObject(dc, f);
    GetTextExtentPoint32A(dc, s.c_str(), (int)s.size(), &sz);
    SelectObject(dc, of);
    return sz.cx;
}

void dashed(HDC dc, int x1, int x2, int y, COLORREF c) {
    for (int x = x1; x < x2; x += 9) fillRect(dc, x, y - 1, std::min(x + 5, x2), y + 1, c);
}

// Top-down airplane silhouette, centered at (cx, cy), pointing right, rotated by angle (degrees)
void drawPlane(HDC dc, int cx, int cy, double size, double angleDeg, COLORREF c) {
    static const int pts[][2] = {
        {100, 0}, {92, -5}, {62, -6}, {36, -40}, {28, -40}, {42, -6}, {14, -6}, {5, -20}, {0, -20},
        {2, -5}, {2, 5}, {0, 20}, {5, 20}, {14, 6}, {42, 6}, {28, 40}, {36, 40}, {62, 6}, {92, 5}
    };
    const int n = 19;
    POINT p[n];
    double a = angleDeg * 3.14159265 / 180.0, s = size / 100.0;
    for (int i = 0; i < n; i++) {
        double x = (pts[i][0] - 50) * s, y = pts[i][1] * s;
        p[i].x = cx + (int)floor(x * cos(a) - y * sin(a) + 0.5);
        p[i].y = cy + (int)floor(x * sin(a) + y * cos(a) + 0.5);
    }
    polygon(dc, p, n, c);
}

void barcode(HDC dc, int l, int t, int r, int b, unsigned seed) {
    int x = l;
    bool bar = true;
    while (x < r) {
        seed = seed * 1103515245u + 12345u;
        int w = 1 + (int)((seed >> 16) % 3);
        if (x + w > r) break;
        if (bar) fillRect(dc, x, t, x + w, b, INK);
        x += w;
        bar = !bar;
    }
}

void field(HDC dc, int x, int y, int w, const string& label, const string& value) {
    text(dc, label, x, y, x + w, y + 15, fLabel, MUTED);
    text(dc, value, x, y + 15, x + w, y + 38, fValue, INK);
}

// Sky banner with logo, title and a plane on a dotted flight path
void drawHeader(HDC dc, int top, int w, int h, const string& title, const string& sub, HFONT titleFont) {
    int bandH = h - 4;
    RECT band = { 0, top, w, top + bandH };
    gradient(dc, band, RGB(10, 32, 78), RGB(30, 94, 172));

    int saved = SaveDC(dc);
    IntersectClipRect(dc, 0, top, w, top + bandH);
    COLORREF cloud = RGB(50, 112, 190);
    circle(dc, w - 150, top + bandH - 4, 22, cloud, cloud);
    circle(dc, w - 118, top + bandH - 14, 30, cloud, cloud);
    circle(dc, w - 80, top + bandH - 2, 24, cloud, cloud);
    circle(dc, w - 40, top + bandH - 12, 28, cloud, cloud);
    circle(dc, w - 6, top + bandH - 2, 22, cloud, cloud);

    double x0 = w * 0.50, y0 = top + bandH - 10;
    double x1 = w * 0.66, y1 = top + bandH - 8;
    double x2 = w * 0.80, y2 = top + bandH * 0.38;
    for (double t = 0; t < 0.86; t += 0.07) {
        double u = 1 - t;
        int px = (int)(u * u * x0 + 2 * u * t * x1 + t * t * x2);
        int py = (int)(u * u * y0 + 2 * u * t * y1 + t * t * y2);
        circle(dc, px, py, 2, RGB(150, 190, 240), RGB(150, 190, 240));
    }
    double ang = atan2(y2 - y1, x2 - x1) * 180.0 / 3.14159265;
    drawPlane(dc, (int)x2, (int)y2, bandH * 0.55, ang, WHITE_C);
    RestoreDC(dc, saved);

    int rad = std::min(32, bandH / 2 - 8);
    int cy = top + bandH / 2;
    circle(dc, 22 + rad, cy, rad, GOLD, GOLD);
    drawPlane(dc, 22 + rad, cy, rad * 1.5, -45, NAVY);
    int tx = 22 + 2 * rad + 16;
    text(dc, title, tx, cy - 32, w, cy + 2, titleFont, WHITE_C, DT_LEFT | DT_BOTTOM);
    text(dc, sub, tx + 2, cy + 4, w - 20, cy + 26, fSub, RGB(176, 204, 240));
    fillRect(dc, 0, top + bandH, w, top + h, GOLD);
}

// ======================= Shared data for the popup window =======================
class Flight;

struct Ticket {
    string name, from, to, type;
    int flight, seat;
    double base, price;
};

enum { P_NONE, P_FLIGHTS, P_SEATS, P_TICKETS, P_PASSENGERS };
int popupKind = P_NONE;
int popupScroll = 0;
Flight* popupFlight = NULL;
vector<Flight*>* allFlights = NULL;
vector<Ticket> lastTickets;
string lastRef;

LRESULT CALLBACK PopupProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// ======================= Main window =======================
void quitProgram() {
    cout.rdbuf(oldBuffer);
    exit(0);
}

void flushScreen() {
    string text = screen.str(), converted;
    screen.str("");
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '\n') converted += "\r\n";
        else converted += text[i];
    }
    int length = GetWindowTextLengthA(outputBox);
    SendMessageA(outputBox, EM_SETSEL, length, length);
    SendMessageA(outputBox, EM_REPLACESEL, FALSE, (LPARAM)converted.c_str());
}

void drawButton(DRAWITEMSTRUCT* d) {
    int w = d->rcItem.right - d->rcItem.left, h = d->rcItem.bottom - d->rcItem.top;
    bool down = (d->itemState & ODS_SELECTED) != 0;
    bool off = (d->itemState & ODS_DISABLED) != 0;
    char buf[64];
    GetWindowTextA(d->hwndItem, buf, 64);
    string label = buf;
    int id = (int)d->CtlID;
    bool digit = (id >= 100 && id <= 109);

    HDC m = CreateCompatibleDC(d->hDC);
    HBITMAP bmp = CreateCompatibleBitmap(d->hDC, w, h);
    HGDIOBJ oldBmp = SelectObject(m, bmp);
    fillRect(m, 0, 0, w, h, WHITE_C);

    COLORREF fill, textC;
    if (id >= 200)      { fill = (id == 200) ? RGB(96, 108, 130) : NAVY; textC = WHITE_C; }
    else if (id == 110) { fill = RED_C;   textC = WHITE_C; }
    else if (id == 111) { fill = GREEN_C; textC = WHITE_C; }
    else if (id == 112) { fill = GOLD;    textC = NAVY; }
    else                { fill = RGB(246, 249, 253); textC = NAVY; }
    if (off) { fill = RGB(228, 234, 243); textC = MUTED; }

    COLORREF shadow = digit ? RGB(196, 210, 232) : mix(fill, RGB(0, 0, 0), 0.28);
    COLORREF border = digit ? RGB(196, 210, 232) : fill;
    int lift = down ? 3 : 0;
    if (!down) roundBox(m, 0, 3, w, h, 14, shadow, shadow);
    roundBox(m, 0, lift, w, h - 3 + lift, 14, down ? mix(fill, RGB(0, 0, 0), 0.08) : fill, border);
    int top = lift, bottom = h - 3 + lift;

    if (id >= 200) {
        int cy = (top + bottom) / 2;
        if (id >= 300) {   // flight button: "101 Cairo > Aswan"
            size_t sp = label.find(' ');
            roundBox(m, 8, cy - 13, 50, cy + 13, 26, GOLD, GOLD);
            text(m, label.substr(0, sp), 8, top, 50, bottom, fBtn, NAVY, CV);
            text(m, label.substr(sp + 1), 60, top, w - 30, bottom, fBtn, textC, LV);
        } else {
            circle(m, 24, cy, 13, off ? RGB(206, 214, 228) : GOLD, off ? RGB(206, 214, 228) : GOLD);
            char num[2] = { (char)('0' + id - 200), '\0' };
            text(m, num, 11, top, 39, bottom, fBtn, NAVY, CV);
            text(m, label, 48, top, w - 30, bottom, fBtn, textC, LV);
        }
        text(m, ">", w - 30, top, w - 14, bottom, fBtn, off ? MUTED : RGB(150, 180, 230), RV);
    } else {
        text(m, label, 0, top, w, bottom, digit ? fBtnBig : fBtn, textC, CV);
    }

    BitBlt(d->hDC, d->rcItem.left, d->rcItem.top, w, h, m, 0, 0, SRCCOPY);
    SelectObject(m, oldBmp);
    DeleteObject(bmp);
    DeleteDC(m);
}

void paintMain(HDC dc, int w, int h) {
    RECT body = { 0, HEADER_H, w, h };
    gradient(dc, body, RGB(232, 240, 250), RGB(210, 224, 243));
    drawHeader(dc, 0, w, HEADER_H, "NILE WINGS AIRLINES",
               "Flight booking system  |  Domestic & International", fTitle);

    card(dc, 16, 108, 576, 404);
    circle(dc, 36, 124, 4, GOLD, GOLD);
    text(dc, "FLIGHT DESK", 46, 116, 400, 134, fLabel, NAVY);

    card(dc, 588, 108, 884, 404);
    circle(dc, 608, 124, 4, GOLD, GOLD);
    text(dc, flightMode ? "CHOOSE FLIGHT" : "MAIN MENU", 618, 116, 880, 134, fLabel, NAVY);

    card(dc, 16, 416, 884, 590);
    roundBox(dc, 30, 426, 870, 460, 12, FIELD_BG, RGB(196, 212, 234));
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id >= 100 && id <= 109) {
            char digit[2] = { (char)('0' + id - 100), '\0' };
            if (menuMode) {
                SetWindowTextA(inputBox, digit);
                inputReady = true;
            } else {
                SendMessageA(inputBox, EM_REPLACESEL, TRUE, (LPARAM)digit);
            }
            SetFocus(inputBox);
        } else if (id >= 200 && id <= 204) {
            if (menuMode) {
                char digit[2] = { (char)('0' + id - 200), '\0' };
                SetWindowTextA(inputBox, digit);
                inputReady = true;
            }
            SetFocus(inputBox);
        } else if (id == 110) {
            char s[256];
            GetWindowTextA(inputBox, s, 256);
            string text = s;
            if (!text.empty()) text.erase(text.size() - 1);
            SetWindowTextA(inputBox, text.c_str());
            SetFocus(inputBox);
            SendMessageA(inputBox, EM_SETSEL, text.size(), text.size());
        } else if (id >= 300 && id <= 303) {
            char label[64];
            GetWindowTextA((HWND)lParam, label, 64);
            SetWindowTextA(inputBox, to_string(atoi(label)).c_str());
            inputReady = true;
            SetFocus(inputBox);
        } else if (id == 112) {
            if (!menuMode) {
                SetWindowTextA(inputBox, "0");
                inputReady = true;
            }
            SetFocus(inputBox);
        } else if (id == 111) {
            inputReady = true;
            SetFocus(inputBox);
        }
        return 0;
    }
    case WM_DRAWITEM:
        drawButton((DRAWITEMSTRUCT*)lParam);
        return TRUE;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wParam;
        SetTextColor(dc, INK);
        if ((HWND)lParam == inputBox) {
            SetBkColor(dc, FIELD_BG);
            return (LRESULT)fieldBrush;
        }
        SetBkColor(dc, WHITE_C);
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HDC m = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ ob = SelectObject(m, bmp);
        paintMain(m, rc.right, rc.bottom);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, m, 0, 0, SRCCOPY);
        SelectObject(m, ob);
        DeleteObject(bmp);
        DeleteDC(m);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

HWND addControl(const char* kind, const char* text, DWORD style,
                int x, int y, int w, int h, int id, HFONT font) {
    HWND c = CreateWindowA(kind, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
                           mainWindow, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
    SendMessageA(c, WM_SETFONT, (WPARAM)font, TRUE);
    return c;
}

void createGUI() {
    fTitle    = makeFont(28, FW_BOLD, "Segoe UI");
    fHead     = makeFont(24, FW_BOLD, "Segoe UI");
    fSub      = makeFont(15, FW_NORMAL, "Segoe UI");
    fMono     = makeFont(17, FW_NORMAL, "Consolas");
    fInput    = makeFont(19, FW_SEMIBOLD, "Segoe UI");
    fBtn      = makeFont(16, FW_SEMIBOLD, "Segoe UI");
    fBtnBig   = makeFont(20, FW_BOLD, "Segoe UI");
    fLabel    = makeFont(11, FW_BOLD, "Segoe UI");
    fValue    = makeFont(16, FW_SEMIBOLD, "Segoe UI");
    fValueBig = makeFont(22, FW_BOLD, "Segoe UI");
    fBig      = makeFont(32, FW_BOLD, "Segoe UI");
    fSmall    = makeFont(13, FW_NORMAL, "Segoe UI");
    fieldBrush = CreateSolidBrush(FIELD_BG);

    WNDCLASSA wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "AirlineWindow";
    wc.hbrBackground = NULL;
    wc.hCursor = LoadCursorA(NULL, MAKEINTRESOURCEA(32512));
    wc.hIcon = LoadIconA(NULL, MAKEINTRESOURCEA(32512));
    RegisterClassA(&wc);

    WNDCLASSA pc = wc;
    pc.lpfnWndProc = PopupProc;
    pc.lpszClassName = "AirlinePopup";
    RegisterClassA(&pc);

    RECT wa;
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT r = { 0, 0, MAIN_W, MAIN_H };
    AdjustWindowRect(&r, style, FALSE);
    int mw = r.right - r.left, mh = r.bottom - r.top;

    DWORD pstyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VSCROLL;
    RECT pr = { 0, 0, POPUP_W, POPUP_H };
    AdjustWindowRect(&pr, pstyle, FALSE);
    int pw = pr.right - pr.left, ph = pr.bottom - pr.top;

    int waW = wa.right - wa.left, waH = wa.bottom - wa.top;
    int total = mw + 8 + pw;
    int mx = (total <= waW) ? wa.left + (waW - total) / 2 : wa.left;
    int my = wa.top + std::max(0, (waH - mh) / 2);

    mainWindow = CreateWindowA("AirlineWindow", "Nile Wings Airlines", style,
                               mx, my, mw, mh, NULL, NULL, wc.hInstance, NULL);

    outputBox = addControl("EDIT", "", WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                           32, 138, 528, 256, 0, fMono);
    inputBox = addControl("EDIT", "", ES_AUTOHSCROLL, 42, 431, 816, 26, 0, fInput);
    SendMessageA(outputBox, EM_SETLIMITTEXT, 1000000, 0);
    SendMessageA(outputBox, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(4, 4));
    SendMessageA(inputBox, EM_SETLIMITTEXT, 100, 0);

    const char* menuLabels[5] = { "Show flights", "Book a seat", "Cancel booking", "Passenger list", "Exit" };
    int menuIds[5] = { 201, 202, 203, 204, 200 };
    for (int i = 0; i < 5; i++)
        menuButtons[i] = addControl("BUTTON", menuLabels[i], BS_OWNERDRAW,
                                    602, 148 + i * 50, 268, 44, menuIds[i], fBtn);

    // flight buttons sit in the same place as the menu, hidden until needed
    for (int i = 0; i < 4; i++) {
        flightButtons[i] = addControl("BUTTON", "", BS_OWNERDRAW, 602, 148 + i * 50, 268, 44, 300 + i, fBtn);
        ShowWindow(flightButtons[i], SW_HIDE);
    }
    flightBack = addControl("BUTTON", "BACK TO MENU", BS_OWNERDRAW, 602, 348, 268, 44, 112, fBtn);
    ShowWindow(flightBack, SW_HIDE);

    const char* digits = "1234567890";
    for (int i = 0; i < 10; i++) {
        char label[2] = { digits[i], '\0' };
        addControl("BUTTON", label, BS_OWNERDRAW, 30 + i * 84, 470, 76, 44,
                   100 + digits[i] - '0', fBtnBig);
    }
    addControl("BUTTON", "<   DELETE", BS_OWNERDRAW, 30, 522, 260, 50, 110, fBtn);
    backButton = addControl("BUTTON", "BACK TO MENU", BS_OWNERDRAW, 298, 522, 200, 50, 112, fBtn);
    addControl("BUTTON", "ENTER   >", BS_OWNERDRAW, 506, 522, 364, 50, 111, fBtn);

    int px = (total <= waW) ? mx + mw + 8 : wa.right - pw;
    popup = CreateWindowA("AirlinePopup", "Nile Wings", pstyle, px, my, pw, ph,
                          NULL, NULL, wc.hInstance, NULL);

    ShowWindow(mainWindow, SW_SHOW);
    UpdateWindow(mainWindow);
    SetFocus(inputBox);
}

void setMenuEnabled(bool on) {
    for (int i = 0; i < 5; i++) EnableWindow(menuButtons[i], on ? TRUE : FALSE);
    EnableWindow(backButton, on ? FALSE : TRUE);
}

string readLine(const string& prompt) {
    cout << prompt;
    flushScreen();
    SetWindowTextA(inputBox, "");
    inputReady = false;
    MSG msg;
    while (!inputReady) {
        if (GetMessageA(&msg, NULL, 0, 0) <= 0) quitProgram();
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            inputReady = true;
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    char s[256];
    GetWindowTextA(inputBox, s, 256);
    cout << s << '\n';
    if (!menuMode && string(s) == "0") throw BackToMenu();
    return s;
}

int readInt(const string& prompt) {
    string s = readLine(prompt);
    char* end;
    long n = strtol(s.c_str(), &end, 10);
    return (!s.empty() && *end == '\0') ? (int)n : -1;
}

// ======================= Flight classes =======================
class Flight {
private:
    int number;
    string from, to;
    double basePrice;
    vector<string> seats;
public:
    Flight(int n, const string& f, const string& t, double p, int count)
        : number(n), from(f), to(t), basePrice(p), seats(count) {}
    virtual ~Flight() {}
    int getNumber() const { return number; }
    string getFrom() const { return from; }
    string getTo() const { return to; }
    double getBasePrice() const { return basePrice; }
    virtual double price() const = 0;
    virtual string type() const = 0;
    int seatCount() const { return (int)seats.size(); }
    bool hasBookings() const { return freeSeats() < seatCount(); }
    bool validSeat(int seat) const { return seat >= 1 && seat <= seatCount(); }
    bool isFree(int seat) const { return validSeat(seat) && seats[seat - 1].empty(); }
    string passengerAt(int seat) const { return validSeat(seat) ? seats[seat - 1] : ""; }
    int freeSeats() const {
        int n = 0;
        for (size_t i = 0; i < seats.size(); i++)
            if (seats[i].empty()) n++;
        return n;
    }
    void display() const {
        cout << number << " | " << from << " -> " << to << " | " << type()
             << " | " << price() << " EGP | Free seats: " << freeSeats() << '\n';
    }
    void showSeats() const {
        for (size_t i = 0; i < seats.size(); i++) {
            if (seats[i].empty()) cout << "[" << i + 1 << "] ";
            else cout << "[X] ";
            if ((i + 1) % 4 == 0) cout << '\n';
        }
    }
    bool book(int seat, const string& name) {
        if (!isFree(seat) || name.empty()) return false;
        seats[seat - 1] = name;
        return true;
    }
    bool cancel(int seat, const string& name) {
        if (!validSeat(seat) || name.empty() || seats[seat - 1] != name) return false;
        seats[seat - 1] = "";
        return true;
    }
    void showPassengers() const {
        for (size_t i = 0; i < seats.size(); i++)
            if (!seats[i].empty())
                cout << "Seat " << i + 1 << " : " << seats[i] << '\n';
        if (freeSeats() == seatCount()) cout << "No passengers.\n";
    }
};

class DomesticFlight : public Flight {
public:
    DomesticFlight(int n, const string& f, const string& t, double p)
        : Flight(n, f, t, p, 12) {}
    double price() const { return getBasePrice(); }
    string type() const { return "Domestic"; }
};

class InternationalFlight : public Flight {
public:
    InternationalFlight(int n, const string& f, const string& t, double p)
        : Flight(n, f, t, p, 20) {}
    double price() const { return getBasePrice() * 1.14; }
    string type() const { return "International"; }
};

// ======================= Popup window: flights / seats / tickets / passengers =======================
string routeLine(Flight* f) {
    return "Flight NW" + to_string(f->getNumber()) + "  |  " +
           cityCode(f->getFrom()) + " -> " + cityCode(f->getTo());
}

int paintFlights(HDC dc, int w, int y) {
    drawHeader(dc, y, w, 76, "Departures board", "Type the flight number in the main window", fHead);
    y += 92;
    if (!allFlights) return y;
    for (size_t i = 0; i < allFlights->size(); i++) {
        Flight* f = (*allFlights)[i];
        if (bookedOnly && !f->hasBookings()) continue;
        bool intl = f->type() == "International";
        COLORREF accent = intl ? PURPLE : GREEN_C;
        int l = 20, r = w - 20, t = y, b = y + 104;
        card(dc, l, t, r, b);
        fillRect(dc, l + 1, t + 14, l + 6, b - 14, accent);

        text(dc, "FLIGHT  NW" + to_string(f->getNumber()), l + 22, t + 12, l + 250, t + 28, fLabel, MUTED);
        text(dc, cityCode(f->getFrom()), l + 22, t + 28, l + 110, t + 72, fBig, INK);
        text(dc, f->getFrom(), l + 24, t + 72, l + 120, t + 92, fSmall, MUTED);
        dashed(dc, l + 106, l + 196, t + 50, RGB(170, 186, 210));
        circle(dc, l + 151, t + 50, 16, WHITE_C, WHITE_C);
        drawPlane(dc, l + 151, t + 50, 30, 0, NAVY2);
        text(dc, cityCode(f->getTo()), l + 204, t + 28, l + 300, t + 72, fBig, INK);
        text(dc, f->getTo(), l + 206, t + 72, l + 320, t + 92, fSmall, MUTED);

        string badge = upper(f->type());
        int bw = textWidth(dc, badge, fLabel) + 24;
        COLORREF soft = mix(accent, WHITE_C, 0.85);
        roundBox(dc, r - 20 - bw, t + 12, r - 20, t + 34, 22, soft, soft);
        text(dc, badge, r - 20 - bw, t + 12, r - 20, t + 34, fLabel, accent, CV);

        text(dc, money(f->price()) + " EGP", r - 260, t + 38, r - 20, t + 66, fValueBig, INK, DT_RIGHT);
        int freeN = f->freeSeats(), all = f->seatCount();
        string seatTxt = to_string(freeN) + " of " + to_string(all) + " seats free" +
                         (intl ? "  |  incl. 14% tax" : "");
        text(dc, seatTxt, r - 300, t + 66, r - 20, t + 84, fSmall, MUTED, DT_RIGHT);
        int bl = r - 170, br = r - 20;
        roundBox(dc, bl, t + 88, br, t + 94, 6, LINE_C, LINE_C);
        int fillW = (br - bl) * freeN / all;
        if (fillW > 6) roundBox(dc, bl, t + 88, bl + fillW, t + 94, 6, accent, accent);
        y = b + 14;
    }
    return y + 6;
}

int paintSeats(HDC dc, int w, int y) {
    Flight* f = popupFlight;
    drawHeader(dc, y, w, 76, "Seat map", f ? routeLine(f) : "", fHead);
    y += 100;
    if (!f) return y;

    int n = f->seatCount(), rows = (n + 3) / 4;
    int cx = w / 2, l = cx - 166, r = cx + 166;
    int top = y, sy = top + 124, bottom = sy + rows * 58 + 70;

    COLORREF wing = RGB(196, 212, 234);
    int wy = sy + rows * 29 - 40;
    POINT lw[4] = { {l + 6, wy}, {l - 110, wy + 66}, {l - 110, wy + 92}, {l + 6, wy + 70} };
    POINT rw[4] = { {r - 6, wy}, {r + 110, wy + 66}, {r + 110, wy + 92}, {r - 6, wy + 70} };
    POINT lt[4] = { {cx - 24, bottom - 60}, {cx - 110, bottom - 6}, {cx - 110, bottom + 14}, {cx - 24, bottom - 30} };
    POINT rt[4] = { {cx + 24, bottom - 60}, {cx + 110, bottom - 6}, {cx + 110, bottom + 14}, {cx + 24, bottom - 30} };
    polygon(dc, lw, 4, wing);
    polygon(dc, rw, 4, wing);
    polygon(dc, lt, 4, wing);
    polygon(dc, rt, 4, wing);

    roundBoxXY(dc, l + 3, top + 5, r + 3, bottom + 5, 332, 200, SHADOW, SHADOW);
    roundBoxXY(dc, l, top, r, bottom, 332, 200, WHITE_C, LINE_C);
    roundBox(dc, cx - 50, top + 30, cx + 50, top + 52, 22, NAVY2, NAVY2);
    text(dc, "COCKPIT", cx - 60, top + 58, cx + 60, top + 74, fLabel, MUTED, DT_CENTER);

    const char* letters = "ABCD";
    int seatX[4] = { l + 28, l + 92, l + 186, l + 250 };
    for (int c = 0; c < 4; c++)
        text(dc, string(1, letters[c]), seatX[c], sy - 24, seatX[c] + 54, sy - 6, fLabel, MUTED, DT_CENTER);

    for (int i = 0; i < n; i++) {
        int row = i / 4, c = i % 4;
        int x = seatX[c], yy = sy + row * 58;
        bool freeSeat = f->isFree(i + 1);
        COLORREF bd = freeSeat ? GREEN_C : RED_C;
        COLORREF fl = freeSeat ? RGB(226, 246, 236) : RGB(253, 229, 227);
        roundBox(dc, x, yy, x + 54, yy + 46, 14, fl, bd);
        fillRect(dc, x + 12, yy + 5, x + 42, yy + 8, mix(bd, WHITE_C, 0.5));
        text(dc, freeSeat ? to_string(i + 1) : "X", x, yy + 6, x + 54, yy + 46, fBtnBig, bd, CV);
        if (c == 0)
            text(dc, to_string(row + 1), cx - 20, yy, cx + 20, yy + 46, fLabel, MUTED, CV);
    }

    y = bottom + 34;
    int lx = cx - 190;
    roundBox(dc, lx, y, lx + 22, y + 22, 8, RGB(226, 246, 236), GREEN_C);
    text(dc, "Available", lx + 30, y, lx + 120, y + 22, fSmall, INK, LV);
    roundBox(dc, lx + 120, y, lx + 142, y + 22, 8, RGB(253, 229, 227), RED_C);
    text(dc, "Booked", lx + 150, y, lx + 230, y + 22, fSmall, INK, LV);
    text(dc, to_string(f->freeSeats()) + " of " + to_string(n) + " seats free",
         lx + 230, y, cx + 190, y + 22, fValue, NAVY, RV);
    return y + 50;
}

void drawTicket(HDC dc, int x, int y, int W, const Ticket& t) {
    const int H = 230;
    int sx = x + W - 170;
    bool intl = t.type == "International";
    string gate = gateOf(t.flight, intl);

    roundBox(dc, x + 2, y + 5, x + W + 2, y + H + 5, 22, SHADOW, SHADOW);
    roundBox(dc, x, y, x + W, y + H, 22, WHITE_C, LINE_C);

    int saved = SaveDC(dc);
    IntersectClipRect(dc, x, y, x + W, y + 46);
    roundBox(dc, x, y, x + W, y + H, 22, NAVY, NAVY);
    roundBox(dc, sx, y, x + W, y + H, 22, GOLD, GOLD);
    fillRect(dc, sx, y, sx + 30, y + 46, GOLD);
    RestoreDC(dc, saved);

    drawPlane(dc, x + 30, y + 23, 30, -35, GOLD);
    text(dc, "NILE WINGS", x + 52, y + 6, sx - 10, y + 26, fValue, WHITE_C);
    text(dc, "AIRLINES", x + 53, y + 25, sx - 10, y + 40, fLabel, RGB(176, 204, 240));
    text(dc, "BOARDING PASS", x, y, sx - 20, y + 46, fLabel, GOLD, RV);
    text(dc, upper(t.type), sx, y, x + W, y + 46, fLabel, NAVY, CV);

    for (int yy = y + 52; yy < y + H - 8; yy += 10) fillRect(dc, sx - 1, yy, sx + 1, yy + 5, RGB(190, 202, 222));
    circle(dc, sx, y, 11, PAGE_BG, PAGE_BG);
    circle(dc, sx, y + H, 11, PAGE_BG, PAGE_BG);

    // main part
    int L = x + 22, R = sx - 22, mid = (L + R) / 2;
    text(dc, cityCode(t.from), L, y + 52, L + 120, y + 96, fBig, NAVY);
    text(dc, t.from, L + 2, y + 95, L + 140, y + 112, fSmall, MUTED);
    text(dc, cityCode(t.to), R - 120, y + 52, R, y + 96, fBig, NAVY, DT_RIGHT);
    text(dc, t.to, R - 140, y + 95, R - 2, y + 112, fSmall, MUTED, DT_RIGHT);
    dashed(dc, L + 92, R - 92, y + 74, RGB(176, 190, 214));
    circle(dc, mid, y + 74, 18, WHITE_C, WHITE_C);
    drawPlane(dc, mid, y + 74, 34, 0, GOLD);
    text(dc, "NON-STOP", mid - 60, y + 95, mid + 60, y + 110, fLabel, MUTED, DT_CENTER);

    field(dc, L, y + 124, 170, "PASSENGER", upper(t.name));
    field(dc, L + 185, y + 124, 80, "FLIGHT", "NW" + to_string(t.flight));
    field(dc, L + 275, y + 124, 70, "SEAT", seatCode(t.seat));
    field(dc, L, y + 174, 110, "DATE", todayStr());
    field(dc, L + 120, y + 174, 75, "BOARDING", boardingTime(t.flight));
    field(dc, L + 205, y + 174, 55, "GATE", gate);
    field(dc, L + 265, y + 174, 100, "CLASS", "ECONOMY");

    // stub
    int S = sx + 18, SR = x + W - 18;
    field(dc, S, y + 56, SR - S, "PASSENGER", upper(t.name));
    field(dc, S, y + 100, SR - S, "ROUTE", cityCode(t.from) + "  >  " + cityCode(t.to));
    field(dc, S, y + 144, 60, "SEAT", seatCode(t.seat));
    field(dc, S + 70, y + 144, 60, "GATE", gate);

    unsigned seed = 2166136261u;
    for (size_t i = 0; i < t.name.size(); i++) seed = (seed ^ (unsigned char)t.name[i]) * 16777619u;
    seed += t.seat * 31u + t.flight;
    barcode(dc, S, y + 192, SR, y + 218, seed);
}

int drawInvoice(HDC dc, int x, int y, int W) {
    int n = (int)lastTickets.size();
    int H = 268 + n * 30;
    card(dc, x, y, x + W, y + H);
    text(dc, "INVOICE", x + 22, y + 16, x + 300, y + 48, fHead, NAVY);
    text(dc, "Ref " + lastRef + "   |   " + todayStr(), x, y + 24, x + W - 22, y + 44, fSmall, MUTED, DT_RIGHT);
    fillRect(dc, x + 22, y + 58, x + W - 22, y + 60, LINE_C);

    int cNum = x + 22, cName = x + 50, cSeat = x + 210;
    int baseR = x + W - 220, taxR = x + W - 122, totR = x + W - 22;
    int hy = y + 70;
    text(dc, "#", cNum, hy, cName, hy + 16, fLabel, MUTED);
    text(dc, "PASSENGER", cName, hy, cSeat, hy + 16, fLabel, MUTED);
    text(dc, "SEAT", cSeat, hy, cSeat + 60, hy + 16, fLabel, MUTED);
    text(dc, "BASE", baseR - 100, hy, baseR, hy + 16, fLabel, MUTED, DT_RIGHT);
    text(dc, "TAX", taxR - 90, hy, taxR, hy + 16, fLabel, MUTED, DT_RIGHT);
    text(dc, "TOTAL", totR - 95, hy, totR, hy + 16, fLabel, MUTED, DT_RIGHT);

    double sumBase = 0, sumTax = 0, sumAll = 0;
    for (int i = 0; i < n; i++) {
        const Ticket& t = lastTickets[i];
        int ry = y + 94 + i * 30;
        if (i % 2 == 0) roundBox(dc, x + 14, ry, x + W - 14, ry + 28, 10, FIELD_BG, FIELD_BG);
        double tax = t.price - t.base;
        sumBase += t.base;
        sumTax += tax;
        sumAll += t.price;
        text(dc, to_string(i + 1), cNum, ry, cName, ry + 28, fSmall, MUTED, LV);
        text(dc, t.name, cName, ry, cSeat - 8, ry + 28, fValue, INK, LV);
        text(dc, seatCode(t.seat), cSeat, ry, cSeat + 60, ry + 28, fSmall, INK, LV);
        text(dc, money(t.base), baseR - 100, ry, baseR, ry + 28, fSmall, INK, RV);
        text(dc, money(tax), taxR - 90, ry, taxR, ry + 28, fSmall, INK, RV);
        text(dc, money(t.price), totR - 95, ry, totR, ry + 28, fValue, INK, RV);
    }

    int sy = y + 94 + n * 30 + 10;
    fillRect(dc, x + 22, sy, x + W - 22, sy + 1, LINE_C);
    text(dc, "Subtotal (" + to_string(n) + " ticket" + (n == 1 ? "" : "s") + ")",
         x + W - 330, sy + 10, totR - 120, sy + 32, fSmall, MUTED, LV);
    text(dc, money(sumBase) + " EGP", totR - 150, sy + 10, totR, sy + 32, fValue, INK, RV);
    text(dc, "Taxes (14% international)", x + W - 330, sy + 38, totR - 120, sy + 60, fSmall, MUTED, LV);
    text(dc, money(sumTax) + " EGP", totR - 150, sy + 38, totR, sy + 60, fValue, INK, RV);

    roundBox(dc, x + 14, sy + 74, x + W - 14, sy + 124, 16, NAVY, NAVY);
    text(dc, "TOTAL TO PAY", x + 34, sy + 74, x + 250, sy + 124, fValue, WHITE_C, LV);
    text(dc, money(sumAll) + " EGP", x + 200, sy + 74, x + W - 34, sy + 124, fValueBig, GOLD, RV);
    text(dc, "Thank you for flying Nile Wings  -  have a pleasant trip!",
         x, sy + 132, x + W, sy + 152, fSmall, MUTED, DT_CENTER);
    return y + H;
}

int paintTickets(HDC dc, int w, int y) {
    int n = (int)lastTickets.size();
    drawHeader(dc, y, w, 76, "Boarding passes",
               to_string(n) + " ticket" + (n == 1 ? "" : "s") + "  |  Booking ref " + lastRef, fHead);
    y += 96;
    for (int i = 0; i < n; i++) {
        drawTicket(dc, 20, y, w - 40, lastTickets[i]);
        y += 230 + 20;
    }
    y = drawInvoice(dc, 20, y, w - 40);
    return y + 24;
}

int paintPassengers(HDC dc, int w, int y) {
    Flight* f = popupFlight;
    drawHeader(dc, y, w, 76, "Passenger list", f ? routeLine(f) : "", fHead);
    y += 96;
    if (!f) return y;
    int count = f->seatCount() - f->freeSeats();
    int H = 84 + std::max(1, count) * 34;
    card(dc, 20, y, w - 20, y + H);
    text(dc, "MANIFEST", 40, y + 18, 300, y + 34, fLabel, NAVY);
    text(dc, to_string(count) + " passenger" + (count == 1 ? "" : "s"), 300, y + 16, w - 40, y + 34, fSmall, MUTED, DT_RIGHT);
    text(dc, "SEAT", 40, y + 46, 120, y + 62, fLabel, MUTED);
    text(dc, "NO.", 110, y + 46, 160, y + 62, fLabel, MUTED);
    text(dc, "PASSENGER NAME", 170, y + 46, w - 40, y + 62, fLabel, MUTED);
    int ry = y + 68, i = 0;
    if (count == 0)
        text(dc, "No passengers on this flight yet.", 20, ry, w - 20, ry + 34, fSmall, MUTED, CV);
    for (int s = 1; s <= f->seatCount(); s++) {
        if (f->isFree(s)) continue;
        if (i++ % 2 == 0) roundBox(dc, 30, ry, w - 30, ry + 32, 10, FIELD_BG, FIELD_BG);
        roundBox(dc, 40, ry + 5, 90, ry + 27, 12, NAVY2, NAVY2);
        text(dc, seatCode(s), 40, ry + 5, 90, ry + 27, fLabel, WHITE_C, CV);
        text(dc, to_string(s), 110, ry, 160, ry + 32, fSmall, MUTED, LV);
        text(dc, f->passengerAt(s), 170, ry, w - 40, ry + 32, fValue, INK, LV);
        ry += 34;
    }
    return y + H + 24;
}

// Paints everything starting at y0, returns the total height
int paintPopupContent(HDC dc, int w, int y0) {
    int y = y0;
    switch (popupKind) {
    case P_FLIGHTS:    y = paintFlights(dc, w, y); break;
    case P_SEATS:      y = paintSeats(dc, w, y); break;
    case P_TICKETS:    y = paintTickets(dc, w, y); break;
    case P_PASSENGERS: y = paintPassengers(dc, w, y); break;
    }
    return y - y0;
}

int popupContentHeight(int w) {
    HDC screenDC = GetDC(NULL);
    HDC m = CreateCompatibleDC(screenDC);
    HBITMAP bmp = CreateCompatibleBitmap(screenDC, 1, 1);
    HGDIOBJ ob = SelectObject(m, bmp);
    int h = paintPopupContent(m, w, 0);
    SelectObject(m, ob);
    DeleteObject(bmp);
    DeleteDC(m);
    ReleaseDC(NULL, screenDC);
    return h;
}

void setPopupScroll(int pos) {
    RECT rc;
    GetClientRect(popup, &rc);
    int total = popupContentHeight(rc.right);
    int maxPos = std::max(0, total - (int)rc.bottom);
    popupScroll = std::max(0, std::min(pos, maxPos));
    SCROLLINFO si;
    ZeroMemory(&si, sizeof(si));
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = std::max(0, total - 1);
    si.nPage = rc.bottom;
    si.nPos = popupScroll;
    SetScrollInfo(popup, SB_VERT, &si, TRUE);
    InvalidateRect(popup, NULL, FALSE);
}

void showPopup(int kind, Flight* f = NULL) {
    popupKind = kind;
    popupFlight = f;
    const char* titles[] = { "Nile Wings", "Departures board", "Seat map",
                             "Boarding passes & invoice", "Passenger list" };
    SetWindowTextA(popup, titles[kind]);
    if (!IsWindowVisible(popup)) ShowWindow(popup, SW_SHOWNOACTIVATE);
    SetWindowPos(popup, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    setPopupScroll(0);
}

void refreshPopup() {
    setPopupScroll(popupScroll);
}

LRESULT CALLBACK PopupProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HDC m = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ ob = SelectObject(m, bmp);
        fillRect(m, 0, 0, rc.right, rc.bottom, PAGE_BG);
        paintPopupContent(m, rc.right, -popupScroll);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, m, 0, 0, SRCCOPY);
        SelectObject(m, ob);
        DeleteObject(bmp);
        DeleteDC(m);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE:
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_MOUSEWHEEL:
        setPopupScroll(popupScroll - (short)HIWORD(wParam) * 60 / 120);
        return 0;
    case WM_VSCROLL: {
        SCROLLINFO si;
        ZeroMemory(&si, sizeof(si));
        si.cbSize = sizeof(si);
        si.fMask = SIF_ALL;
        GetScrollInfo(hwnd, SB_VERT, &si);
        int pos = popupScroll;
        switch (LOWORD(wParam)) {
        case SB_LINEUP:        pos -= 40; break;
        case SB_LINEDOWN:      pos += 40; break;
        case SB_PAGEUP:        pos -= (int)si.nPage; break;
        case SB_PAGEDOWN:      pos += (int)si.nPage; break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: pos = si.nTrackPos; break;
        case SB_TOP:           pos = 0; break;
        case SB_BOTTOM:        pos = 1 << 20; break;
        }
        setPopupScroll(pos);
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

// ======================= Flight buttons =======================
// Shows the flight buttons while it exists, then brings the main menu back
struct FlightMenu {
    int count;
    FlightMenu(const vector<Flight*>& flights) : count((int)flights.size()) {
        for (size_t i = 0; i < flights.size() && i < 4; i++) {
            string label = to_string(flights[i]->getNumber()) + " " +
                           flights[i]->getFrom() + " > " + flights[i]->getTo();
            SetWindowTextA(flightButtons[i], label.c_str());
        }
        toggle(true);
    }
    ~FlightMenu() { toggle(false); }
    void toggle(bool on) {
        flightMode = on;
        for (int i = 0; i < 5; i++) ShowWindow(menuButtons[i], on ? SW_HIDE : SW_SHOW);
        for (int i = 0; i < 4; i++) ShowWindow(flightButtons[i], on && i < count ? SW_SHOW : SW_HIDE);
        ShowWindow(flightBack, on ? SW_SHOW : SW_HIDE);
        InvalidateRect(mainWindow, NULL, FALSE);
    }
};

// ======================= Airline =======================
class Airline {
private:
    vector<Flight*> flights;

    // all flights, or only the ones that have bookings
    vector<Flight*> available() const {
        vector<Flight*> list;
        for (size_t i = 0; i < flights.size(); i++)
            if (!bookedOnly || flights[i]->hasBookings()) list.push_back(flights[i]);
        return list;
    }

    Flight* choose() const {
        vector<Flight*> list = available();
        FlightMenu buttons(list);
        int n = readInt("Flight number: ");
        while (true) {
            for (size_t i = 0; i < list.size(); i++)
                if (list[i]->getNumber() == n) return list[i];
            n = readInt("Flight not found, try again: ");
        }
    }

public:
    Airline() {
        flights.push_back(new DomesticFlight(101, "Cairo", "Aswan", 2000));
        flights.push_back(new DomesticFlight(102, "Cairo", "Sharm", 1800));
        flights.push_back(new InternationalFlight(201, "Cairo", "Dubai", 9000));
        flights.push_back(new InternationalFlight(202, "Cairo", "London", 15000));
        allFlights = &flights;
    }
    ~Airline() {
        for (size_t i = 0; i < flights.size(); i++) delete flights[i];
    }

    void showFlights(bool onlyBooked = false) const {
        bookedOnly = onlyBooked;
        vector<Flight*> list = available();
        for (size_t i = 0; i < list.size(); i++) list[i]->display();
        showPopup(P_FLIGHTS);
    }

    // used by Cancel booking and Passenger list
    bool showBookedFlights() const {
        bookedOnly = true;
        if (available().empty()) {
            cout << "No flights available now.\n";
            ShowWindow(popup, SW_HIDE);
            return false;
        }
        showFlights(true);
        return true;
    }

    void book() {
        showFlights();
        Flight* f = choose();
        if (f->freeSeats() == 0) {
            cout << "Flight is full.\n";
            return;
        }
        showPopup(P_SEATS, f);
        f->showSeats();
        int count = readInt("How many seats: ");
        while (count < 1 || count > f->freeSeats())
            count = readInt("Wrong number, try again: ");

        lastTickets.clear();
        lastRef = makeRef();
        try {
            for (int i = 1; i <= count; i++) {
                cout << "--- Ticket " << i << " of " << count << " ---\n";
                int seat = readInt("Seat number: ");
                while (!f->isFree(seat)){
                    cout<<"This seat is reserved.\n";
                    seat = readInt("Please,choose another seat: ");
                }
                string name = readLine("Passenger name: ");
                while (name.empty())
                    name = readLine("Name is required, try again: ");
                f->book(seat, name);

                Ticket t;
                t.name = name;
                t.from = f->getFrom();
                t.to = f->getTo();
                t.type = f->type();
                t.flight = f->getNumber();
                t.seat = seat;
                t.base = f->getBasePrice();
                t.price = f->price();
                lastTickets.push_back(t);
                refreshPopup();
            }
        } catch (BackToMenu&) {
            // free the seats taken by this unfinished booking
            for (size_t i = 0; i < lastTickets.size(); i++)
                f->cancel(lastTickets[i].seat, lastTickets[i].name);
            lastTickets.clear();
            throw;
        }

        cout << "\n===== Booking summary =====\n";
        double total = 0;
        for (size_t i = 0; i < lastTickets.size(); i++) {
            cout << "Seat " << lastTickets[i].seat << " | " << lastTickets[i].name << " | "
                 << money(lastTickets[i].price) << " EGP\n";
            total += lastTickets[i].price;
        }
        cout << "Total price: " << money(total) << " EGP\n";
        cout << "Your boarding passes and invoice are in the tickets window.\n";
        showPopup(P_TICKETS, f);
    }

    void cancel() {
        if (!showBookedFlights()) return;
        Flight* f = choose();
        showPopup(P_SEATS, f);
        int seat = readInt("Seat number: ");
        while (!f->validSeat(seat) || f->isFree(seat))
            seat = readInt("This seat is not booked, try again: ");
        string name = readLine("Passenger name: ");
        cout << (f->cancel(seat, name) ? "Cancelled.\n" : "Name does not match.\n");
        refreshPopup();
    }

    void passengers() const {
        if (!showBookedFlights()) return;
        Flight* f = choose();
        f->showPassengers();
        showPopup(P_PASSENGERS, f);
    }
};

// ======================= main =======================
int main() {
    srand((unsigned)time(NULL));
    oldBuffer = cout.rdbuf(screen.rdbuf());
    FreeConsole();
    createGUI();
    Airline airline;
    cout << "Welcome to Nile Wings Airlines!\n";
    while (true) {
        cout << "\n===== Airline =====\n"
             << "1. Show flights\n2. Book seat\n3. Cancel booking\n"
             << "4. Passenger list\n0. Exit\n";
        menuMode = true;
        setMenuEnabled(true);
        string choice = readLine("Choice: ");
        while (choice != "0" && choice != "1" && choice != "2" &&
               choice != "3" && choice != "4") {
            choice = readLine("Invalid choice, try again: ");
        }
        menuMode = false;
        setMenuEnabled(false);
        if (choice == "0") break;
        if (choice != "1") cout << "(Press BACK or enter 0 to return to the menu)\n";
        try {
            if (choice == "1") airline.showFlights();
            else if (choice == "2") airline.book();
            else if (choice == "3") airline.cancel();
            else airline.passengers();
        } catch (BackToMenu&) {
            ShowWindow(popup, SW_HIDE);
        }
    }
    cout.rdbuf(oldBuffer);
    return 0;
}
