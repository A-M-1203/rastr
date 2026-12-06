#ifndef UNICODE
#define UNICODE
#endif

#include <Windows.h>
#include <stdio.h>
#include <stdarg.h>

void DebugPrint(const char* fmt, ...)
{
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    OutputDebugStringA(buf);
}

LRESULT CALLBACK main_window_procedure(HWND window_handle, UINT message_code, WPARAM w_param, LPARAM l_param);

typedef struct
{
    char *memory;
    size_t memory_size;
    HDC device_context;
    HBITMAP bitmap_handle;
    BITMAPINFO bitmap_info;
} Backbuffer;


Backbuffer backbuffer = {0};

int WINAPI WinMain(HINSTANCE app_instance_handle, HINSTANCE prev_instance,
    PSTR cmd_line, int cmd_show)
{
    const wchar_t main_window_class_name[] = L"main_window_class";
    WNDCLASS window_class = {0};
    window_class.lpfnWndProc = main_window_procedure;
    window_class.hInstance = app_instance_handle;
    window_class.hCursor = LoadCursor(NULL, IDC_ARROW);
    window_class.lpszClassName = main_window_class_name;

    SetProcessDPIAware();
    RegisterClass(&window_class);

    int window_width = 800;
    int window_height = 600;
    HWND main_window_handle = CreateWindowEx(
        0, main_window_class_name, L"Main window", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, window_width, window_height,
        0, 0, app_instance_handle, 0
    );

    if (main_window_handle == 0)
    {
        return 1;
    }

    HMONITOR hMon = MonitorFromWindow(main_window_handle, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfo(hMon, &mi);

    const int screen_width = mi.rcMonitor.right  - mi.rcMonitor.left;   // ceo ekran (sa taskbar-om)
    const int screen_height = mi.rcMonitor.bottom - mi.rcMonitor.top;

    backbuffer.bitmap_info.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    backbuffer.bitmap_info.bmiHeader.biWidth       = screen_width;
    backbuffer.bitmap_info.bmiHeader.biHeight      = -screen_height;
    backbuffer.bitmap_info.bmiHeader.biPlanes      = 1;
    backbuffer.bitmap_info.bmiHeader.biBitCount    = 32;
    backbuffer.bitmap_info.bmiHeader.biCompression = BI_RGB;
    
    HDC main_window_device_context_handle = GetDC(main_window_handle);
    backbuffer.device_context = CreateCompatibleDC(main_window_device_context_handle);
    backbuffer.bitmap_handle = CreateCompatibleBitmap(main_window_device_context_handle, screen_width, screen_height);
    
    size_t bytes_per_pixel = 4;
    backbuffer.memory_size = screen_width * screen_height * bytes_per_pixel;
    backbuffer.memory = VirtualAlloc(0, backbuffer.memory_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    for (size_t i = 0; i < backbuffer.memory_size; i += bytes_per_pixel)
    {
        backbuffer.memory[i]     = 255; // B
        backbuffer.memory[i + 1] = 0;   // G
        backbuffer.memory[i + 2] = 0;   // R
        backbuffer.memory[i + 3] = 0;   // A
    }
    
    SetDIBits(backbuffer.device_context, backbuffer.bitmap_handle, 0, screen_height, backbuffer.memory, &backbuffer.bitmap_info, DIB_RGB_COLORS);
    SelectObject(backbuffer.device_context, backbuffer.bitmap_handle);

    MSG message = {0};
    int is_running = 1;
    while (is_running)
    {
        while (PeekMessage(&message, 0, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
            {
                is_running = 0;
                break;
            }
            TranslateMessage(&message);
            DispatchMessage(&message);
        }

        // update i render jednog frejma
        Sleep(1);
    }

    return 0;
}

LRESULT CALLBACK main_window_procedure(HWND window_handle, UINT message_code, WPARAM w_param, LPARAM l_param)
{
    switch (message_code)
    {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_PAINT:
        {
            PAINTSTRUCT paint_struct;
            HDC device_context_handle = BeginPaint(window_handle, &paint_struct);

            int dirty_client_area_width = paint_struct.rcPaint.right  - paint_struct.rcPaint.left;
            int dirty_client_area_height = paint_struct.rcPaint.bottom - paint_struct.rcPaint.top;
            int dirty_client_area_x = paint_struct.rcPaint.left;
            int dirty_client_area_y = paint_struct.rcPaint.top;
            
            BitBlt(device_context_handle, dirty_client_area_x, dirty_client_area_y, 
            dirty_client_area_width, dirty_client_area_height, backbuffer.device_context, 
            dirty_client_area_x, dirty_client_area_y, SRCCOPY);
            EndPaint(window_handle, &paint_struct);
        }
        return 0;
    }

    return DefWindowProc(window_handle, message_code, w_param, l_param);
}