#ifndef UNICODE
#define UNICODE
#endif

#define _USE_MATH_DEFINES
#include <Windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>

#define DRAW_LINE(backbuffer, x0, y0, x1, y1, color) Win32_LineBresenhamsAlgorithm(backbuffer, x0, y0, x1, y1, color)
#define DRAW_CIRCLE(backbuffer, cx, cy, r, borderThickness, borderColor) Win32_CircleBresenhamsAlgorithm(backbuffer, cx, cy, r, borderThickness, borderColor)
#define DRAW_ELLIPSE(backbuffer, cx, cy, a, b, color) Win32_EllipseSecondOrderDifferentialAlgorithm(backbuffer, cx, cy, a, b, color)
#define FLOOD_FILL(backbuffer, x, y, oldColor, newColor) Win32_FloodFillIterativeBFS(backbuffer, x, y, oldColor, newColor)

void Win32_DebugPrint(const char* fmt, ...)
{
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    OutputDebugStringA(buf);
}

LRESULT CALLBACK Win32_MainWindowProcedure(HWND windowHandle, UINT messageCode, WPARAM wParam, LPARAM lParam);

typedef LRESULT(*Win32_WindowProcedure)(HWND, UINT, WPARAM, LPARAM);

typedef struct
{
    UINT32 *memory;
    int screenWidth;
    int screenHeight;
    BITMAPINFO bitmapInfo;
} Win32_Backbuffer;

static ATOM Win32_RegisterWindowClass(HINSTANCE programInstance, const wchar_t *windowClassName, UINT windowClassStyle, Win32_WindowProcedure windowProcedure)
{
    WNDCLASS windowClass = {0};
    windowClass.style = windowClassStyle;
    windowClass.lpfnWndProc = windowProcedure;
    windowClass.hInstance = programInstance;
    windowClass.hCursor = LoadCursor(NULL, IDC_ARROW);
    windowClass.lpszClassName = windowClassName;

    SetProcessDPIAware();
    return RegisterClass(&windowClass);
}

static void Win32_ShowLastError(const wchar_t *title, const wchar_t *message)
{
    DWORD errorCode = GetLastError();

    wchar_t *systemMessage = NULL;
    FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL, errorCode, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPWSTR)&systemMessage, 0, NULL);

    wchar_t buffer[1024];
    swprintf(buffer, 1024, L"%ls\n\nError code: %lu\n%ls",
             message, errorCode,
             systemMessage ? systemMessage : L"(no description available)");

    MessageBoxW(0, buffer, title, MB_OK | MB_ICONERROR);

    if (systemMessage) LocalFree(systemMessage);
}

static int Win32_AllocateBackbufferMemory(Win32_Backbuffer *backbuffer, int zeroInitialize)
{
    backbuffer->screenWidth = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    backbuffer->screenHeight = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    size_t backbufferMemorySize = (size_t)backbuffer->screenWidth * backbuffer->screenHeight * sizeof(UINT32);
    backbuffer->memory = (UINT32*)VirtualAlloc(0, backbufferMemorySize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    if (!backbuffer->memory)
    {
        return 0;
    }

    if (zeroInitialize)
    {
        memset(backbuffer->memory, 0, backbufferMemorySize);
    }

    return 1;
}

static void Win32_SetBitmapInfo(Win32_Backbuffer *backbuffer, int clientWidth, int clientHeight)
{
    backbuffer->bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    backbuffer->bitmapInfo.bmiHeader.biWidth = clientWidth;
    backbuffer->bitmapInfo.bmiHeader.biHeight = -clientHeight; // top-down bitmap
    backbuffer->bitmapInfo.bmiHeader.biPlanes = 1;
    backbuffer->bitmapInfo.bmiHeader.biBitCount = 32;
    backbuffer->bitmapInfo.bmiHeader.biCompression = BI_RGB;
}

static HWND Win32_CreateWindow(const wchar_t *className, const wchar_t *title, DWORD style, int x, int y, 
    int clientWidth, int clientHeight, HINSTANCE programInstance, Win32_Backbuffer *backbuffer)
{
    RECT clientArea = {0, 0, clientWidth, clientHeight};
    AdjustWindowRect(&clientArea, style, FALSE);   // FALSE = nema menija

    int windowWidth  = clientArea.right - clientArea.left;
    int windowHeight = clientArea.bottom - clientArea.top;

    return CreateWindowEx(
        0, className, title, style,
        x, y, windowWidth, windowHeight,
        0, 0, programInstance, backbuffer
    );
}

static void Win32_RunMessageLoop(void)
{
    MSG message = {0};
    int isRunning = 1;
    while (isRunning)
    {
        while (PeekMessage(&message, 0, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
            {
                isRunning = 0;
                break;
            }
            TranslateMessage(&message);
            DispatchMessage(&message);
        }

        // update i render jednog frejma
        Sleep(1);
    }
}

static int Win32_ResizeBackbuffer(Win32_Backbuffer *backbuffer, int newWidth, int newHeight)
{
    if (!backbuffer->memory) return 0; // ako prozor dobije WM_SIZE poruku pre alokacije memorije backbuffer-a
    if (newWidth <= 0 || newHeight <= 0) return 0; // ako je prozor minimizovan

    if (newWidth > backbuffer->screenWidth) newWidth = backbuffer->screenWidth;
    if (newHeight > backbuffer->screenHeight) newHeight = backbuffer->screenHeight;

    backbuffer->bitmapInfo.bmiHeader.biWidth = newWidth;
    backbuffer->bitmapInfo.bmiHeader.biHeight = -newHeight; // top-down bitmap
    return 1;
}

static void Win32_ClearBackbuffer(Win32_Backbuffer *backbuffer, UINT32 color)
{
    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;
    for (int i = 0; i < clientWidth * clientHeight; i++)
        backbuffer->memory[i] = color;
}

static int Win32_LineSlopeAlgorithm(Win32_Backbuffer *backbuffer, int x0, int y0, int x1, int y1, UINT32 color)
{
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;
    
    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (x0 < 0) x0 = 0;
    else if (x0 > clientWidth - 1) x0 = clientWidth - 1;

    if (x1 < 0) x1 = 0;
    else if (x1 > clientWidth - 1) x1 = clientWidth - 1;

    if (y0 < 0) y0 = 0;
    else if (y0 > clientHeight - 1) y0 = clientHeight - 1;
    
    if (y1 < 0) y1 = 0;
    else if (y1 > clientHeight - 1) y1 = clientHeight - 1;

    // pomeraj po x i y osi
    float dx = x1 - x0;
    float dy = y1 - y0;
    // ako nema pomeranja ni po x ni po y osi
    // kada je x0 == x1 i y0 == y1
    if (dx == 0 && dy == 0) return 0;

    // ako je veci pomeraj po x-osi (ili je jednak pomeraju po y-osi pa je sve jedno)
    // onda iteriramo po njoj da bi bolje iscrtali liniju
    if (fabsf(dx) >= fabsf(dy))
    {
        // iteracija po x-osi
        // y(x)
        // y = kx + n
        // k = dy/dx
        // n = y - kx
        if (x0 > x1)
        {
            int temp = x0;
            x0 = x1;
            x1 = temp;

            temp = y0;
            y0 = y1;
            y1 = temp;
        }

        float k = dy / dx;
        float n = y0 - k * x0;
        for (int x = x0; x <= x1; x++)
        {
            float y = k * x + n;
            pixels[x + (int)(y + 0.5f) * clientWidth] = color;
        }
    }
    // ako je veci pomeraj po y-osi onda iteriramo po njoj
    // da bi bolje iscrtali liniju
    else
    {
        // iteracija po y-osi
        // x(y)
        // x = ky + n
        // k = dx/dy
        // n = x - ky
        if (y0 > y1)
        {
            int temp = x0;
            x0 = x1;
            x1 = temp;

            temp = y0;
            y0 = y1;
            y1 = temp;
        }
        float k = dx / dy;
        float n = x0 - k * y0;
        for (int y = y0; y <= y1; y++)
        {
            float x = k * y + n;
            pixels[(int)(x + 0.5f) + y * clientWidth] = color;
        }
    }

    return 1;
}

// Eksplicitni oblik jednacine prave: y = k*x + n ili y = m*x + b,
// k ili m = tg(alfa) - koeficijent pravca (nagib prave), sto je k vece to je veci nagib prave
// n ili b - odsecak prave na y-osi (u kojoj tacki prava preseca y-osu)
static int Win32_LineIncrementalAlgorithm(Win32_Backbuffer *backbuffer, int x0, int y0, int x1, int y1, UINT32 color)
{
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (x0 < 0) x0 = 0;
    else if (x0 > clientWidth - 1) x0 = clientWidth - 1;

    if (x1 < 0) x1 = 0;
    else if (x1 > clientWidth - 1) x1 = clientWidth - 1;

    if (y0 < 0) y0 = 0;
    else if (y0 > clientHeight - 1) y0 = clientHeight - 1;
    
    if (y1 < 0) y1 = 0;
    else if (y1 > clientHeight - 1) y1 = clientHeight - 1;

    // koliku razdaljinu prelazimo po x i po y osi
    float dx = x1 - x0;
    float dy = y1 - y0;
    if (dx == 0 && dy == 0) return 0; 

    // fabsf se radi ovde a ne iznad kada se racuna dx i dy da bi
    // mogli da koristimo dy i dx onako kako su izracunati u izrazu za k
    // tj. da ne bi ponovo racunali (y1 - y0) i (x1 - x0)
    if (fabsf(dx) >= fabsf(dy))
    {
        if (x0 > x1)
        {
            int temp = x0;
            x0 = x1;
            x1 = temp;

            temp = y0;
            y0 = y1;
            y1 = temp;
        }

        float k = dy / dx;
        float y = y0;
        for (int x = x0; x <= x1; x++)
        {
            pixels[x + (int)(y + 0.5f) * clientWidth] = color;
            y += k;
        }
    }
    else
    {
        if (y0 > y1)
        {
            int temp = x0;
            x0 = x1;
            x1 = temp;

            temp = y0;
            y0 = y1;
            y1 = temp;
        }

        float k = dx / dy;
        float x = x0;
        for (int y = y0; y <= y1; y++)
        {
            pixels[(int)(x + 0.5f) + y * clientWidth] = color;
            x += k;
        }
    }

    return 1;
}

static int Win32_LineBresenhamsAlgorithm(Win32_Backbuffer *backbuffer, int x0, int y0, int x1, int y1, UINT32 color)
{
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (x0 < 0) x0 = 0;
    else if (x0 > clientWidth - 1) x0 = clientWidth - 1;

    if (x1 < 0) x1 = 0;
    else if (x1 > clientWidth - 1) x1 = clientWidth - 1;

    if (y0 < 0) y0 = 0;
    else if (y0 > clientHeight - 1) y0 = clientHeight - 1;
    
    if (y1 < 0) y1 = 0;
    else if (y1 > clientHeight - 1) y1 = clientHeight - 1;

    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    if (dx == 0 && dy == 0) return 0;

    if (dx >= dy)
    {
        if (x0 > x1)
        {
            int temp = x0;
            x0 = x1;
            x1 = temp;

            temp = y0;
            y0 = y1;
            y1 = temp;
        }

        int yStep = (y1 > y0) ? 1 : -1;
        int d = 2 * dy - dx;
        int y = y0;
        for (int x = x0; x <= x1; x++)
        {
            pixels[x + y * clientWidth] = color;
            if (d < 0) d += 2 * dy;
            else
            {
                y += yStep;
                d += 2*(dy - dx);
            }
        }
    }
    else
    {
        if (y0 > y1)
        {
            int temp = x0;
            x0 = x1;
            x1 = temp;

            temp = y0;
            y0 = y1;
            y1 = temp;
        }

        int xStep = (x1 > x0) ? 1 : -1;
        int d = 2*dx - dy;
        int x = x0;
        for (int y = y0; y <= y1; y++)
        {
            pixels[x + y * clientWidth] = color;
            if (d < 0) d += 2 * dx;
            else
            {
                x += xStep;
                d += 2*(dx - dy);
            }
        }
    }

    return 1;
}

static int Win32_CircleTrigonometryAlgorithm(Win32_Backbuffer *backbuffer, int cx, int cy, int r, UINT32 color)
{
    if (r <= 0) return 0;
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;
    
    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;
    
    if (cx < 0) cx = 0;
    else if (cx > clientWidth - 1) cx = clientWidth - 1;
    
    if (cy < 0) cy = 0;
    else if (cy > clientHeight - 1) cy = clientHeight - 1;

    float pi2 = 2 * M_PI;
    // probano je 7 * r i daje najbolje rezultate za iscrtavanje kruznice
    // sto je veci poluprecnik to korak treba da bude manji
    float step = pi2 / (7 * r);
    for (float alpha = 0.0f; alpha < pi2; alpha += step)
    {
        int x = (int)(r * cosf(alpha) + 0.5f);
        int y = (int)(r * sinf(alpha) + 0.5f);
        pixels[(cx + x) + (cy + y) * clientWidth] = color;
    }

    return 1;
}

static int Win32_CircleTrigonometrySimetricAlgorithm(Win32_Backbuffer *backbuffer, int cx, int cy, int r, UINT32 color)
{
    if (r <= 0) return 0;
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (cx < 0) cx = 0;
    else if (cx > clientWidth - 1) cx = clientWidth - 1;
    
    if (cy < 0) cy = 0;
    else if (cy > clientHeight - 1) cy = clientHeight - 1;

    float pi2 = 2 * M_PI;
    float step = pi2 / (7 * r);
    for (float alpha = 0.0f; alpha < M_PI_4; alpha += step)
    {
        int x = (int)(r * cosf(alpha) + 0.5f);
        int y = (int)(r * sinf(alpha) + 0.5f);

        pixels[(cx + x) + (cy + y) * clientWidth] = color;
        pixels[(cx + y) + (cy + x) * clientWidth] = color;
        pixels[(cx - y) + (cy + x) * clientWidth] = color;
        pixels[(cx - x) + (cy + y) * clientWidth] = color;
        pixels[(cx - x) + (cy - y) * clientWidth] = color;
        pixels[(cx - y) + (cy - x) * clientWidth] = color;
        pixels[(cx + y) + (cy - x) * clientWidth] = color;
        pixels[(cx + x) + (cy - y) * clientWidth] = color;
    }

    return 1;
}

static int Win32_CirclePolynomialAlgorithm(Win32_Backbuffer *backbuffer, int cx, int cy, int r, int borderThickness, UINT32 color)
{
    if (r <= 0) return 0;
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (cx < 0) cx = 0;
    else if (cx > clientWidth - 1) cx = clientWidth - 1;
    
    if (cy < 0) cy = 0;
    else if (cy > clientHeight - 1) cy = clientHeight - 1;

    if (borderThickness <= 0) borderThickness = 1;

    // int xEnd = (int)(r / sqrt(2) + 0.5);
    // for (int x = 0; x <= xEnd; x++)
    // {
    //     int y = sqrt(r * r - x * x) + 0.5;
    //     pixels[(cx + x) + (cy + y) * clientWidth] = color;
    //     pixels[(cx + y) + (cy + x) * clientWidth] = color;
    //     pixels[(cx - y) + (cy + x) * clientWidth] = color;
    //     pixels[(cx - x) + (cy + y) * clientWidth] = color;
    //     pixels[(cx - x) + (cy - y) * clientWidth] = color;
    //     pixels[(cx - y) + (cy - x) * clientWidth] = color;
    //     pixels[(cx + y) + (cy - x) * clientWidth] = color;
    //     pixels[(cx + x) + (cy - y) * clientWidth] = color;
    // }

    // for (int i = 0; i < borderThickness; i++)
    // {
        int x = 0;
        int y = sqrtf(r * r - x * x) + 0.5f;
        while (x <= y)
        {
            pixels[(cx + x) + (cy + y) * clientWidth] = color;
            pixels[(cx + y) + (cy + x) * clientWidth] = color;
            pixels[(cx - y) + (cy + x) * clientWidth] = color;
            pixels[(cx - x) + (cy + y) * clientWidth] = color;
            pixels[(cx - x) + (cy - y) * clientWidth] = color;
            pixels[(cx - y) + (cy - x) * clientWidth] = color;
            pixels[(cx + y) + (cy - x) * clientWidth] = color;
            pixels[(cx + x) + (cy - y) * clientWidth] = color;
            x++;
            y = sqrtf(r * r - x * x) + 0.5f;
        }
        // r--;
    // }

    return 1;
}

static int Win32_CircleBresenhamsAlgorithm(Win32_Backbuffer *backbuffer, int cx, int cy, int r, int borderThickness, UINT32 borderColor)
{
    if (r <= 0) return 0;
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (cx < 0) cx = 0;
    else if (cx > clientWidth - 1) cx = clientWidth - 1;
    
    if (cy < 0) cy = 0;
    else if (cy > clientHeight - 1) cy = clientHeight - 1;

    if (borderThickness <= 0) borderThickness = 1;
    if (borderThickness > r) borderThickness = r;

    for (int i = 0; i < borderThickness; i++)
    {
        int x = r, y = 0;
        int d = 3 - 2 * r;
        while (x >= y)
        {
            pixels[(cx + x) + (cy + y) * clientWidth] = borderColor;
            pixels[(cx + y) + (cy + x) * clientWidth] = borderColor;
            pixels[(cx - y) + (cy + x) * clientWidth] = borderColor;
            pixels[(cx - x) + (cy + y) * clientWidth] = borderColor;
            pixels[(cx - x) + (cy - y) * clientWidth] = borderColor;
            pixels[(cx - y) + (cy - x) * clientWidth] = borderColor;
            pixels[(cx + y) + (cy - x) * clientWidth] = borderColor;
            pixels[(cx + x) + (cy - y) * clientWidth] = borderColor;

            if (i < borderThickness - 1)
            {
                int xOffset = x - 1;
                pixels[(cx + xOffset) + (cy + y) * clientWidth] = borderColor;
                pixels[(cx + y) + (cy + xOffset) * clientWidth] = borderColor;
                pixels[(cx - y) + (cy + xOffset) * clientWidth] = borderColor;
                pixels[(cx - xOffset) + (cy + y) * clientWidth] = borderColor;
                pixels[(cx - xOffset) + (cy - y) * clientWidth] = borderColor;
                pixels[(cx - y) + (cy - xOffset) * clientWidth] = borderColor;
                pixels[(cx + y) + (cy - xOffset) * clientWidth] = borderColor;
                pixels[(cx + xOffset) + (cy - y) * clientWidth] = borderColor;
            }

            if (d < 0) d += 4 * y + 6;
            else
            {
                d += 4 * (y - x) + 10;
                x--;
            }
            y++;
        }
        r--;
    }

    if (r == 0) pixels[cx + cy * clientWidth] = borderColor;

    return 1;
}

static int Win32_EllipseTrigonometryAlgorithm(Win32_Backbuffer *backbuffer, int cx, int cy, int a, int b, UINT32 color)
{
    if (a <= 0 || b <= 0) return 0;
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (cx < 0) cx = 0;
    else if (cx > clientWidth - 1) cx = clientWidth - 1;
    
    if (cy < 0) cy = 0;
    else if (cy > clientHeight - 1) cy = clientHeight - 1;

    float pi2 = M_PI * 2;
    float step = pi2 / (7 * max(a, b));
    for (float alpha = 0.0f; alpha <= pi2; alpha += step)
    {
        int x = (int)(a * cos(alpha) + 0.5f);
        int y = (int)(b * sin(alpha) + 0.5f);
        pixels[(cx + x) + (cy + y) * clientWidth] = color;
    }

    return 1;
}

static int Win32_EllipseTrigonometrySimetricAlgorithm(Win32_Backbuffer *backbuffer, int cx, int cy, int a, int b, UINT32 color)
{
    if (a <= 0 || b <= 0) return 0;
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (cx < 0) cx = 0;
    else if (cx > clientWidth - 1) cx = clientWidth - 1;
    
    if (cy < 0) cy = 0;
    else if (cy > clientHeight - 1) cy = clientHeight - 1;

    float pi2 = M_PI * 2;
    float step = pi2 / (7 * max(a, b));
    for (float alpha = 0.0f; alpha <= M_PI_2; alpha += step)
    {
        int x = (int)(a * cos(alpha) + 0.5f);
        int y = (int)(b * sin(alpha) + 0.5f);
        pixels[(cx + x) + (cy + y) * clientWidth] = color;
        pixels[(cx - x) + (cy + y) * clientWidth] = color;
        pixels[(cx - x) + (cy - y) * clientWidth] = color;
        pixels[(cx + x) + (cy - y) * clientWidth] = color;
    }

    return 1;
}

static int Win32_EllipsePolynomialAlgorithm(Win32_Backbuffer *backbuffer, int cx, int cy, int a, int b, UINT32 color)
{
    if (a <= 0 || b <= 0) return 0;
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (cx < 0) cx = 0;
    else if (cx > clientWidth - 1) cx = clientWidth - 1;
    
    if (cy < 0) cy = 0;
    else if (cy > clientHeight - 1) cy = clientHeight - 1;

    float a2 = a * a;
    float b2 = b * b;
    // sluzi za odredjivanje tacke u kojoj tangenta elipse ima nagib -1 (45 stepeni)
    float d = sqrtf(a2 + b2);

    // od vrha do tacke xLimit kriva je polozena pa za 1 piksel po x-osi y se promeni najvise za 1 piksel
    int xLimit = a2 / d + 0.5f;
    for (int x = 0; x <= xLimit; x++)
    {
        int y = (int)(b * sqrtf(1.0f - (x * (float)x) / a2) + 0.5f);
        pixels[(cx + x) + (cy + y) * clientWidth] = color;
        pixels[(cx - x) + (cy + y) * clientWidth] = color;
        pixels[(cx - x) + (cy - y) * clientWidth] = color;
        pixels[(cx + x) + (cy - y) * clientWidth] = color;
    }

    // od tacke xLimit do tacke yLimit (bok elipse) kriva je strma pa bi iteriranje po x-osi ostavilo praznine
    // zato postoji druga petlja u kojoj iteriramo po y-osi
    int yLimit = b2 / d + 0.5f;
    for (int y = 0; y <= yLimit; y++)
    {
        int x = (int)(a * sqrtf(1.0f - (y * (float)y) / b2) + 0.5f);
        pixels[(cx + x) + (cy + y) * clientWidth] = color;
        pixels[(cx - x) + (cy + y) * clientWidth] = color;
        pixels[(cx - x) + (cy - y) * clientWidth] = color;
        pixels[(cx + x) + (cy - y) * clientWidth] = color;
    }

    return 1;
}

static int Win32_EllipseBresenhamsAlgorithm(Win32_Backbuffer *backbuffer, int cx, int cy, int a, int b, UINT32 color)
{
    if (a <= 0 || b <= 0) return 0;
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (cx < 0) cx = 0;
    else if (cx > clientWidth - 1) cx = clientWidth - 1;
    
    if (cy < 0) cy = 0;
    else if (cy > clientHeight - 1) cy = clientHeight - 1;

    int x = 0, y = b;
    int a2 = a * a, b2 = b * b;
    pixels[(cx + x) + (cy + y) * clientWidth] = color;
    pixels[(cx - x) + (cy + y) * clientWidth] = color;
    pixels[(cx - x) + (cy - y) * clientWidth] = color;
    pixels[(cx + x) + (cy - y) * clientWidth] = color;
    
    int s = a2 * (1 - 2 * b) + 2 * b2;
    int t = b2 - 2 * a2 * (2 * b - 1);
    while (y > 0)
    {
        if (s < 0)
        {
            s += 2 * b2 * (2 * x + 3);
            t += 4 * b2 * (x + 1);
            x++;
        }
        else if (t < 0)
        {
            s += 2 * b2 * (2 * x + 3) - 4 * a2 * (y - 1);
            t += 4 * b2 * (x + 1) - 2 * a2 * (2 * y - 3);
            x++;
            y--;
        }
        else
        {
            s -= 4 * a2 * (y - 1);
            t -= 2 * a2 * (2 * y - 3);
            y--;
        }

        pixels[(cx + x) + (cy + y) * clientWidth] = color;
        pixels[(cx - x) + (cy + y) * clientWidth] = color;
        pixels[(cx - x) + (cy - y) * clientWidth] = color;
        pixels[(cx + x) + (cy - y) * clientWidth] = color;
    }

    return 1;
}

static int Win32_EllipseFirstOrderDifferentialAlgorithm(Win32_Backbuffer *backbuffer, int cx, int cy, int a, int b, UINT32 color)
{
    if (a <= 0 || b <= 0) return 0;
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (cx < 0) cx = 0;
    else if (cx > clientWidth - 1) cx = clientWidth - 1;
    
    if (cy < 0) cy = 0;
    else if (cy > clientHeight - 1) cy = clientHeight - 1;

    // ugao fi raste za 1 stepen po iteraciji -> 90 koraka po kvadrantu
    float dPhi = M_PI / 180.0f;
    float ba = dPhi * b / a;
    float ab = dPhi * a / b;

    float x0 = (float)a, y0 = 0.0f;
    for (int i = 0; i < 90; i++)
    {
        float x1 = x0 - ab * y0;
        float y1 = y0 + ba * x0;
        DRAW_LINE(backbuffer, cx + x0, cy + y0, cx + x1, cy + y1, color);
        DRAW_LINE(backbuffer, cx - x0, cy + y0, cx - x1, cy + y1, color);
        DRAW_LINE(backbuffer, cx + x0, cy - y0, cx + x1, cy - y1, color);
        DRAW_LINE(backbuffer, cx - x0, cy - y0, cx - x1, cy - y1, color);
        
        x0 = x1;
        y0 = y1;
    }

    // DRAW_LINE(backbuffer, cx + x0, cy + y0, cx, cy + b, color);
    // DRAW_LINE(backbuffer, cx - x0, cy + y0, cx, cy + b, color);
    // DRAW_LINE(backbuffer, cx + x0, cy - y0, cx, cy - b, color);
    // DRAW_LINE(backbuffer, cx - x0, cy - y0, cx, cy - b, color);

    return 1;
}

static int Win32_EllipseSecondOrderDifferentialAlgorithm(Win32_Backbuffer *backbuffer, int cx, int cy, int a, int b, UINT32 color)
{
    if (a <= 0 || b <= 0) return 0;
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (cx < 0) cx = 0;
    else if (cx > clientWidth - 1) cx = clientWidth - 1;
    
    if (cy < 0) cy = 0;
    else if (cy > clientHeight - 1) cy = clientHeight - 1;

    float dPhi = M_PI / 180.0f;
    float x0 = a, y0 = 0.0f;
    // za prvu vrednost koristimo parametarsku jednacinu elipse
    float x1 = a * cosf(dPhi);
    float y1 = b * sinf(dPhi);
    dPhi = 2 - dPhi * dPhi;
    for (int i = 0; i < 90; i++)
    {
        DRAW_LINE(backbuffer, cx + x0, cy + y0, cx + x1, cy + y1, color);
        DRAW_LINE(backbuffer, cx - x0, cy + y0, cx - x1, cy + y1, color);
        DRAW_LINE(backbuffer, cx + x0, cy - y0, cx + x1, cy - y1, color);
        DRAW_LINE(backbuffer, cx - x0, cy - y0, cx - x1, cy - y1, color);
        float x2 = dPhi * x1 - x0;
        float y2 = dPhi * y1 - y0;
        x0 = x1;
        y0 = y1;
        x1 = x2;
        y1 = y2;
    }

    return 1;
}

typedef struct
{
    int x, y;
} Win32_PixelPosition;

static int Win32_FloodFillIterativeBFS(Win32_Backbuffer *backbuffer, int x, int y, UINT32 oldColor, UINT32 newColor)
{
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (x < 0 || x > clientWidth - 1) return 0;
    if (y < 0 || y > clientHeight - 1) return 0;
    if (oldColor == newColor || pixels[x + y * clientWidth] == newColor) return 0;

    size_t queueCapacity = (size_t)clientWidth * clientHeight;
    Win32_PixelPosition *queue = VirtualAlloc(0, queueCapacity * sizeof(Win32_PixelPosition), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!queue) return 0;

    size_t head = 0, tail = 0;
    pixels[x + y * clientWidth] = newColor;
    queue[tail++] = (Win32_PixelPosition) { .x = x, .y = y };

    const int dx[4] = { 1, -1, 0, 0 };
    const int dy[4] = { 0, 0, 1, -1 };
    while (head < tail)
    {
        Win32_PixelPosition pixelPosition = queue[head++];
        for (int i = 0; i < 4; i++)
        {
            int newX = pixelPosition.x + dx[i];
            int newY = pixelPosition.y + dy[i];
            if (newX < 0 || newX > clientWidth - 1 || newY < 0 || newY > clientHeight - 1
                || pixels[newX + newY * clientWidth] != oldColor)
            {
                continue;
            }

            pixels[newX + newY * clientWidth] = newColor;
            queue[tail++] = (Win32_PixelPosition) { .x = newX, .y = newY };
        }
    }

    VirtualFree(queue, 0, MEM_RELEASE);
    return 1;
}

static int Win32_FloodFillRecursiveCall(Win32_Backbuffer *backbuffer, int x, int y, UINT32 oldColor, UINT32 newColor)
{
    if (x < 0 || x > backbuffer->bitmapInfo.bmiHeader.biWidth - 1) return 0;
    if (y < 0 || y > -backbuffer->bitmapInfo.bmiHeader.biHeight - 1) return 0;
    if (oldColor == newColor || backbuffer->memory[x + y * backbuffer->bitmapInfo.bmiHeader.biWidth] != oldColor) return 0;

    backbuffer->memory[x + y * backbuffer->bitmapInfo.bmiHeader.biWidth] = newColor;
    Win32_FloodFillRecursiveCall(backbuffer, x + 1, y, oldColor, newColor);
    Win32_FloodFillRecursiveCall(backbuffer, x - 1, y, oldColor, newColor);
    Win32_FloodFillRecursiveCall(backbuffer, x, y + 1, oldColor, newColor);
    Win32_FloodFillRecursiveCall(backbuffer, x, y - 1, oldColor, newColor);
    return 1;
}

static int Win32_FloodFillRecursiveDFS(Win32_Backbuffer *backbuffer, int x, int y, UINT32 oldColor, UINT32 newColor)
{
    if (backbuffer == NULL || backbuffer->memory == NULL) return 0;
    Win32_FloodFillRecursiveCall(backbuffer, x, y, oldColor, newColor);
    return 1;
}

static int Win32_RectangleXY(Win32_Backbuffer *backbuffer, int x0, int y0, int x1, int y1, int borderThickness, UINT32 borderColor)
{
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    x0 = abs(x0);
    y0 = abs(y0);
    x1 = abs(x1);
    y1 = abs(y1);

    if (x0 > x1)
    {
        int temp = x0;
        x0 = x1;
        x1 = temp;
    }

    if (y0 > y1)
    {
        int temp = y0;
        y0 = y1;
        y1 = temp;
    }

    if (borderThickness <= 0) borderThickness = 1;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (x1 > clientWidth - 1) x1 = clientWidth - 1;
    if (y1 > clientHeight - 1) y1 = clientHeight - 1;

    // drawing rectangle border clockwise
    for (int i = 0; i < borderThickness; i++)
    {
        for (int x = x0; x <= x1; x++)
        {
            pixels[x + (y0 + i) * clientWidth] = borderColor;
        }

        for (int y = y0; y <= y1; y++)
        {
            pixels[(x1 - i) + y * clientWidth] = borderColor;
        }

        for (int x = x1; x >= x0; x--)
        {
            pixels[x + (y1 - i) * clientWidth] = borderColor;
        }

        for (int y = y1; y >= y0; y--)
        {
            pixels[(x0 + i) + y * clientWidth] = borderColor;
        }
    }

    return 1;
}

static int Win32_FillRectangleXY(Win32_Backbuffer *backbuffer, int x0, int y0, int x1, int y1, int borderThickness, UINT32 borderColor, UINT32 fillColor)
{
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    x0 = abs(x0);
    y0 = abs(y0);
    x1 = abs(x1);
    y1 = abs(y1);

    if (x0 > x1)
    {
        int temp = x0;
        x0 = x1;
        x1 = temp;
    }

    if (y0 > y1)
    {
        int temp = y0;
        y0 = y1;
        y1 = temp;
    }

    if (borderThickness < 0) borderThickness = 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (x1 > clientWidth - 1) x1 = clientWidth - 1;
    if (y1 > clientHeight - 1) y1 = clientHeight - 1;

    // drawing rectangle border clockwise
    for (int i = 0; i < borderThickness; i++)
    {
        for (int x = x0; x <= x1; x++)
        {
            pixels[x + (y0 + i) * clientWidth] = borderColor;
        }

        for (int y = y0; y <= y1; y++)
        {
            pixels[(x1 - i) + y * clientWidth] = borderColor;
        }

        for (int x = x1; x >= x0; x--)
        {
            pixels[x + (y1 - i) * clientWidth] = borderColor;
        }

        for (int y = y1; y >= y0; y--)
        {
            pixels[(x0 + i) + y * clientWidth] = borderColor;
        }
    }

    // filling rectangle
    int fillWidth = x1 - borderThickness;
    int fillHeight = y1 - borderThickness;
    for (int y = y0 + borderThickness; y <= fillHeight; y++)
    {
        for (int x = x0 + borderThickness; x <= fillWidth; x++)
        {
            pixels[x + y * clientWidth] = fillColor;
        }
    }

    return 1;
}

static int Win32_RectangleWH(Win32_Backbuffer *backbuffer, int x0, int y0, int width, int height, int borderThickness, UINT32 borderColor)
{
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    x0 = abs(x0);
    y0 = abs(y0);
    width = abs(width);
    height = abs(height);

    if (borderThickness <= 0) borderThickness = 1;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (x0 > clientWidth - 1) x0 = clientWidth - 1;
    if (y0 > clientHeight - 1) y0 = clientHeight - 1;
    
    int result = x0 + width - clientWidth + 1;
    if (result > 0) width -= result;
    
    result = y0 + height - clientHeight + 1;
    if (result > 0) height -= result;

    for (int i = 0; i < borderThickness; i++)
    {
        int limitX = x0 + width;
        for (int x = x0; x <= limitX; x++)
        {
            pixels[x + (y0 + i) * clientWidth] = borderColor;
        }

        int limitY = y0 + height;
        for (int y = y0; y <= limitY; y++)
        {
            pixels[(limitX - i) + y * clientWidth] = borderColor;
        }

        for (int x = limitX; x >= x0; x--)
        {
            pixels[x + (limitY - i) * clientWidth] = borderColor;
        }

        for (int y = limitY; y >= y0; y--)
        {
            pixels[(x0 + i) + y * clientWidth] = borderColor;
        }
    }

    return 1;
}

static int Win32_FillRectangleWH(Win32_Backbuffer *backbuffer, int x0, int y0, int width, int height, int borderThickness, UINT32 borderColor, UINT32 fillColor)
{
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    x0 = abs(x0);
    y0 = abs(y0);
    width = abs(width);
    height = abs(height);

    if (borderThickness < 0) borderThickness = 0;

    int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
    int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;

    if (x0 > clientWidth - 1) x0 = clientWidth - 1;
    if (y0 > clientHeight - 1) y0 = clientHeight - 1;
    
    int result = x0 + width - clientWidth + 1;
    if (result > 0) width -= result;
    
    result = y0 + height - clientHeight + 1;
    if (result > 0) height -= result;

    int limitX = x0 + width;
    int limitY = y0 + height;
    for (int i = 0; i < borderThickness; i++)
    {
        for (int x = x0; x <= limitX; x++)
        {
            pixels[x + (y0 + i) * clientWidth] = borderColor;
        }

        for (int y = y0; y <= limitY; y++)
        {
            pixels[(limitX - i) + y * clientWidth] = borderColor;
        }

        for (int x = limitX; x >= x0; x--)
        {
            pixels[x + (limitY - i) * clientWidth] = borderColor;
        }

        for (int y = limitY; y >= y0; y--)
        {
            pixels[(x0 + i) + y * clientWidth] = borderColor;
        }
    }

    // filling rectangle
    int fillWidth = limitX - borderThickness;
    int fillHeight = limitY - borderThickness;
    for (int y = y0 + borderThickness; y <= fillHeight; y++)
    {
        for (int x = x0 + borderThickness; x <= fillWidth; x++)
        {
            pixels[x + y * clientWidth] = fillColor;
        }
    }

    return 1;
}

static void Win32_BlitToScreen(HDC deviceContext, int destinationX, int destinationY, int destinationWidth, int destinationHeight, 
    int sourceX, int sourceY, int sourceWidth, int sourceHeight, Win32_Backbuffer *backbuffer)
{
    StretchDIBits(deviceContext,
                destinationX, destinationY, destinationWidth, destinationHeight,
                sourceX, sourceY, sourceWidth, sourceHeight,
                backbuffer->memory, &backbuffer->bitmapInfo,
                DIB_RGB_COLORS, SRCCOPY);
}

int WINAPI WinMain(HINSTANCE programInstance, HINSTANCE previousInstance, PSTR commandLineArguments, int showCommand)
{
    const wchar_t mainWindowClassName[] = L"MainWindowClass";
    UINT windowClassStyle = CS_HREDRAW | CS_VREDRAW;
    int result = Win32_RegisterWindowClass(programInstance, mainWindowClassName, windowClassStyle, Win32_MainWindowProcedure);
    if (result == 0)
    {
        Win32_ShowLastError(L"Error", L"Failed to register window class");
        return 1;
    }

    Win32_Backbuffer backbuffer = {0};
    result = Win32_AllocateBackbufferMemory(&backbuffer, 1);
    if (result == 0)
    {
        Win32_ShowLastError(L"Error", L"Failed to allocate backbuffer memory");
        return 1;
    }

    int clientWidth = 800;
    int clientHeight = 600;

    Win32_SetBitmapInfo(&backbuffer, clientWidth, clientHeight);

    DWORD windowStyle = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
    HWND mainWindow = Win32_CreateWindow(mainWindowClassName, L"Main window", windowStyle, 
        CW_USEDEFAULT, CW_USEDEFAULT, clientWidth, clientHeight, programInstance, &backbuffer);
    if (mainWindow == 0)
    {
        Win32_ShowLastError(L"Error", L"Failed to create a window");
        return 1;
    }
    // for (size_t i = 0; i < backbuffer.memory_size; i += bytes_per_pixel)
    // {
    //     backbuffer.memory[i]     = 255; // B
    //     backbuffer.memory[i + 1] = 0;   // G
    //     backbuffer.memory[i + 2] = 0;   // R
    //     backbuffer.memory[i + 3] = 0;   // A
    // }

    Win32_RunMessageLoop();

    return 0;
}

LRESULT CALLBACK Win32_MainWindowProcedure(HWND windowHandle, UINT messageCode, WPARAM wParam, LPARAM lParam)
{
    Win32_Backbuffer *backbuffer = 0;
    if (messageCode == WM_NCCREATE)
    {
        CREATESTRUCT *createStruct = (CREATESTRUCT*)lParam;
        backbuffer = (Win32_Backbuffer*)createStruct->lpCreateParams;
        SetWindowLongPtr(windowHandle, GWLP_USERDATA, (LONG_PTR)backbuffer);
    }
    else
    {
        backbuffer = (Win32_Backbuffer*)GetWindowLongPtr(windowHandle, GWLP_USERDATA);
    }

    switch (messageCode)
    {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        case WM_SIZE:
        {
            int newWidth = LOWORD(lParam);
            int newHeight = HIWORD(lParam);
            int result = Win32_ResizeBackbuffer(backbuffer, newWidth, newHeight);
            // ako je result = 0 onda backbuffer nije resize-ovan
            if (result == 0) return 0;
            Win32_ClearBackbuffer(backbuffer, 0x00000000);
        }
        
        return 0;
        
        case WM_PAINT:
        {
            PAINTSTRUCT paintStruct;
            HDC deviceContext = BeginPaint(windowHandle, &paintStruct);

            int clientWidth = backbuffer->bitmapInfo.bmiHeader.biWidth;
            int clientHeight = -backbuffer->bitmapInfo.bmiHeader.biHeight;
            if (backbuffer->memory && clientWidth > 0)
            {
                Win32_ClearBackbuffer(backbuffer, 0x00000000);
                // levo
                // DRAW_LINE(backbuffer, 400, 300, 800, 300, 0x00FFFFFF);
                // desno
                // DRAW_LINE(backbuffer, 400, 300, 0, 300, 0x00FFFFFF);
                // gore
                // DRAW_LINE(backbuffer, 400, 300, 400, 0, 0x00FFFFFF);
                // dole
                // DRAW_LINE(backbuffer, 400, 300, 400, 600, 0x00FFFFFF);
                // gore levo
                // DRAW_LINE(backbuffer, 400, 300, 0, 0, 0x00FFFFFF);
                // gore desno
                // DRAW_LINE(backbuffer, 400, 300, 800, 0, 0x00FFFFFF);
                // dole levo
                // DRAW_LINE(backbuffer, 400, 300, 0, 600, 0x00FFFFFF);
                // dole desno
                // DRAW_LINE(backbuffer, 400, 300, 800, 600, 0x00FFFFFF);

                DRAW_CIRCLE(backbuffer, 400, 300, 100, 10, 0x00FF6578);
                // DRAW_ELLIPSE(backbuffer, 400, 300, 200, 100, 0x00FF6578);
                // Win32_RectangleWH(backbuffer, 100, 100, 300, 300, 20, 0x00888765);
                // FLOOD_FILL(backbuffer, 150, 150, 0x00000000, 0x00FF0000);
                // Win32_FillRectangleWH(backbuffer, 100, 100, 200, 200, 30, 0x00878787, 0x00FF0000);

                Win32_BlitToScreen(deviceContext, 0, 0, clientWidth, clientHeight,
                0, 0, clientWidth, clientHeight, backbuffer);
            }
            
            EndPaint(windowHandle, &paintStruct);
        }
        return 0;
    }

    return DefWindowProc(windowHandle, messageCode, wParam, lParam);
}