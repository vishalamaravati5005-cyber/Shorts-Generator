#include <windows.h>
#include <gdiplus.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <sstream>
#include "font_black.h"
#include "font_bold.h"

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")

using namespace Gdiplus;

// Resource IDs
#define IDI_ICON1 101
#define IDR_FFMPEG 201
#define IDR_BG_MP3 202
#define IDC_EDIT 1001
#define IDC_BTN 1002

static HWND g_hwnd;
static ULONG_PTR g_gdiplusToken;
static Font* g_fontBlack;
static Font* g_fontBold;
static std::vector<std::wstring> g_lines;
static std::atomic<bool> g_running(false);
static std::mutex g_mutex;
static int g_done = 0, g_total = 0;
static std::wstring g_session;
static HINSTANCE g_hinst;

static std::wstring Trim(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && iswspace(s[a])) ++a;
    while (b > a && iswspace(s[b-1])) --b;
    return s.substr(a, b - a);
}

static std::vector<std::wstring> SplitLines(const std::wstring& s) {
    std::vector<std::wstring> o;
    std::wistringstream iss(s);
    std::wstring line;
    while (std::getline(iss, line)) {
        line = Trim(line);
        if (!line.empty()) o.push_back(line);
    }
    return o;
}

static std::wstring JoinPath(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (a.back() == L'\\' || a.back() == L'/') return a + b;
    return a + L"\\" + b;
}

static bool WriteFileData(const std::wstring& path, const void* data, size_t size) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD w;
    BOOL ok = WriteFile(h, data, (DWORD)size, &w, NULL);
    CloseHandle(h);
    return ok && w == size;
}

static std::wstring g_basePath;

static bool ExtractResources() {
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    g_basePath = JoinPath(tmp, L"ShortsGenerator");
    CreateDirectoryW(g_basePath.c_str(), NULL);
    
    // Check if already extracted
    std::wstring ffmpegPath = JoinPath(g_basePath, L"ffmpeg.exe");
    std::wstring bgPath = JoinPath(g_basePath, L"bg.mp3");
    
    if (GetFileAttributesW(ffmpegPath.c_str()) != INVALID_FILE_ATTRIBUTES &&
        GetFileAttributesW(bgPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
        return true;  // Already extracted
    }
    
    // Extract ffmpeg
    HRSRC hRes = FindResourceW(g_hinst, MAKEINTRESOURCEW(IDR_FFMPEG), RT_RCDATA);
    if (!hRes) {
        MessageBoxW(NULL, L"ffmpeg resource not found in EXE", L"Debug", MB_OK);
        return false;
    }
    HGLOBAL hData = LoadResource(g_hinst, hRes);
    if (!hData) return false;
    DWORD sz = SizeofResource(g_hinst, hRes);
    void* data = LockResource(hData);
    if (!data || sz == 0) return false;
    if (!WriteFileData(ffmpegPath, data, sz)) return false;
    
    // Extract bg.mp3
    hRes = FindResourceW(g_hinst, MAKEINTRESOURCEW(IDR_BG_MP3), RT_RCDATA);
    if (!hRes) {
        MessageBoxW(NULL, L"bg.mp3 resource not found in EXE", L"Debug", MB_OK);
        return false;
    }
    hData = LoadResource(g_hinst, hRes);
    if (!hData) return false;
    sz = SizeofResource(g_hinst, hRes);
    data = LockResource(hData);
    if (!data || sz == 0) return false;
    if (!WriteFileData(bgPath, data, sz)) return false;
    
    return true;
}

static float FindBestFontSize(Graphics& g, FontFamily* family, const std::wstring& text,
                               float maxWidth, float maxHeight, bool wrap) {
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    if (wrap) fmt.SetFormatFlags(StringFormatFlagsLineLimit);
    
    float lo = 4.0f, hi = 200.0f, best = lo;
    for (int i = 0; i < 16; i++) {
        float mid = (lo + hi) * 0.5f;
        Font f(family, mid, FontStyleRegular, UnitPixel);
        RectF area(0, 0, maxWidth, wrap ? maxHeight : 100000.0f);
        RectF bbox;
        g.MeasureString(text.c_str(), (int)text.length(), &f, area, &fmt, &bbox);
        if (bbox.Width <= maxWidth && bbox.Height <= maxHeight) {
            best = mid;
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return best;
}

static bool RenderFrame(const std::wstring& line, const std::wstring& outputPath) {
    const int VID_W = 1080, VID_H = 1920;
    const float WRAP_X = 200, WRAP_Y = 300, WRAP_W = 680, WRAP_H = 1320;
    const float HEAD_H = 200, PRAY_H = 720, GAP = 60;
    const float HEAD_Y = WRAP_Y + (WRAP_H - (HEAD_H + GAP + PRAY_H)) * 0.5f;
    const float PRAY_Y = HEAD_Y + HEAD_H + GAP;
    
    Bitmap bmp(VID_W, VID_H, PixelFormat32bppARGB);
    Graphics g(&bmp);
    g.Clear(Color(255, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    
    SolidBrush white(Color(255, 255, 255, 255));
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    
    // Heading
    std::wstring heading = L"TODAY PRAYER";
    FontFamily* blackFam = NULL;
    int numFound = 0;
    FontFamily fams[1];
    
    // Get family from font
    FontFamily* fam = NULL;
    g_fontBlack->GetFamily(fam);
    
    float headSize = FindBestFontSize(g, fam, heading, WRAP_W - 10, HEAD_H - 10, false);
    Font headFont(fam, headSize, FontStyleRegular, UnitPixel);
    g.DrawString(heading.c_str(), -1, &headFont, RectF(WRAP_X, HEAD_Y, WRAP_W, HEAD_H), &fmt, &white);
    
    // Prayer text
    g_fontBold->GetFamily(fam);
    float praySize = FindBestFontSize(g, fam, line, WRAP_W - 10, PRAY_H - 10, true);
    Font prayFont(fam, praySize, FontStyleRegular, UnitPixel);
    StringFormat wrapFmt;
    wrapFmt.SetAlignment(StringAlignmentCenter);
    wrapFmt.SetLineAlignment(StringAlignmentCenter);
    wrapFmt.SetFormatFlags(StringFormatFlagsLineLimit);
    g.DrawString(line.c_str(), -1, &prayFont, RectF(WRAP_X, PRAY_Y, WRAP_W, PRAY_H), &wrapFmt, &white);
    
    // Save PNG
    UINT numEncoders = 0, size = 0;
    GetImageEncodersSize(&numEncoders, &size);
    std::vector<BYTE> buffer(size);
    ImageCodecInfo* codecs = (ImageCodecInfo*)buffer.data();
    GetImageEncoders(numEncoders, size, codecs);
    CLSID pngClsid;
    bool found = false;
    for (UINT i = 0; i < numEncoders; i++) {
        if (wcscmp(codecs[i].MimeType, L"image/png") == 0) {
            pngClsid = codecs[i].Clsid;
            found = true;
            break;
        }
    }
    if (!found) return false;
    
    Status status = bmp.Save(outputPath.c_str(), &pngClsid, NULL);
    return status == Ok;
}

static bool EncodeVideo(const std::wstring& pngPath, const std::wstring& videoPath) {
    std::wstring ffmpeg = JoinPath(g_basePath, L"ffmpeg.exe");
    std::wstring bg = JoinPath(g_basePath, L"bg.mp3");
    
    std::wstringstream cmd;
    cmd << L"\"" << ffmpeg << L"\" -y -hide_banner -loglevel error "
        << L"-loop 1 -framerate 30 -i \"" << pngPath << L"\" "
        << L"-stream_loop -1 -i \"" << bg << L"\" "
        << L"-t 5 -c:v libx264 -preset medium -tune stillimage -profile:v high -level 4.0 "
        << L"-pix_fmt yuv420p -r 30 -g 60 -c:a aac -b:a 192k -ar 44100 -ac 2 "
        << L"-movflags +faststart \"" << videoPath << L"\"";
    
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi = {0};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    
    std::wstring cmdStr = cmd.str();
    std::vector<wchar_t> cmdBuf(cmdStr.begin(), cmdStr.end());
    cmdBuf.push_back(0);
    
    BOOL ok = CreateProcessW(NULL, cmdBuf.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    if (!ok) return false;
    
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    
    return exitCode == 0;
}

static void WorkerThread() {
    g_running = true;
    
    std::wstring frames = JoinPath(g_basePath, L"frames");
    std::wstring output = JoinPath(g_basePath, L"output");
    
    CreateDirectoryW(frames.c_str(), NULL);
    CreateDirectoryW(output.c_str(), NULL);
    
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t sessionName[64];
    swprintf_s(sessionName, L"session_%04d%02d%02d_%02d%02d%02d",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    g_session = JoinPath(output, sessionName);
    CreateDirectoryW(g_session.c_str(), NULL);
    
    std::vector<std::wstring> lines;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        lines = g_lines;
    }
    
    g_total = (int)lines.size();
    g_done = 0;
    
    for (int i = 0; i < (int)lines.size(); i++) {
        std::wstring pngPath = JoinPath(frames, L"frame.png");
        std::wstring videoPath = JoinPath(g_session, L"video_" + std::to_wstring(i + 1) + L".mp4");
        
        if (!RenderFrame(lines[i], pngPath)) break;
        if (!EncodeVideo(pngPath, videoPath)) {
            DeleteFileW(pngPath.c_str());
            break;
        }
        DeleteFileW(pngPath.c_str());
        
        g_done++;
        PostMessageW(g_hwnd, WM_USER + 1, 0, 0);
    }
    
    g_running = false;
    PostMessageW(g_hwnd, WM_USER + 2, g_done, 0);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static HWND hEdit = NULL;
    static HWND hBtn = NULL;
    
    switch (msg) {
    case WM_CREATE: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        int w = rc.right, h = rc.bottom;
        
        hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
            20, 20, w - 40, h - 100, hwnd, (HMENU)IDC_EDIT, g_hinst, NULL);
        
        hBtn = CreateWindowExW(0, L"BUTTON", L"Generate Videos",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            20, h - 60, 150, 40, hwnd, (HMENU)IDC_BTN, g_hinst, NULL);
        
        SendMessageW(hEdit, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
        SendMessageW(hBtn, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
        
        SetTimer(hwnd, 1, 50, NULL);
        return 0;
    }
    
    case WM_TIMER: {
        if (wParam == 1) {
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        
        // Background
        HDC memDC = CreateCompatibleDC(hdc);
        HBITMAP memBmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);
        
        Graphics g(memDC);
        LinearGradientBrush bgBrush(Point(0, 0), Point(0, rc.bottom),
            Color(255, 30, 20, 60), Color(255, 10, 5, 30));
        g.FillRectangle(&bgBrush, 0, 0, rc.right, rc.bottom);
        
        // Progress bar
        int barX = 20, barY = rc.bottom - 120, barW = rc.right - 40, barH = 16;
        float progress = g_total > 0 ? (float)g_done / g_total : 0.0f;
        SolidBrush trackBrush(Color(100, 255, 255, 255));
        g.FillRectangle(&trackBrush, barX, barY, barW, barH);
        
        if (progress > 0.0f) {
            LinearGradientBrush fillBrush(Point(barX, barY), Point(barX + barW, barY),
                Color(255, 255, 100, 150), Color(255, 100, 200, 255));
            g.FillRectangle(&fillBrush, barX, barY, (int)(barW * progress), barH);
        }
        
        // Status text
        std::wstring status = std::to_wstring(g_done) + L" / " + std::to_wstring(g_total) + L" videos";
        SolidBrush textBrush(Color(255, 255, 255, 255));
        Gdiplus::Font font(L"Segoe UI", 10);
        StringFormat fmt;
        fmt.SetAlignment(StringAlignmentCenter);
        g.DrawString(status.c_str(), -1, &font, RectF((float)barX, (float)(barY + barH + 4), (float)barW, 20.0f), &fmt, &textBrush);
        
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY);
        SelectObject(memDC, oldBmp);
        DeleteObject(memBmp);
        DeleteDC(memDC);
        
        EndPaint(hwnd, &ps);
        return 0;
    }
    
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDC_BTN && !g_running) {
            int len = GetWindowTextLengthW(hEdit);
            if (len == 0) {
                MessageBoxW(hwnd, L"Please enter at least one prayer line.", L"Shorts Generator", MB_ICONINFORMATION);
                return 0;
            }
            std::vector<wchar_t> buffer(len + 1);
            GetWindowTextW(hEdit, buffer.data(), len + 1);
            std::wstring text(buffer.data(), len);
            
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                g_lines = SplitLines(text);
            }
            
            if (g_lines.empty()) {
                MessageBoxW(hwnd, L"Please enter at least one prayer line.", L"Shorts Generator", MB_ICONINFORMATION);
                return 0;
            }
            
            std::thread(WorkerThread).detach();
        }
        return 0;
    }
    
    case WM_USER + 2: {
        int count = (int)wParam;
        std::wstring msg = std::to_wstring(count) + L" videos generated.\n\nFolder: " + g_session;
        MessageBoxW(hwnd, msg.c_str(), L"Shorts Generator", MB_ICONINFORMATION);
        ShellExecuteW(hwnd, L"open", g_session.c_str(), NULL, NULL, SW_SHOW);
        return 0;
    }
    
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    g_hinst = hInstance;
    
    GdiplusStartupInput input;
    GdiplusStartup(&g_gdiplusToken, &input, NULL);
    
    if (!ExtractResources()) {
        MessageBoxW(NULL, L"Failed to extract resources.", L"Error", MB_ICONERROR);
        return 1;
    }
    
    // Load fonts from embedded byte arrays
    PrivateFontCollection fcBlack;
    fcBlack.AddMemoryFont(FONT_BLACK_DATA, (INT)FONT_BLACK_SIZE);
    int numFound = 0;
    FontFamily families[1];
    fcBlack.GetFamilies(1, families, &numFound);
    if (numFound < 1) {
        MessageBoxW(NULL, L"Failed to load black font.", L"Error", MB_ICONERROR);
        return 1;
    }
    g_fontBlack = new Font(&families[0], 40, FontStyleRegular, UnitPixel);
    
    PrivateFontCollection fcBold;
    fcBold.AddMemoryFont(FONT_BOLD_DATA, (INT)FONT_BOLD_SIZE);
    numFound = 0;
    fcBold.GetFamilies(1, families, &numFound);
    if (numFound < 1) {
        MessageBoxW(NULL, L"Failed to load bold font.", L"Error", MB_ICONERROR);
        return 1;
    }
    g_fontBold = new Font(&families[0], 40, FontStyleRegular, UnitPixel);
    
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_ICON1));
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"ShortsGeneratorClass";
    RegisterClassExW(&wc);
    
    g_hwnd = CreateWindowExW(0, L"ShortsGeneratorClass", L"Shorts Generator",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 800, 600,
        NULL, NULL, hInstance, NULL);
    
    ShowWindow(g_hwnd, nCmdShow);
    UpdateWindow(g_hwnd);
    
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    
    delete g_fontBlack;
    delete g_fontBold;
    GdiplusShutdown(g_gdiplusToken);
    
    return (int)msg.wParam;
}
