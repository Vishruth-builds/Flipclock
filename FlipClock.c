// gcc -std=c11 -Wall -Wextra -O2 FlipClock.c -o FlipClock.exe -mwindows -lgdi32 -luser32
// Run with --demo, --preview, --test, no arguments, or --stop.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

// 1. Settings. Change these and recompile.
#define IDLE_MS (5u * 60u * 1000u)
#define FLIP_MS 480u
#define USE_12_HOUR 0
#define CARD RGB(34,34,36)
#define INK RGB(237,236,230)
#define CLASS_NAME "StudyFlipClock_01"

static int demo, preview, visible, initialized, flipping;
static DWORD delay = IDLE_MS, started, lastInput;
static int previous[2], current[2]; // [0] hours, [1] minutes
static int pm;

// 2. Read the real clock. Demo substitutes minutes and seconds.
static int displayHour(int hour)
{
    if (!USE_12_HOUR) return hour;
    return hour % 12 ? hour % 12 : 12;
}

static void updateTime(HWND window, DWORD now)
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    int left = demo ? t.wMinute : displayHour(t.wHour);
    int right = demo ? t.wSecond : t.wMinute;
    pm = t.wHour >= 12;

    if (!initialized || left != current[0] || right != current[1]) {
        previous[0] = initialized ? current[0] : left;
        previous[1] = initialized ? current[1] : right;
        current[0] = left;
        current[1] = right;
        flipping = initialized;
        initialized = 1;
        started = now;
        InvalidateRect(window, NULL, FALSE);
    }
    if (flipping) {
        if (now - started >= FLIP_MS) flipping = 0;
        InvalidateRect(window, NULL, FALSE);
    }
}

// 3. A surface is an offscreen canvas. Restore the old bitmap before cleanup.
typedef struct {
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ old;
} Surface;

static Surface surface(HDC screen, int w, int h)
{
    Surface s;
    s.dc = CreateCompatibleDC(screen);
    s.bitmap = CreateCompatibleBitmap(screen, w, h);
    s.old = SelectObject(s.dc, s.bitmap);
    RECT r = {0,0,w,h};
    FillRect(s.dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
    return s;
}

static void releaseSurface(Surface s)
{
    SelectObject(s.dc, s.old);
    DeleteObject(s.bitmap);
    DeleteDC(s.dc);
}

// 4. Paint one complete card, ready to be sliced in half.
static void face(HDC dc, int w, int h, int value, HFONT font)
{
    char digits[4];
    snprintf(digits, sizeof digits, "%02d", value);
    RECT r = {0,0,w,h};
    FillRect(dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
    SelectObject(dc, GetStockObject(NULL_PEN));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, CARD);
    RoundRect(dc, 0, 0, w, h, h/9, h/9);
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, INK);
    DrawTextA(dc, digits, -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    SelectObject(dc, old);
}

// 5. Simulate a hinged flap by scaling only its vertical dimension.
static void card(HDC out, int x, int y, int w, int h, int index,
                 double progress, HFONT font)
{
    int half = h/2;
    Surface a = surface(out,w,h);
    face(a.dc,w,h,current[index],font);
    BitBlt(out,x,y,w,h,a.dc,0,0,SRCCOPY);

    if (progress < 1.0 && previous[index] != current[index]) {
        Surface b = surface(out,w,h);
        face(b.dc,w,h,previous[index],font);
        // The old bottom remains underneath the moving flap.
        BitBlt(out,x,y+half,w,half,b.dc,0,half,SRCCOPY);
        int height = (int)(half * fabs(cos(progress * 3.141592654)));
        if (height > 0) {
            if (progress < 0.5)
                StretchBlt(out,x,y+half-height,w,height,b.dc,0,0,w,half,SRCCOPY);
            else
                StretchBlt(out,x,y+half,w,height,a.dc,0,half,w,half,SRCCOPY);
        }
        releaseSurface(b);
    }
    RECT seam = {x,y+half-h/240-1,x+w,y+half+h/240+1};
    FillRect(out,&seam,(HBRUSH)GetStockObject(BLACK_BRUSH));
    releaseSurface(a);
}

// 6. Assemble the whole frame before copying it to the screen.
static void paint(HWND window)
{
    PAINTSTRUCT ps;
    HDC screen = BeginPaint(window,&ps);
    RECT r;
    GetClientRect(window,&r);
    int width = r.right, height = r.bottom;
    int w = min(width*43/100, height*8/10);
    int h = (w*9/20)*2; // even height for two equal halves
    if (h > 0 && initialized) {
        Surface frame = surface(screen,width,height);
        HFONT font = CreateFontA(-h*77/100,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,
            DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Arial");
        int gap = w/24, x = (width-2*w-gap)/2, y = (height-h)/2;
        double p = flipping ? (GetTickCount()-started)/(double)FLIP_MS : 1.0;
        card(frame.dc,x,y,w,h,0,p,font);
        card(frame.dc,x+w+gap,y,w,h,1,p,font);
        DeleteObject(font);
        if (USE_12_HOUR && !demo) {
            font = CreateFontA(-h/14,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,
                DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Arial");
            HGDIOBJ old = SelectObject(frame.dc,font);
            SetBkMode(frame.dc,TRANSPARENT);
            SetTextColor(frame.dc,INK);
            TextOutA(frame.dc,x+w/20,y+h/20,pm ? "PM" : "AM",2);
            SelectObject(frame.dc,old);
            DeleteObject(font);
        }
        BitBlt(screen,0,0,width,height,frame.dc,0,0,SRCCOPY);
        releaseSurface(frame);
    }
    EndPaint(window,&ps);
}

// 7. Idle time is measured in milliseconds since the last input event.
static void tick(HWND window)
{
    LASTINPUTINFO input = {sizeof input,0};
    if (!GetLastInputInfo(&input)) {
        DestroyWindow(window);
        return;
    }
    DWORD now = GetTickCount();
    if (visible && input.dwTime != lastInput) {
        if (preview) {
            DestroyWindow(window);
            return;
        }
        ShowWindow(window,SW_HIDE);
        visible = initialized = flipping = 0;
    } else if (!visible && (preview || now-input.dwTime >= delay)) {
        lastInput = input.dwTime;
        visible = 1;
        updateTime(window,now);
        SetWindowPos(window,HWND_TOPMOST,0,0,GetSystemMetrics(SM_CXSCREEN),
            GetSystemMetrics(SM_CYSCREEN),SWP_SHOWWINDOW | SWP_NOACTIVATE);
    } else if (visible) {
        updateTime(window,now);
    }
    // Sleep between checks. Only request fast frames during a flip.
    SetTimer(window,1,flipping ? 16 : (visible ? 80 : 500),NULL);
}

// 8. Windows delivers events to this callback.
static LRESULT CALLBACK events(HWND window, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_TIMER: tick(window); return 0;
    case WM_PAINT: paint(window); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: SetCursor(NULL); return TRUE;
    case WM_DESTROY: KillTimer(window,1); PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(window,msg,wp,lp);
}

// 9. Create a hidden window and wait for events.
int WINAPI WinMain(HINSTANCE instance, HINSTANCE prior, LPSTR args, int show)
{
    (void)prior;
    (void)show;
    HWND existing = FindWindowA(CLASS_NAME,NULL);
    if (!strcmp(args,"--stop")) {
        if (existing) PostMessageA(existing,WM_CLOSE,0,0);
        return 0;
    }
    if (existing) {
        MessageBoxA(NULL,"Already running. Use FlipClock.exe --stop first.",
                    "FlipClock",MB_OK);
        return 0;
    }
    demo = !strcmp(args,"--demo");
    preview = demo || !strcmp(args,"--preview");
    if (!strcmp(args,"--test")) delay = 5000;
    SetProcessDPIAware();
    WNDCLASSA wc = {0};
    wc.hInstance = instance;
    wc.lpfnWndProc = events;
    wc.lpszClassName = CLASS_NAME;
    if (!RegisterClassA(&wc)) return 1;
    HWND window = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        CLASS_NAME,"FlipClock",WS_POPUP,0,0,0,0,NULL,NULL,instance,NULL);
    if (!window) return 1;
    tick(window);
    MSG msg;
    while (GetMessageA(&msg,NULL,0,0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return 0;
}
