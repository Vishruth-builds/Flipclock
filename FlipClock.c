// FlipClock | Windows, C11. Build with build.bat or the command in README.md.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <stdlib.h>
#include <GL/gl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define FLIP_MS 585.0
#define IDLE_MS 300000u
#define CLASS_NAME "StudyFlipClock_01"
#define SIZE 1024

static HWND window;
static HDC dc;
static HGLRC context;
static int demo, preview, twelve, amber, visible, quit, animated;
static DWORD delay = IDLE_MS, lastInput;
static LARGE_INTEGER frequency;
static double start;
static int value[2] = {-1,-1}, changed[2];
static GLuint face[2], old[2];
static int width, height;

static double milliseconds(void) {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart * 1000.0 / frequency.QuadPart;
}

// Render white type on black. The brightness becomes our glyph coverage mask.
static int glyphs(unsigned char *mask, int number, int period) {
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = SIZE;
    info.bmiHeader.biHeight = -SIZE;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void *pixels = NULL;
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,NULL,0);
    if (!bmp || !mem) {
        if (bmp) DeleteObject(bmp);
        if (mem) DeleteDC(mem);
        return 0;
    }
    HGDIOBJ prev = SelectObject(mem,bmp);
    memset(pixels,0,SIZE*SIZE*4);
    SetTextColor(mem,RGB(255,255,255));
    SetBkMode(mem,TRANSPARENT);
    HFONT big = CreateFontA(-810,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,
                            0,0,ANTIALIASED_QUALITY,0,"Arial");
    HGDIOBJ original = SelectObject(mem,big);
    // Center each glyph separately, so a 1 cannot shift the other digit.
    for (int i=0; i<2; ++i) {
        char digit = (char)('0' + (i ? number%10 : number/10));
        RECT box = {94+i*418,0,512+i*418,SIZE};
        DrawTextA(mem,&digit,1,&box,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
    }
    if (period) {
        HFONT small = CreateFontA(-57,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,
                                  0,0,ANTIALIASED_QUALITY,0,"Arial");
        SelectObject(mem,small);
        TextOutA(mem,55,47,period==1 ? "AM" : "PM",2);
        SelectObject(mem,big);
        DeleteObject(small);
    }
    GdiFlush();
    for (int i=0;i<SIZE*SIZE;i++) mask[i]=((unsigned char*)pixels)[4*i];
    SelectObject(mem,original);
    SelectObject(mem,prev);
    DeleteObject(big);
    DeleteObject(bmp);
    DeleteDC(mem);
    return 1;
}

// Cache the card texture. Only digit changes trigger rasterization.
static unsigned char mask[SIZE*SIZE], rgba[SIZE*SIZE*4];
static void upload(GLuint texture, int n, int period) {
    if (!glyphs(mask,n,period)) { quit=1; return; }
    int ink[] = {amber?255:247,amber?183:244,amber?101:235};
    for (int y=0;y<SIZE;y++) {
        int base = y<512 ? 48-y/52 : 35+(y-512)/100;
        for (int x=0;x<SIZE;x++) {
            int i=y*SIZE+x, a=mask[i];
            int dx=abs(x-512)-448, dy=abs(y-512)-436;
            double edge=dx>0 && dy>0 ? sqrt(dx*dx+dy*dy*.71) : 0;
            int rim = edge>62 || y<3 || x<2 || x>1021;
            for (int c=0;c<3;c++) {
                int bg=base+c*2+(rim?17:0);
                rgba[4*i+c]=(unsigned char)((bg*(255-a)+ink[c]*a)/255);
            }
            rgba[4*i+3]=edge>=64 ? 0 : 255;
        }
    }
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,SIZE,SIZE,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
}

// Geometry uses a center hinge at y=0. Positive z points toward the viewer.
static void leaf(GLuint tex, double y, double z, int bottom, double light) {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,tex);
    glColor3d(light,light,light);
    glBegin(GL_QUADS);
    glTexCoord2d(0,.5); glVertex3d(-.5,0,0);
    glTexCoord2d(1,.5); glVertex3d( .5,0,0);
    glTexCoord2d(1,bottom); glVertex3d( .5,y,z);
    glTexCoord2d(0,bottom); glVertex3d(-.5,y,z);
    glEnd();
    glDisable(GL_TEXTURE_2D);
}

static void panel(double x, double y, double w, double h, double grey) {
    glColor3d(grey,grey,grey);
    glRectd(x,y,x+w,y+h);
}

static void drawCard(int i, double p) {
    glPushMatrix();
    glTranslated(i ? .522 : -.522,0,0);
    if (p>=1 || !changed[i]) {
        leaf(face[i],-.42,0,0,1);
        leaf(face[i], .42,0,1,1);
    } else {
        // Smoothstep slows both ends. At 90 degrees the reverse side appears.
        double angle=3.141592653589793*p*p*(3-2*p);
        double s=sin(angle), c=cos(angle);
        leaf(face[i],-.42,0,0,1-.15*s);
        leaf(old[i],  .42,0,1,1-.38*s);
        leaf(c>0 ? old[i] : face[i],-.42*c,.42*s,c<=0,1-.46*s*s);
    }
    panel(-.5,-.0035,1,.007,.025);
    for (int side=0;side<2;side++) {
        double x=side ? .467 : -.487;
        panel(x,-.038,.020,.076,.045);
        panel(x+.003,-.034,.014,.068,.22);
        panel(x+.003,-.034,.014,.004,.41);
    }
    glPopMatrix();
}

static void render(double p) {
    double unit=fmin(width/2.40,height/1.34);
    if (unit<=0) return;
    glViewport(0,0,width,height);
    glClearColor(.023f,.024f,.030f,1);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    double x=width/(2*unit*7), y=height/(2*unit*7);
    glFrustum(-x,x,y,-y,1,12);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslated(0,0,-7);
    drawCard(0,p);
    drawCard(1,p);
    SwapBuffers(dc);
}

static void update(void) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    int hour=t.wHour;
    if (twelve) hour=(hour+11)%12+1;
    int next[]={demo?t.wMinute:hour,demo?t.wSecond:t.wMinute};
    int period=twelve && !demo ? 1+(t.wHour>=12) : 0;
    int key=next[0]+100*period;
    if (value[0]==key && value[1]==next[1]) return;
    animated=value[0]>=0;
    for (int i=0;i<2;i++) {
        int k=i ? next[i] : key;
        changed[i]=value[i]!=k;
        if (!changed[i]) continue;
        GLuint tmp=old[i]; old[i]=face[i]; face[i]=tmp;
        upload(face[i],next[i],i ? 0 : period);
        value[i]=k;
    }
    start=milliseconds();
    if (!animated) render(1);
}

static void tick(void) {
    LASTINPUTINFO event={sizeof event,0};
    if (!GetLastInputInfo(&event)) { quit=1; return; }
    if (visible && event.dwTime!=lastInput) {
        ShowWindow(window,SW_HIDE);
        visible=animated=0;
        value[0]=value[1]=-1;
        if (preview) quit=1;
        return;
    }
    if (!visible) {
        if (!preview && GetTickCount()-event.dwTime<delay) return;
        lastInput=event.dwTime;
        visible=1;
        SetWindowPos(window,HWND_TOPMOST,0,0,GetSystemMetrics(SM_CXSCREEN),
            GetSystemMetrics(SM_CYSCREEN),SWP_SHOWWINDOW|SWP_NOACTIVATE);
    }
    update();
    if (animated) {
        double p=(milliseconds()-start)/FLIP_MS;
        render(p);
        if (p>=1) animated=0;
    }
}

static LRESULT CALLBACK events(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch (msg) {
    case WM_CLOSE: quit=1; return 0;
    case WM_SIZE: width=LOWORD(lp); height=HIWORD(lp); return 0;
    case WM_DISPLAYCHANGE:
        if (visible) SetWindowPos(hwnd,HWND_TOPMOST,0,0,GetSystemMetrics(SM_CXSCREEN),
            GetSystemMetrics(SM_CYSCREEN),SWP_NOACTIVATE);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd,&ps);
        if (visible && !animated && value[0]>=0) render(1);
        EndPaint(hwnd,&ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: SetCursor(NULL); return TRUE;
    }
    return DefWindowProcA(hwnd,msg,wp,lp);
}

static int initGL(void) {
    dc=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt={0};
    fmt.nSize=sizeof fmt; fmt.nVersion=1;
    fmt.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    fmt.iPixelType=PFD_TYPE_RGBA; fmt.cColorBits=32;
    int id=ChoosePixelFormat(dc,&fmt);
    if (!id || !SetPixelFormat(dc,id,&fmt)) return 0;
    context=wglCreateContext(dc);
    if (!context || !wglMakeCurrent(dc,context)) return 0;
    typedef BOOL (WINAPI *SwapInterval)(int);
    union { PROC proc; SwapInterval set; } vsync;
    vsync.proc=wglGetProcAddress("wglSwapIntervalEXT");
    if ((ULONG_PTR)vsync.proc>3 && (ULONG_PTR)vsync.proc!=(ULONG_PTR)-1)
        vsync.set(1);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glGenTextures(2,face);
    glGenTextures(2,old);
    return 1;
}

int WINAPI WinMain(HINSTANCE app,HINSTANCE prior,LPSTR args,int show) {
    (void)prior; (void)show;
    HWND existing=FindWindowA(CLASS_NAME,NULL);
    if (strstr(args,"--stop")) {
        if (existing) PostMessageA(existing,WM_CLOSE,0,0);
        return 0;
    }
    if (existing) {
        MessageBoxA(NULL,"Already running. Use FlipClock.exe --stop first.","FlipClock",MB_OK);
        return 0;
    }
    demo=strstr(args,"--demo")!=NULL;
    preview=demo || strstr(args,"--preview");
    twelve=strstr(args,"--12h")!=NULL;
    amber=strstr(args,"--amber")!=NULL;
    if (strstr(args,"--test")) delay=5000;
    SetProcessDPIAware();
    QueryPerformanceFrequency(&frequency);
    WNDCLASSA wc={0};
    wc.style=CS_OWNDC;
    wc.hInstance=app;
    wc.lpfnWndProc=events;
    wc.lpszClassName=CLASS_NAME;
    if (!RegisterClassA(&wc)) return 1;
    window=CreateWindowExA(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,CLASS_NAME,
        "FlipClock",WS_POPUP,0,0,0,0,NULL,NULL,app,NULL);
    if (!window || !initGL()) {
        MessageBoxA(NULL,"Could not create an OpenGL window.","FlipClock",MB_ICONERROR);
        return 1;
    }
    int fastTimer=0;
    while (!quit) {
        MSG msg;
        while (PeekMessageA(&msg,NULL,0,0,PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (quit) break;
        double before=milliseconds();
        tick();
        // SwapBuffers normally waits for vertical refresh. Cap unsynced drivers too.
        DWORD wait=visible ? 42 : 400;
        if (animated && !fastTimer) fastTimer=timeBeginPeriod(1)==TIMERR_NOERROR;
        if (!animated && fastTimer) { timeEndPeriod(1); fastTimer=0; }
        if (animated) wait=milliseconds()-before<3 ? 5 : 0;
        if (!quit) MsgWaitForMultipleObjects(0,NULL,FALSE,wait,QS_ALLINPUT);
    }
    if (fastTimer) timeEndPeriod(1);
    wglMakeCurrent(NULL,NULL);
    wglDeleteContext(context);
    ReleaseDC(window,dc);
    DestroyWindow(window);
    return 0;
}
