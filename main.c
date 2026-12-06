#ifndef UNICODE
#define UNICODE
#endif

#include <Windows.h>
#include <stdio.h>
#include <stdarg.h>

void win32_debug_print(const char* fmt, ...)
{
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    OutputDebugStringA(buf);
}

LRESULT CALLBACK win32_main_window_procedure(HWND window_handle, UINT message_code, WPARAM w_param, LPARAM l_param);

typedef LRESULT(*win32_window_procedure)(HWND, UINT, WPARAM, LPARAM);

typedef struct
{
    UINT32 *memory;
    int screen_width;
    int screen_height;
    BITMAPINFO bitmap_info;
} Win32_Backbuffer;

static ATOM win32_register_window_class(HINSTANCE program_instance, const wchar_t *window_class_name, win32_window_procedure window_procedure)
{
    WNDCLASS window_class = {0};
    window_class.lpfnWndProc = window_procedure;
    window_class.hInstance = program_instance;
    window_class.hCursor = LoadCursor(NULL, IDC_ARROW);
    window_class.lpszClassName = window_class_name;

    SetProcessDPIAware();
    return RegisterClass(&window_class);
}

static void win32_show_last_error(const wchar_t *title, const wchar_t *message)
{
    DWORD error_code = GetLastError();   // pozovi ODMAH, pre bilo čega drugog

    wchar_t *system_message = NULL;
    FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL, error_code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPWSTR)&system_message, 0, NULL);

    wchar_t buffer[1024];
    swprintf(buffer, 1024, L"%ls\n\nError code: %lu\n%ls",
             message, error_code,
             system_message ? system_message : L"(no description available)");

    MessageBoxW(0, buffer, title, MB_OK | MB_ICONERROR);

    if (system_message) LocalFree(system_message);
}

static int win32_allocate_backbuffer_memory(Win32_Backbuffer *backbuffer, int zero_initialize)
{
    backbuffer->screen_width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    backbuffer->screen_height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    size_t backbuffer_memory_size = (size_t)backbuffer->screen_width * backbuffer->screen_height * sizeof(UINT32);
    backbuffer->memory = (UINT32*)VirtualAlloc(0, backbuffer_memory_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    if (!backbuffer->memory)
    {
        return 0;
    }

    if (zero_initialize)
    {
        memset(backbuffer->memory, 0, backbuffer_memory_size);
    }

    return 1;
}

static void win32_set_bitmap_info(Win32_Backbuffer *backbuffer, int client_width, int client_height)
{
    backbuffer->bitmap_info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    backbuffer->bitmap_info.bmiHeader.biWidth = client_width;
    backbuffer->bitmap_info.bmiHeader.biHeight = -client_height; // top-down bitmap
    backbuffer->bitmap_info.bmiHeader.biPlanes = 1;
    backbuffer->bitmap_info.bmiHeader.biBitCount = 32;
    backbuffer->bitmap_info.bmiHeader.biCompression = BI_RGB;
}

static HWND win32_create_window(const wchar_t *class_name, const wchar_t *title, DWORD style, int x, int y, 
    int client_width, int client_height, HINSTANCE program_instance, Win32_Backbuffer *backbuffer)
{
    RECT client_area = {0, 0, client_width, client_height};
    AdjustWindowRect(&client_area, style, FALSE);   // FALSE = nema menija

    int window_width  = client_area.right - client_area.left;
    int window_height = client_area.bottom - client_area.top;

    return CreateWindowEx(
        0, class_name, title, style,
        CW_USEDEFAULT, CW_USEDEFAULT, window_width, window_height,
        0, 0, program_instance, backbuffer
    );
}

static void win32_run_message_loop(void)
{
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
}

static int win32_resize_backbuffer(Win32_Backbuffer *backbuffer, int new_width, int new_height)
{
    if (!backbuffer->memory) return 0; // ako prozor dobije WM_SIZE poruku pre alokacije memorije backbuffer-a
    if (new_width <= 0 || new_height <= 0) return 0; // ako je prozor minimizovan

    if (new_width > backbuffer->screen_width) new_width = backbuffer->screen_width;
    if (new_height > backbuffer->screen_height) new_height = backbuffer->screen_height;

    backbuffer->bitmap_info.bmiHeader.biWidth = new_width;
    backbuffer->bitmap_info.bmiHeader.biHeight = -new_height; // top-down bitmap
    return 1;
}

static void win32_clear_backbuffer(Win32_Backbuffer *backbuffer, COLORREF color)
{
    size_t backbuffer_memory_size = (size_t)backbuffer->screen_width * backbuffer->screen_height * sizeof(UINT32);
    memset(backbuffer->memory, color, backbuffer_memory_size);
}

// Eksplicitni oblik jednacine prave: y = k*x + n ili y = m*x + b,
// k ili m = tg(alfa) - koeficijent pravca (nagib prave), sto je k vece to je veci nagib prave
// n ili b - odsecak prave na y-osi (u kojoj tacki prava preseca y-osu)
static int win32_render_line_dda(Win32_Backbuffer *backbuffer, int x0, int y0, int x1, int y1, COLORREF color)
{
    if (backbuffer == NULL) return 0;
    UINT32 *pixels = backbuffer->memory;
    if (pixels == NULL) return 0;

    int client_width = backbuffer->bitmap_info.bmiHeader.biWidth;
    int client_height = -backbuffer->bitmap_info.bmiHeader.biHeight;
    memset(pixels, 0, (size_t)client_width * client_height * sizeof(UINT32));

    if (x0 < 0) x0 = 0;
    else if (x0 > client_width) x0 = client_width;

    if (x1 < 0) x1 = 0;
    else if (x1 > client_width) x1 = client_width;

    if (x0 > x1)
    {
        int temp_x = x0;
        x0 = x1;
        x1 = temp_x;
    }

    if (y0 < 0) y0 = 0;
    else if (y0 > client_height) y0 = client_height;
    
    if (y1 < 0) y1 = 0;
    else if (y1 > client_height) y1 = client_height;

    if (y0 > y1)
    {
        int temp_y = y0;
        y0 = y1;
        y1 = temp_y;
    }

    int dx = x1 - x0;
    int dy = y1 - y0;
    // odredjuje da li iteriramo po x ili y osi
    // ako je dx > dy onda to znaci da je prava vise nagnuta ka x-osi
    // pa tada iteriramo po x-osi da bi bolje iscrtali liniju
    // ako je dy > dx onda to znaci da je prava vise nagnuta ka y-osi
    // pa tada iteriramo po y-osi da bi bolje iscrtali liniju
    int steps = dx > dy ? dx : dy;

    // kada su i dx i dy = 0, crta se samo jedan piksel
    if (steps == 0)
    {
        pixels[x0 + y0 * client_width] = color;
        return 1;
    }

    float x_increment = (float)dx / steps;
    float y_increment = (float)dy / steps;
    float x = (float)x0, y = (float)y0;

    for (int i = 0; i <= steps; i++)
    {
        // zaokruzivanje x i y na najblizi ceo broj
        int px = (int)(x + 0.5f);
        int py = (int)(y + 0.5f);
        pixels[px + py * client_width] = color;   // 0x00RRGGBB
        x += x_increment;
        y += y_increment;
    }

    return 1;
}

static void win32_blit_to_screen(HDC device_context, int destination_x, int destination_y, int destination_width, int destination_height, 
    int source_x, int source_y, int source_width, int source_height, Win32_Backbuffer *backbuffer)
{
    StretchDIBits(device_context,
                destination_x, destination_y, destination_width, destination_height,
                source_x, source_y, source_width, source_height,
                backbuffer->memory, &backbuffer->bitmap_info,
                DIB_RGB_COLORS, SRCCOPY);
}

int WINAPI WinMain(HINSTANCE program_instance, HINSTANCE previous_instance, PSTR command_line_arguments, int show_command)
{
    const wchar_t main_window_class_name[] = L"main_window_class";
    int result = win32_register_window_class(program_instance, main_window_class_name, win32_main_window_procedure);
    if (result == 0)
    {
        win32_show_last_error(L"Error", L"Failed to register window class");
        return 1;
    }

    Win32_Backbuffer backbuffer = {0};
    result = win32_allocate_backbuffer_memory(&backbuffer, 1);
    if (result == 0)
    {
        win32_show_last_error(L"Error", L"Failed to allocate backbuffer memory");
        return 1;
    }

    int client_width = 800;
    int client_height = 600;

    win32_set_bitmap_info(&backbuffer, client_width, client_height);

    DWORD window_style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
    HWND main_window = win32_create_window(main_window_class_name, L"Main window", window_style, 
        CW_USEDEFAULT, CW_USEDEFAULT, client_width, client_height, program_instance, &backbuffer);
    if (main_window == 0)
    {
        win32_show_last_error(L"Error", L"Failed to create a window");
        return 1;
    }
    // for (size_t i = 0; i < backbuffer.memory_size; i += bytes_per_pixel)
    // {
    //     backbuffer.memory[i]     = 255; // B
    //     backbuffer.memory[i + 1] = 0;   // G
    //     backbuffer.memory[i + 2] = 0;   // R
    //     backbuffer.memory[i + 3] = 0;   // A
    // }

    win32_run_message_loop();

    return 0;
}

LRESULT CALLBACK win32_main_window_procedure(HWND window_handle, UINT message_code, WPARAM w_param, LPARAM l_param)
{
    Win32_Backbuffer *backbuffer = 0;
    if (message_code == WM_NCCREATE)
    {
        CREATESTRUCT *create_struct = (CREATESTRUCT*)l_param;
        backbuffer = (Win32_Backbuffer*)create_struct->lpCreateParams;
        SetWindowLongPtr(window_handle, GWLP_USERDATA, (LONG_PTR)backbuffer);
    }
    else
    {
        backbuffer = (Win32_Backbuffer*)GetWindowLongPtr(window_handle, GWLP_USERDATA);
    }

    switch (message_code)
    {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        case WM_SIZE:
            int new_width = LOWORD(l_param);
            int new_height = HIWORD(l_param);
            int result = win32_resize_backbuffer(backbuffer, new_width, new_height);
            // ako je result = 0 onda backbuffer nije resize-ovan
            if (result == 0) return 0;

            win32_render_line_dda(backbuffer, 300, 300, 200, 200, RGB(255, 255, 255));
            return 0;
        
        case WM_PAINT:
        {
            PAINTSTRUCT paint_struct;
            HDC device_context = BeginPaint(window_handle, &paint_struct);

            int client_width = backbuffer->bitmap_info.bmiHeader.biWidth;
            int client_height = -backbuffer->bitmap_info.bmiHeader.biHeight;
            if (backbuffer->memory && client_width > 0)
            {
                win32_blit_to_screen(device_context, 0, 0, client_width, client_height,
                0, 0, client_width, client_height, backbuffer);
            }
            
            EndPaint(window_handle, &paint_struct);
        }
        return 0;
    }

    return DefWindowProc(window_handle, message_code, w_param, l_param);
}