#include <windows.h>
#include <stdlib.h>
#include <time.h>

#pragma comment(lib, "msimg32.lib")

#define MAX_LOADSTRING 100
#define MAX_ICONS 5000
#define ICON_UPDATE_INTERVAL 100
#define ICONS_PER_UPDATE 100

HINSTANCE hInst;
WCHAR szTitle[] = L"Iconic";
WCHAR szWindowClass[] = L"IconicScreensaver";

typedef struct tagICONINFO {
    HICON hIcon;
    int nWidth;
    int nHeight;
} ICONINFO_EX;

typedef struct tagMONITORDATA {
    HWND hwnd;
    HMONITOR hMonitor;
    RECT rcMonitor;
    HDC hdcMem;
    HBITMAP hbmMem;
    HBITMAP hbmOld;
    int nWidth;
    int nHeight;
} MONITORDATA;

ICONINFO_EX g_Icons[MAX_ICONS];
int g_nIconCount = 0;
MONITORDATA* g_pMonitors = NULL;
int g_nMonitorCount = 0;
POINT g_ptLast = {0, 0};

ATOM                MyRegisterClass(HINSTANCE hInstance);
LRESULT CALLBACK    WndProc(HWND, UINT, WPARAM, LPARAM);
BOOL CALLBACK       EnumIconsProc(HMODULE hModule, LPCTSTR lpszType, LPTSTR lpszName, LONG_PTR lParam);
BOOL CALLBACK       MonitorEnumProc(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData);
void                LoadSystemIcons(void);
void                DrawRandomIcons(MONITORDATA* pMonData);
void                CaptureScreenArea(MONITORDATA* pMonData);
void                CleanupMonitorData(void);

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
                     _In_opt_ HINSTANCE hPrevInstance,
                     _In_ LPWSTR    lpCmdLine,
                     _In_ int       nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(nCmdShow);
    
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    MSG msg;
    
    hInst = hInstance;
    
    if (lpCmdLine && lpCmdLine[0])
    {
        while (*lpCmdLine && *lpCmdLine == L' ')
            lpCmdLine++;
            
        if (*lpCmdLine == L'/' || *lpCmdLine == L'-')
        {
            lpCmdLine++;
            if (*lpCmdLine == L'c' || *lpCmdLine == L'C')
            {
                MessageBox(NULL, 
                    L"Iconic Screensaver v1.0\r\n\r\n"
                    L"This screensaver displays random icons from system DLLs.\r\n\r\n"
                    L"There are no configuration options.",
                    L"Iconic Configuration",
                    MB_OK | MB_ICONINFORMATION);
                return 0;
            }
            else if (*lpCmdLine == L'p' || *lpCmdLine == L'P')
            {
                return 0;
            }
        }
    }

    if (!MyRegisterClass(hInstance))
        return FALSE;

    srand((unsigned int)time(NULL));
    
    LoadSystemIcons();
    
    if (g_nIconCount == 0)
    {
        MessageBox(NULL, L"Failed to load any icons!", L"Iconic Error", MB_OK | MB_ICONERROR);
        return FALSE;
    }
    
    EnumDisplayMonitors(NULL, NULL, MonitorEnumProc, (LPARAM)hInstance);
    
    if (g_nMonitorCount == 0)
    {
        MessageBox(NULL, L"Failed to create screensaver windows!", L"Iconic Error", MB_OK | MB_ICONERROR);
        CleanupMonitorData();
        return FALSE;
    }

    ShowCursor(FALSE);

    while (GetMessage(&msg, NULL, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    ShowCursor(TRUE);
    CleanupMonitorData();

    return (int) msg.wParam;
}

ATOM MyRegisterClass(HINSTANCE hInstance)
{
    WNDCLASSEXW wcex = { 0 };

    wcex.cbSize = sizeof(WNDCLASSEX);
    wcex.style          = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc    = WndProc;
    wcex.cbClsExtra     = 0;
    wcex.cbWndExtra     = sizeof(LONG_PTR);
    wcex.hInstance      = hInstance;
    wcex.hIcon          = LoadIcon(NULL, IDI_APPLICATION);
    wcex.hCursor        = LoadCursor(NULL, IDC_ARROW);
    wcex.hbrBackground  = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wcex.lpszMenuName   = NULL;
    wcex.lpszClassName  = szWindowClass;
    wcex.hIconSm        = LoadIcon(NULL, IDI_APPLICATION);

    return RegisterClassExW(&wcex);
}

BOOL CALLBACK MonitorEnumProc(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData)
{
    HINSTANCE hInstance = (HINSTANCE)dwData;
    MONITORDATA* pNewMonitors;
    MONITORDATA* pMonData;
    HWND hwnd;
    int nWidth, nHeight;
    HDC hdcScreen;
    
    UNREFERENCED_PARAMETER(hdcMonitor);
    
    pNewMonitors = (MONITORDATA*)realloc(g_pMonitors, sizeof(MONITORDATA) * ((unsigned long long)g_nMonitorCount + 1));
    if (!pNewMonitors)
        return TRUE;
        
    g_pMonitors = pNewMonitors;
    pMonData = &g_pMonitors[g_nMonitorCount];
    ZeroMemory(pMonData, sizeof(MONITORDATA));
    
    pMonData->hMonitor = hMonitor;
    CopyMemory(&pMonData->rcMonitor, lprcMonitor, sizeof(RECT));
    nWidth = lprcMonitor->right - lprcMonitor->left;
    nHeight = lprcMonitor->bottom - lprcMonitor->top;
    pMonData->nWidth = nWidth;
    pMonData->nHeight = nHeight;
    
    hdcScreen = GetDC(NULL);
    if (hdcScreen)
    {
        pMonData->hdcMem = CreateCompatibleDC(hdcScreen);
        pMonData->hbmMem = CreateCompatibleBitmap(hdcScreen, nWidth, nHeight);
        pMonData->hbmOld = (HBITMAP)SelectObject(pMonData->hdcMem, pMonData->hbmMem);
        
        BitBlt(pMonData->hdcMem,
            0, 0,
            nWidth, nHeight,
            hdcScreen,
            lprcMonitor->left, lprcMonitor->top,
            SRCCOPY);
            
        ReleaseDC(NULL, hdcScreen);
    }
    
    hwnd = CreateWindowExW(WS_EX_TOPMOST,
        szWindowClass,
        szTitle,
        WS_POPUP | WS_VISIBLE,
        lprcMonitor->left,
        lprcMonitor->top,
        nWidth,
        nHeight,
        NULL,
        NULL,
        hInstance,
        NULL);
        
    if (!hwnd)
    {
        if (pMonData->hdcMem)
        {
            if (pMonData->hbmOld)
                SelectObject(pMonData->hdcMem, pMonData->hbmOld);
            if (pMonData->hbmMem)
                DeleteObject(pMonData->hbmMem);
            DeleteDC(pMonData->hdcMem);
        }
        return TRUE;
    }
        
    pMonData->hwnd = hwnd;
    
    SetWindowLongPtr(hwnd, 0, (LONG_PTR)pMonData);
    
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    
    g_nMonitorCount++;
    
    return TRUE;
}

void LoadSystemIcons(void)
{
    HMODULE hModule;
    LPCWSTR pszDlls[] = {
        L"shell32.dll",
        L"imageres.dll",
        L"user32.dll",
        L"moricons.dll",
        L"mmcndmgr.dll",
        L"netshell.dll",
        L"pifmgr.dll",
        L"setupapi.dll",
        L"wmploc.dll",
        L"accessibilitycpl.dll",
        L"compstui.dll",
        L"ddores.dll",
        L"ieframe.dll",
        L"mmres.dll",
        L"netcenter.dll",
        L"networkexplorer.dll",
        L"pnidui.dll",
        L"sensorscpl.dll",
        L"wpdshext.dll",
        L"authui.dll"
    };
    int i;
    
    g_nIconCount = 0;
    
    for (i = 0; i < sizeof(pszDlls) / sizeof(pszDlls[0]) && g_nIconCount < MAX_ICONS; i++)
    {
        hModule = LoadLibraryExW(pszDlls[i], NULL, LOAD_LIBRARY_AS_DATAFILE);
        if (hModule)
        {
            EnumResourceNamesW(hModule, RT_GROUP_ICON, (ENUMRESNAMEPROCW)EnumIconsProc, (LONG_PTR)hModule);
            FreeLibrary(hModule);
        }
    }
}

BOOL CALLBACK EnumIconsProc(HMODULE hModule, LPCTSTR lpszType, LPTSTR lpszName, LONG_PTR lParam)
{
    HICON hIcon;
    int nIconIndex;
    
    UNREFERENCED_PARAMETER(lpszType);
    UNREFERENCED_PARAMETER(lParam);
    
    if (g_nIconCount >= MAX_ICONS)
        return FALSE;
        
    if (IS_INTRESOURCE(lpszName))
    {
        hIcon = (HICON)LoadImage(hModule, lpszName, IMAGE_ICON, 32, 32, 0);
    }
    else
    {
        hIcon = (HICON)LoadImage(hModule, lpszName, IMAGE_ICON, 32, 32, 0);
    }
    
    if (hIcon)
    {
        nIconIndex = g_nIconCount++;
        g_Icons[nIconIndex].hIcon = hIcon;
        g_Icons[nIconIndex].nWidth = 32;
        g_Icons[nIconIndex].nHeight = 32;
    }
    
    return TRUE;
}

void CaptureScreenArea(MONITORDATA* pMonData)
{
    HDC hdcScreen;
    
    hdcScreen = GetDC(NULL);
    if (!hdcScreen)
        return;
        
    if (pMonData->hdcMem && pMonData->hbmMem)
    {
        BitBlt(pMonData->hdcMem,
            0, 0,
            pMonData->nWidth, pMonData->nHeight,
            hdcScreen,
            pMonData->rcMonitor.left, pMonData->rcMonitor.top,
            SRCCOPY);
    }
        
    ReleaseDC(NULL, hdcScreen);
}

void DrawRandomIcons(MONITORDATA* pMonData)
{
    int i, x, y, nIcon;
    RECT rc = { 0 };
    
    if (g_nIconCount == 0)
        return;

    rc.left = 0;
    rc.top = 0;
    rc.right = pMonData->nWidth;
    rc.bottom = pMonData->nHeight;
        
    for (i = 0; i < ICONS_PER_UPDATE; i++)
    {
        nIcon = rand() % g_nIconCount;
        x = rand() % (pMonData->nWidth - g_Icons[nIcon].nWidth);
        y = rand() % (pMonData->nHeight - g_Icons[nIcon].nHeight);
        
        DrawIconEx(pMonData->hdcMem,
            x, y,
            g_Icons[nIcon].hIcon,
            g_Icons[nIcon].nWidth,
            g_Icons[nIcon].nHeight,
            0,
            NULL,
            DI_NORMAL);
    }
}

void CleanupMonitorData(void)
{
    int i;
    
    if (g_pMonitors)
    {
        for (i = 0; i < g_nMonitorCount; i++)
        {
            if (g_pMonitors[i].hdcMem)
            {
                if (g_pMonitors[i].hbmOld)
                    SelectObject(g_pMonitors[i].hdcMem, g_pMonitors[i].hbmOld);
                if (g_pMonitors[i].hbmMem)
                    DeleteObject(g_pMonitors[i].hbmMem);
                DeleteDC(g_pMonitors[i].hdcMem);
            }
        }
        free(g_pMonitors);
        g_pMonitors = NULL;
    }
    
    for (i = 0; i < g_nIconCount; i++)
    {
        if (g_Icons[i].hIcon)
            DestroyIcon(g_Icons[i].hIcon);
    }
    g_nIconCount = 0;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    MONITORDATA* pMonData;
    PAINTSTRUCT ps;
    HDC hdc;
    POINT pt;
    int dx, dy;
    
    switch (message)
    {
    case WM_CREATE:
        SetTimer(hWnd, 1, ICON_UPDATE_INTERVAL, NULL);
        break;
        
    case WM_TIMER:
        pMonData = (MONITORDATA*)GetWindowLongPtr(hWnd, 0);
        if (pMonData)
        {
            DrawRandomIcons(pMonData);
            InvalidateRect(hWnd, NULL, FALSE);
        }
        break;
        
    case WM_PAINT:
        pMonData = (MONITORDATA*)GetWindowLongPtr(hWnd, 0);
        hdc = BeginPaint(hWnd, &ps);
        if (pMonData && pMonData->hdcMem)
        {
            BitBlt(hdc,
                ps.rcPaint.left, ps.rcPaint.top,
                ps.rcPaint.right - ps.rcPaint.left,
                ps.rcPaint.bottom - ps.rcPaint.top,
                pMonData->hdcMem,
                ps.rcPaint.left, ps.rcPaint.top,
                SRCCOPY);
        }
        EndPaint(hWnd, &ps);
        break;
        
    case WM_MOUSEMOVE:
        GetCursorPos(&pt);
        if (g_ptLast.x != 0 || g_ptLast.y != 0)
        {
            dx = pt.x - g_ptLast.x;
            dy = pt.y - g_ptLast.y;
            if (dx < 0) dx = -dx;
            if (dy < 0) dy = -dy;
            
            if (dx > 5 || dy > 5)
            {
                PostQuitMessage(0);
                return 0;
            }
        }
        g_ptLast = pt;
        break;
        
    case WM_KEYDOWN:
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
        PostQuitMessage(0);
        break;
        
    case WM_DESTROY:
        KillTimer(hWnd, 1);
        PostQuitMessage(0);
        break;
        
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}
