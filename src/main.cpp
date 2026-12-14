// ============================================================
//  Shorts Generator v4 - UNIVERSAL native Windows app
//  Runs on Windows 7 / 8 / 10 / 11, 32-bit AND 64-bit (single x86 EXE).
//  - Fonts + pre-encoded 5s AAC music embedded in the EXE (fully offline)
//  - Bulk CPU speed: parallel H.264 encoder pool (up to all cores)
//  - Audio is pre-encoded ADTS AAC muxed directly (no runtime audio encoder
//    needed -> works even on Windows 7)
//  Layout (1080x1920, pure black):
//    heading box : x=200 y=300 w=680 h=200  ("TODAY PRAYER", yellow)
//    prayer  box : x=200 y=540 w=680 h=720  (white, top-aligned, every line centered)
//    top/bottom 200px stay empty; boxes are clipped and can never touch.
// ============================================================
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <windowsx.h>
#include <shlwapi.h>
#include <algorithm>
using std::min; using std::max;
#include <gdiplus.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <utility>
#include <thread>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include "resource.h"
using namespace Gdiplus;
using Microsoft::WRL::ComPtr;

static const int VID_W = 1080, VID_H = 1920, FPS = 30, DUR_S = 5;
static const RectF HEAD_RECT(200.f, 300.f, 680.f, 200.f);
static const RectF PRAY_RECT(200.f, 540.f, 680.f, 720.f);
static const UINT32 A_RATE = 44100, A_CH = 2;

static HINSTANCE g_hInst;
static HWND g_hwnd, g_edit, g_btnGen, g_btnSave, g_progBar, g_status;
static HFONT g_uiFont = nullptr, g_editFont = nullptr;
static WNDPROC g_editOrig;
static int g_dpi = 96; static ULONG_PTR g_gdip = 0;
static PrivateFontCollection *g_pfcBlack = nullptr, *g_pfcBold = nullptr;
static FontFamily g_famBlack[1], g_famBold[1];
static std::wstring g_baseDir, g_runDir, g_fontBlack, g_fontBold;
static std::vector<std::wstring> g_lines, g_videos;
static std::thread g_worker;
static std::atomic<bool> g_busy(false), g_cancel(false);
static int g_total = 0, g_done = 0;

// ---------------- Optional backgrounds & custom music ----------------
static int g_bgMode = 0;                        // 0 = black, 1 = solid color, 2 = images (random per video)
static Color g_bgSolid(255, 0, 0, 0);
static const int BG_STRIDE = 3240;              // 1080 * 3 (24bpp, 4-byte aligned)
static std::vector<std::wstring> g_bgPaths;           // background image files, loaded on demand
static std::vector<size_t> g_bgPick;            // random image index per video
static std::wstring g_musicPath;                // custom music (empty = built-in)
static bool g_customAudio = false;
static std::vector<std::vector<BYTE>> g_varAac;                    // embedded music segments ADTS
static std::vector<std::vector<std::pair<DWORD,DWORD>>> g_varFrames;
static std::vector<size_t> g_varValid;
static int g_varCount = 0;
static std::vector<size_t> g_varPick;                     // per-video segment choice
static std::vector<BYTE> g_bgMp3;                          // full embedded track
static std::vector<BYTE> g_bgPcmFull;                      // decoded full track PCM, fallback
static std::vector<BYTE> g_musicPcmFull;                   // decoded custom music PCM

static int   S(int v)   { return MulDiv(v, g_dpi, 96); }
static float Sf(float v){ return v * g_dpi / 96.0f; }

static std::string ToUTF8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::vector<std::wstring> SplitLines(const std::wstring& t) {
    std::vector<std::wstring> raw, out; std::wstring cur;
    for (wchar_t c : t) { if (c == L'\n') { raw.push_back(cur); cur.clear(); } else if (c != L'\r') cur += c; }
    raw.push_back(cur);
    for (auto& s : raw) {
        size_t a = s.find_first_not_of(L" \t"); if (a == std::wstring::npos) continue;
        size_t b = s.find_last_not_of(L" \t");
        out.push_back(s.substr(a, b - a + 1));
    }
    return out;
}
static bool ExtractRes(int id, const std::wstring& path) {
    HRSRC rs = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA); if (!rs) return false;
    HGLOBAL hg = LoadResource(nullptr, rs); if (!hg) return false;
    void* p = LockResource(hg); DWORD sz = SizeofResource(nullptr, rs); if (!p || !sz) return false;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0; WriteFile(f, p, sz, &wr, nullptr); CloseHandle(f); return wr == sz;
}
static bool LoadResBytes(int id, std::vector<BYTE>& out) {
    HRSRC rs = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA); if (!rs) return false;
    HGLOBAL hg = LoadResource(nullptr, rs); if (!hg) return false;
    void* p = LockResource(hg); DWORD sz = SizeofResource(nullptr, rs); if (!p || !sz) return false;
    out.assign((const BYTE*)p, (const BYTE*)p + sz); return true;
}
static void AddMemFont(int id) {
    HRSRC rs = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA); if (!rs) return;
    HGLOBAL hg = LoadResource(nullptr, rs); if (!hg) return;
    void* p = LockResource(hg); DWORD sz = SizeofResource(nullptr, rs), n = 0;
    if (p && sz) AddFontMemResourceEx(p, sz, nullptr, &n);
}
static void DeleteTree(const std::wstring& dir) {
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = fd.cFileName; if (n == L"." || n == L"..") continue;
        std::wstring p = dir + L"\\" + n;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) DeleteTree(p); else DeleteFileW(p.c_str());
    } while (FindNextFileW(h, &fd));
    FindClose(h); RemoveDirectoryW(dir.c_str());
}
static bool ParseAdts(const std::vector<BYTE>& data, std::vector<std::pair<DWORD,DWORD>>& frames) {
    frames.clear();
    const BYTE* p = data.data(); size_t n = data.size();
    size_t off = 0;
    while (off + 7 <= n) {
        if (p[off] != 0xFF || (p[off+1] & 0xF6) != 0xF0) return false;
        int hlen = (p[off+1] & 1) ? 7 : 9;
        DWORD flen = ((DWORD)(p[off+3] & 0x03) << 11) | ((DWORD)p[off+4] << 3) | ((DWORD)p[off+5] >> 5);
        if (flen <= (DWORD)hlen || off + flen > n) return false;
        frames.push_back(std::make_pair((DWORD)(off + hlen), flen - hlen));
        off += flen;
    }
    return !frames.empty();
}
static bool InitAssetsAndFonts() {
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    g_baseDir = std::wstring(tmp) + L"ShortsGenerator_" + std::to_wstring((unsigned long)GetCurrentProcessId());
    CreateDirectoryW(g_baseDir.c_str(), nullptr);
    g_fontBlack = g_baseDir + L"\\Poppins-Black.ttf";
    g_fontBold  = g_baseDir + L"\\Poppins-Bold.ttf";
    if (!ExtractRes(IDR_FONT_BLACK, g_fontBlack) || !ExtractRes(IDR_FONT_BOLD, g_fontBold)) return false;
    g_varAac.assign(16, std::vector<BYTE>());
    g_varFrames.assign(16, std::vector<std::pair<DWORD,DWORD>>());
    g_varValid.clear(); g_varCount = 0;
    for (int v = 0; v < 16; v++) {
        if (LoadResBytes(IDR_BG_VAR0 + v, g_varAac[v]) && ParseAdts(g_varAac[v], g_varFrames[v])) {
            g_varValid.push_back((size_t)v); g_varCount++;
        }
    }
    LoadResBytes(IDR_BG_MP3, g_bgMp3);
    if (g_varCount == 0 && g_bgMp3.empty()) return false;
    g_pfcBlack = new PrivateFontCollection(); g_pfcBlack->AddFontFile(g_fontBlack.c_str());
    g_pfcBold  = new PrivateFontCollection(); g_pfcBold->AddFontFile(g_fontBold.c_str());
    if (g_pfcBlack->GetLastStatus() != Ok || g_pfcBold->GetLastStatus() != Ok) return false;
    INT foundB = 0, foundD = 0;
    if (g_pfcBlack->GetFamilies(1, g_famBlack, &foundB) != Ok || foundB < 1) return false;
    if (g_pfcBold->GetFamilies(1, g_famBold, &foundD) != Ok || foundD < 1) return false;
    AddMemFont(IDR_FONT_BLACK); AddMemFont(IDR_FONT_BOLD);
    return true;
}

// ---------------- Rendering: backgrounds, ink-exact centering, thick black stroke ----------------
// Boxes (1080x1920): heading 680x200 @ y300, prayer 680x720 @ y540. Clipped, can never touch.
static const bool PRAYER_ALIGN_TOP = true;
static const REAL LINE_SPACING_EM = 1.30f;
static const ARGB HEADING_ARGB    = 0xFFFFFF00u;  // yellow heading (black stroke)
static const ARGB PRAYER_ARGB     = 0xFFFFFFFFu;  // white prayer  (black stroke)
static const REAL STROKE_EM       = 0.10f;        // stroke width = em * this

struct TLine { std::wstring text; RectF ink; };

static StringFormat* TightFmt() {
    StringFormat* f = StringFormat::GenericTypographic()->Clone();
    INT fl = (INT)f->GetFormatFlags();
    fl &= ~(INT)StringFormatFlagsNoClip;
    fl |= (INT)StringFormatFlagsNoWrap;
    fl |= (INT)StringFormatFlagsMeasureTrailingSpaces;
    f->SetFormatFlags((StringFormatFlags)fl);
    f->SetAlignment(StringAlignmentNear);
    f->SetLineAlignment(StringAlignmentNear);
    f->SetTrimming(StringTrimmingNone);
    return f;
}
static REAL AdvWidth(Graphics& g, const std::wstring& s, REAL em, FontFamily* fam, StringFormat* fmt) {
    if (s.empty()) return 0.f;
    Font f(fam, em, FontStyleRegular, UnitPixel);
    SizeF b(0.f, 0.f);
    g.MeasureString(s.c_str(), (INT)s.size(), &f, SizeF(1000000.f, 1000000.f), fmt, &b);
    return b.Width;
}
static bool InkBounds(const std::wstring& s, REAL em, FontFamily* fam, StringFormat* fmt, RectF& out) {
    out = RectF(0.f, 0.f, 0.f, 0.f);
    if (s.empty()) return false;
    GraphicsPath path;
    if (path.AddString(s.c_str(), (INT)s.size(), fam, FontStyleRegular, em, PointF(0.f, 0.f), fmt) != Ok) return false;
    path.Flatten(nullptr, 0.2f);
    if (path.GetBounds(&out) != Ok) return false;
    return out.Width > 0.f && out.Height > 0.f;
}
static std::vector<std::wstring> WrapAtWidth(Graphics& g, const std::wstring& text, REAL em,
                                             FontFamily* fam, StringFormat* fmt, REAL maxW) {
    std::vector<std::wstring> words; std::wstring cur;
    for (wchar_t c : text) {
        if (c == L' ' || c == L'\t') { if (!cur.empty()) { words.push_back(cur); cur.clear(); } }
        else cur += c;
    }
    if (!cur.empty()) words.push_back(cur);
    std::vector<std::wstring> lines; std::wstring line;
    for (size_t i = 0; i < words.size(); i++) {
        std::wstring w = words[i];
        while (w.size() > 1 && AdvWidth(g, w, em, fam, fmt) > maxW) {
            size_t lo = 1, hi = w.size(), best = 1;
            while (lo <= hi) {
                size_t mid = (lo + hi) / 2;
                if (AdvWidth(g, w.substr(0, mid), em, fam, fmt) <= maxW) { best = mid; lo = mid + 1; }
                else { if (mid == 0) break; hi = mid - 1; }
            }
            if (best < 1) best = 1;
            if (!line.empty()) { lines.push_back(line); line.clear(); }
            lines.push_back(w.substr(0, best));
            w = w.substr(best);
        }
        if (line.empty()) line = w;
        else {
            std::wstring trial = line + L" " + w;
            if (AdvWidth(g, trial, em, fam, fmt) <= maxW) line = trial;
            else { lines.push_back(line); line = w; }
        }
    }
    if (!line.empty()) lines.push_back(line);
    if (lines.empty()) lines.push_back(text);
    return lines;
}
static bool LayoutBlock(Graphics& g, const std::wstring& text, REAL em, FontFamily* fam, StringFormat* fmt,
                        REAL maxW, REAL maxH, bool wrap, std::vector<TLine>& out,
                        REAL& unionTop, REAL& unionH, REAL& lineH) {
    out.clear();
    std::vector<std::wstring> ls;
    if (wrap) ls = WrapAtWidth(g, text, em, fam, fmt, maxW);
    else      ls.push_back(text);
    lineH = em * LINE_SPACING_EM;
    REAL top = 1e9f, bot = -1e9f, widest = 0.f;
    for (size_t i = 0; i < ls.size(); i++) {
        TLine tl; tl.text = ls[i];
        RectF b;
        if (!InkBounds(tl.text, em, fam, fmt, b)) b = RectF(0.f, 0.f, 0.f, em * 0.7f);
        tl.ink = b;
        REAL y0 = (REAL)i * lineH + b.Y;
        REAL y1 = y0 + b.Height;
        if (y0 < top) top = y0;
        if (y1 > bot) bot = y1;
        if (b.Width > widest) widest = b.Width;
        out.push_back(tl);
    }
    if (out.empty()) return false;
    unionTop = top; unionH = bot - top;
    REAL margin = em * (STROKE_EM + 0.02f);   // reserve stroke space so text never overflows
    return (widest + margin <= maxW + 0.5f) && (unionH + margin <= maxH + 0.5f) && (unionH > 0.f);
}
static REAL FitBlock(Graphics& g, const std::wstring& text, FontFamily* fam, StringFormat* fmt,
                     REAL maxW, REAL maxH, bool wrap, REAL hiStart,
                     std::vector<TLine>& best, REAL& uTop, REAL& uH, REAL& lH) {
    REAL lo = 6.f, hi = hiStart, bestEm = 6.f;
    best.clear(); uTop = 0.f; uH = 0.f; lH = 0.f;
    for (int it = 0; it < 26; it++) {
        REAL mid = (lo + hi) * 0.5f;
        std::vector<TLine> ls; REAL t = 0.f, h = 0.f, lh = 0.f;
        if (LayoutBlock(g, text, mid, fam, fmt, maxW, maxH, wrap, ls, t, h, lh)) {
            bestEm = mid; best = ls; uTop = t; uH = h; lH = lh; lo = mid;
        } else hi = mid;
        if (hi - lo < 0.2f) break;
    }
    if (best.empty()) { LayoutBlock(g, text, 6.f, fam, fmt, maxW, maxH, wrap, best, uTop, uH, lH); bestEm = 6.f; }
    return bestEm;
}
static bool NeedsDrawString(const std::wstring& s) {
    for (wchar_t c : s) {
        if (c >= 0x0590 && c <= 0x1FFF) return true;
        if (c >= 0x3000) return true;
    }
    return false;
}
static void DrawBlock(Graphics& g, const RectF& box, const std::vector<TLine>& ls, REAL em, FontFamily* fam,
                      StringFormat* fmt, REAL unionTop, REAL unionH, REAL lineH,
                      bool topAlign, bool useDrawString, ARGB argb) {
    g.SetClip(box);
    SolidBrush fill((ARGB)argb);
    SolidBrush black(Color(255, 0, 0, 0));
    REAL sw = max(2.f, em * STROKE_EM);       // thick black stroke
    REAL offY = topAlign ? (box.Y - unionTop)
                         : (box.Y + (box.Height - unionH) * 0.5f - unionTop);
    Font f(fam, em, FontStyleRegular, UnitPixel);
    for (size_t i = 0; i < ls.size(); i++) {
        const TLine& tl = ls[i];
        REAL ox = box.X + (box.Width - tl.ink.Width) * 0.5f - tl.ink.X;
        REAL oy = offY + (REAL)i * lineH;
        if (useDrawString) {
            // complex scripts fallback: offset ring = pseudo-stroke
            REAL o1 = sw * 0.7f, o2 = sw * 0.5f;
            const REAL dxs[8] = { o1, -o1, 0.f, 0.f, o2, o2, -o2, -o2 };
            const REAL dys[8] = { 0.f, 0.f, o1, -o1, o2, -o2, o2, -o2 };
            for (int k = 0; k < 8; k++)
                g.DrawString(tl.text.c_str(), (INT)tl.text.size(), &f, PointF(ox + dxs[k], oy + dys[k]), fmt, &black);
            g.DrawString(tl.text.c_str(), (INT)tl.text.size(), &f, PointF(ox, oy), fmt, &fill);
        } else {
            GraphicsPath path;
            path.AddString(tl.text.c_str(), (INT)tl.text.size(), fam, FontStyleRegular, em, PointF(ox, oy), fmt);
            Pen pen(Color(255, 0, 0, 0), sw);
            pen.SetLineJoin(LineJoinRound);
            g.DrawPath(&pen, &path);          // black stroke first
            g.FillPath(&fill, &path);         // white fill on top
        }
    }
    g.ResetClip();
}
static void RenderPrayerFrame(const std::wstring& line, Bitmap& bmp, const std::wstring* bgPath) {
    Graphics g(&bmp);
    g.SetPageUnit(UnitPixel);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetCompositingQuality(CompositingQualityHighQuality);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

    bool bgDone = false;
    if (bgPath && !bgPath->empty()) {
        Bitmap im(bgPath->c_str());
        if (im.GetLastStatus() == Ok && im.GetWidth() > 0 && im.GetHeight() > 0) {
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            REAL iw = (REAL)im.GetWidth(), ih = (REAL)im.GetHeight();
            REAL sc = max((REAL)VID_W / iw, (REAL)VID_H / ih);
            REAL dw = iw * sc, dh = ih * sc;
            g.DrawImage(&im, RectF(((REAL)VID_W - dw) / 2.f, ((REAL)VID_H - dh) / 2.f, dw, dh),
                        0.f, 0.f, iw, ih, UnitPixel, nullptr);
            bgDone = true;
        }
    }
    if (!bgDone) {
        if (g_bgMode == 1) g.Clear(g_bgSolid);
        else g.Clear(Color(255, 0, 0, 0));
    }

    StringFormat* fmt = TightFmt();
    std::vector<TLine> hl; REAL ht = 0.f, hh = 0.f, hls = 0.f;
    REAL hEm = FitBlock(g, L"TODAY PRAYER", g_famBlack, fmt,
                        HEAD_RECT.Width, HEAD_RECT.Height, false, 220.f, hl, ht, hh, hls);
    DrawBlock(g, HEAD_RECT, hl, hEm, g_famBlack, fmt, ht, hh, hls, false, false, HEADING_ARGB);

    std::vector<TLine> pl; REAL pt = 0.f, ph = 0.f, pls = 0.f;
    REAL pEm = FitBlock(g, line, g_famBold, fmt,
                        PRAY_RECT.Width, PRAY_RECT.Height, true, 140.f, pl, pt, ph, pls);
    DrawBlock(g, PRAY_RECT, pl, pEm, g_famBold, fmt, pt, ph, pls, PRAYER_ALIGN_TOP, NeedsDrawString(line), PRAYER_ARGB);
    delete fmt;
}
static void BitmapToNV12(Bitmap& bmp, std::vector<BYTE>& out) {
    const int W = VID_W, H = VID_H;
    out.resize((size_t)W * H * 3 / 2);
    Rect r(0, 0, W, H); BitmapData bd;
    bmp.LockBits(&r, ImageLockModeRead, PixelFormat24bppRGB, &bd);
    const BYTE* base = (const BYTE*)bd.Scan0; int stride = bd.Stride;
    for (int y = 0; y < H; y++) {
        const BYTE* row = base + (size_t)y * stride; BYTE* yrow = out.data() + (size_t)y * W;
        for (int x = 0; x < W; x++) {
            const BYTE* p = row + x * 3; int b = p[0], gg = p[1], rr = p[2];
            yrow[x] = (BYTE)(((66 * rr + 129 * gg + 25 * b + 128) >> 8) + 16);
        }
    }
    BYTE* uv = out.data() + (size_t)W * H;
    for (int y = 0; y < H; y += 2) for (int x = 0; x < W; x += 2) {
        int b = 0, gg = 0, rr = 0;
        for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 2; dx++) {
            const BYTE* p = base + (size_t)(y + dy) * stride + (x + dx) * 3;
            b += p[0]; gg += p[1]; rr += p[2];
        }
        b /= 4; gg /= 4; rr /= 4;
        uv[(size_t)(y / 2) * W + x]     = (BYTE)(((-38 * rr - 74 * gg + 112 * b + 128) >> 8) + 128);
        uv[(size_t)(y / 2) * W + x + 1] = (BYTE)(((112 * rr - 94 * gg - 18 * b + 128) >> 8) + 128);
    }
    bmp.UnlockBits(&bd);
}

// ---------------- Audio: decode to PCM, random 5s slice per video ----------------
static HRESULT DecodeToPcm(const std::wstring& path, std::vector<BYTE>& pcm) {
    const size_t MAX_PCM = (size_t)A_RATE * A_CH * 2 * 300;   // cap at 5 minutes for memory
    pcm.clear();
    ComPtr<IMFSourceReader> rd;
    HRESULT hr = MFCreateSourceReaderFromURL(path.c_str(), nullptr, &rd); if (FAILED(hr)) return hr;
    rd->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
    rd->SetStreamSelection((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
    ComPtr<IMFMediaType> mt; MFCreateMediaType(&mt);
    mt->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    mt->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    mt->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    mt->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, A_RATE);
    mt->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, A_CH);
    mt->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, A_CH * 2);
    mt->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, A_RATE * A_CH * 2);
    hr = rd->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, mt.Get());
    if (FAILED(hr)) return hr;
    for (;;) {
        DWORD flags = 0; ComPtr<IMFSample> s;
        hr = rd->ReadSample((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, nullptr, &s);
        if (FAILED(hr)) return hr;
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        if (!s) continue;
        ComPtr<IMFMediaBuffer> buf; s->ConvertToContiguousBuffer(&buf);
        BYTE* p = nullptr; DWORD len = 0; buf->Lock(&p, nullptr, &len);
        pcm.insert(pcm.end(), p, p + len); buf->Unlock();
        if (pcm.size() >= MAX_PCM) break;
    }
    return S_OK;
}
static void SlicePcm5s(const std::vector<BYTE>& full, std::vector<BYTE>& out) {
    const size_t NEED = (size_t)A_RATE * A_CH * 2 * DUR_S;
    out.assign(NEED, 0);
    if (full.empty()) return;
    size_t maxStart = full.size() > NEED ? full.size() - NEED : 0;
    size_t start = 0;
    if (maxStart > 8) start = ((((size_t)rand() << 15) ^ (size_t)rand()) % (maxStart / 4)) * 4;
    size_t pos = 0, s = start;
    while (pos < NEED) {
        size_t n = min(NEED - pos, full.size() - s);
        memcpy(out.data() + pos, full.data() + s, n);
        pos += n; s += n;
        if (s >= full.size()) s = 0;
    }
    int16_t* smp = (int16_t*)out.data(); size_t total = NEED / 2;
    size_t fi = (size_t)(A_RATE * 0.05) * A_CH, fo = (size_t)(A_RATE * 0.30) * A_CH;
    for (size_t i = 0; i < fi && i < total; i++) smp[i] = (int16_t)(smp[i] * (double)i / fi);
    for (size_t i = 0; i < fo && i < total; i++) { size_t idx = total - 1 - i; smp[idx] = (int16_t)(smp[idx] * (double)i / fo); }
}

// ---------------- Encode: H.264 + audio, per-video random music ----------------
static HRESULT WriteBufSample(IMFSinkWriter* w, DWORD stream, const BYTE* data, DWORD len, LONGLONG t, LONGLONG d) {
    ComPtr<IMFSample> s; HRESULT hr = MFCreateSample(&s); if (FAILED(hr)) return hr;
    ComPtr<IMFMediaBuffer> b; hr = MFCreateMemoryBuffer(len, &b); if (FAILED(hr)) return hr;
    BYTE* dst = nullptr; hr = b->Lock(&dst, nullptr, nullptr); if (FAILED(hr)) return hr;
    memcpy(dst, data, len); b->Unlock(); b->SetCurrentLength(len);
    s->AddBuffer(b.Get()); s->SetSampleTime(t); s->SetSampleDuration(d);
    return w->WriteSample(stream, s.Get());
}
static HRESULT EncodeMp4Core(const std::wstring& out, const std::vector<BYTE>& nv12,
                             bool passThrough, const std::vector<BYTE>* pcmSrc, size_t varIdx) {
    ComPtr<IMFAttributes> at; MFCreateAttributes(&at, 2);
    at->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
    at->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
    ComPtr<IMFSinkWriter> w;
    HRESULT hr = MFCreateSinkWriterFromURL(out.c_str(), nullptr, at.Get(), &w); if (FAILED(hr)) return hr;

    ComPtr<IMFMediaType> vo; MFCreateMediaType(&vo);
    vo->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    vo->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
    vo->SetUINT32(MF_MT_AVG_BITRATE, 6000000);
    vo->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    MFSetAttributeSize(vo.Get(), MF_MT_FRAME_SIZE, VID_W, VID_H);
    MFSetAttributeRatio(vo.Get(), MF_MT_FRAME_RATE, FPS, 1);
    MFSetAttributeRatio(vo.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    DWORD vs = 0; hr = w->AddStream(vo.Get(), &vs); if (FAILED(hr)) return hr;
    ComPtr<IMFMediaType> vi; MFCreateMediaType(&vi);
    vi->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    vi->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
    MFSetAttributeSize(vi.Get(), MF_MT_FRAME_SIZE, VID_W, VID_H);
    MFSetAttributeRatio(vi.Get(), MF_MT_FRAME_RATE, FPS, 1);
    MFSetAttributeRatio(vi.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    vi->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    hr = w->SetInputMediaType(vs, vi.Get(), nullptr); if (FAILED(hr)) return hr;

    DWORD as = 0;
    if (passThrough) {
        static const UINT8 asc[2] = { 0x12, 0x10 };
        ComPtr<IMFMediaType> ao; MFCreateMediaType(&ao);
        ao->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        ao->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
        ao->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        ao->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, A_RATE);
        ao->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, A_CH);
        ao->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 1);
        ao->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 16000);
        ao->SetUINT32(MF_MT_AAC_PAYLOAD_TYPE, 0);
        ao->SetUINT32(MF_MT_AAC_AUDIO_PROFILE_LEVEL_INDICATION, 0x29);
        hr = ao->SetBlob(MF_MT_USER_DATA, asc, 2); if (FAILED(hr)) return hr;
        hr = w->AddStream(ao.Get(), &as); if (FAILED(hr)) return hr;
        hr = w->SetInputMediaType(as, ao.Get(), nullptr); if (FAILED(hr)) return hr;
    } else {
        ComPtr<IMFMediaType> ao; MFCreateMediaType(&ao);
        ao->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        ao->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
        ao->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        ao->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, A_RATE);
        ao->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, A_CH);
        ao->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 24000);
        ao->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 1);
        ao->SetUINT32(MF_MT_AAC_PAYLOAD_TYPE, 0);
        ao->SetUINT32(MF_MT_AAC_AUDIO_PROFILE_LEVEL_INDICATION, 0x29);
        hr = w->AddStream(ao.Get(), &as); if (FAILED(hr)) return hr;
        ComPtr<IMFMediaType> ai; MFCreateMediaType(&ai);
        ai->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        ai->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
        ai->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        ai->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, A_RATE);
        ai->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, A_CH);
        ai->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, A_CH * 2);
        ai->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, A_RATE * A_CH * 2);
        hr = w->SetInputMediaType(as, ai.Get(), nullptr); if (FAILED(hr)) return hr;
    }

    hr = w->BeginWriting(); if (FAILED(hr)) return hr;
    const LONGLONG fd = 10000000LL / FPS;
    for (int i = 0; i < FPS * DUR_S; i++) {
        if (g_cancel.load()) return E_ABORT;
        hr = WriteBufSample(w.Get(), vs, nv12.data(), (DWORD)nv12.size(), i * fd, fd);
        if (FAILED(hr)) return hr;
    }
    if (passThrough) {
        if (varIdx >= g_varFrames.size() || g_varFrames[varIdx].empty()) return E_UNEXPECTED;
        const std::vector<BYTE>& va = g_varAac[varIdx];
        const std::vector<std::pair<DWORD,DWORD>>& vf = g_varFrames[varIdx];
        const LONGLONG adur = (LONGLONG)1024 * 10000000LL / A_RATE;
        LONGLONG atime = 0;
        for (size_t k = 0; k < vf.size(); k++) {
            if (g_cancel.load()) return E_ABORT;
            hr = WriteBufSample(w.Get(), as, va.data() + vf[k].first, vf[k].second, atime, adur);
            if (FAILED(hr)) return hr;
            atime += adur;
        }
    } else {
        const BYTE* pd = pcmSrc->data(); size_t plen = pcmSrc->size();
        const DWORD chunk = A_RATE * A_CH * 2 / 10;
        const LONGLONG bps = A_RATE * A_CH * 2;
        size_t apos = 0;
        while (apos < plen) {
            if (g_cancel.load()) return E_ABORT;
            DWORD n = (DWORD)min((size_t)chunk, plen - apos);
            hr = WriteBufSample(w.Get(), as, pd + apos, n,
                (LONGLONG)apos * 10000000LL / bps, (LONGLONG)n * 10000000LL / bps);
            if (FAILED(hr)) return hr;
            apos += n;
        }
    }
    return w->Finalize();
}
static HRESULT EncodeMp4(const std::wstring& out, const std::vector<BYTE>& nv12, size_t varIdx, const std::vector<BYTE>* customPcm) {
    // custom music: random slice already prepared by the caller
    if (customPcm && !customPcm->empty())
        return EncodeMp4Core(out, nv12, false, customPcm, 0);
    // built-in, fastest: pre-encoded segment passthrough
    if (varIdx < g_varFrames.size() && !g_varFrames[varIdx].empty()) {
        HRESULT hr = EncodeMp4Core(out, nv12, true, nullptr, varIdx);
        if (SUCCEEDED(hr)) return hr;
        DeleteFileW(out.c_str());
    }
    // fallback: random 5s window from decoded full track
    if (!g_bgPcmFull.empty()) {
        std::vector<BYTE> pcm; SlicePcm5s(g_bgPcmFull, pcm);
        return EncodeMp4Core(out, nv12, false, &pcm, 0);
    }
    return E_UNEXPECTED;
}

// ---------------- Native ZIP writer ----------------
static uint32_t g_crcTable[256]; static bool g_crcInit = false;
static void InitCRC() { for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : (c >> 1); g_crcTable[i] = c; } g_crcInit = true; }
static uint32_t CRC32(uint32_t crc, const BYTE* p, size_t n) { crc = ~crc; for (size_t i = 0; i < n; i++) crc = g_crcTable[(crc ^ p[i]) & 0xFF] ^ (crc >> 8); return ~crc; }
struct ZEnt { std::string name; uint32_t crc, size, offset; uint16_t t, d; };
static void put16(std::vector<BYTE>& v, uint16_t x) { v.push_back(x & 255); v.push_back((x >> 8) & 255); }
static void put32(std::vector<BYTE>& v, uint32_t x) { for (int i = 0; i < 4; i++) v.push_back((x >> (8 * i)) & 255); }
static void LocalHeader(std::vector<BYTE>& h, const ZEnt& e) {
    put32(h, 0x04034b50); put16(h, 20); put16(h, 0); put16(h, 0);
    put16(h, e.t); put16(h, e.d); put32(h, e.crc); put32(h, e.size); put32(h, e.size);
    put16(h, (uint16_t)e.name.size()); put16(h, 0);
}
static bool ZipAddFile(FILE* f, const std::wstring& path, const std::string& name, std::vector<ZEnt>& ents, uint16_t t, uint16_t d) {
    FILE* in = _wfopen(path.c_str(), L"rb"); if (!in) return false;
    ZEnt e; e.name = name; e.crc = 0; e.size = 0; e.t = t; e.d = d; e.offset = (uint32_t)_ftelli64(f);
    std::vector<BYTE> h; LocalHeader(h, e);
    fwrite(h.data(), 1, h.size(), f); fwrite(name.data(), 1, name.size(), f);
    BYTE buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) { e.crc = CRC32(e.crc, buf, n); e.size += (uint32_t)n; fwrite(buf, 1, n, f); }
    fclose(in);
    int64_t end = _ftelli64(f); _fseeki64(f, e.offset + 14, SEEK_SET);
    std::vector<BYTE> fix; put32(fix, e.crc); put32(fix, e.size); put32(fix, e.size);
    fwrite(fix.data(), 1, fix.size(), f); _fseeki64(f, end, SEEK_SET);
    ents.push_back(e); return true;
}
static bool ZipAddMem(FILE* f, const std::string& name, const std::string& data, std::vector<ZEnt>& ents, uint16_t t, uint16_t d) {
    ZEnt e; e.name = name; e.t = t; e.d = d; e.offset = (uint32_t)_ftelli64(f);
    e.crc = CRC32(0, (const BYTE*)data.data(), data.size()); e.size = (uint32_t)data.size();
    std::vector<BYTE> h; LocalHeader(h, e);
    fwrite(h.data(), 1, h.size(), f); fwrite(name.data(), 1, name.size(), f);
    fwrite(data.data(), 1, data.size(), f); ents.push_back(e); return true;
}
static bool SaveAllZip(const std::wstring& outZip) {
    if (!g_crcInit) InitCRC();
    FILE* f = _wfopen(outZip.c_str(), L"wb"); if (!f) return false;
    SYSTEMTIME st; GetLocalTime(&st);
    uint16_t dd = (uint16_t)(((st.wYear - 1980) << 9) | (st.wMonth << 5) | st.wDay);
    uint16_t dt = (uint16_t)((st.wHour << 11) | (st.wMinute << 5) | (st.wSecond / 2));
    std::vector<ZEnt> ents;
    for (size_t i = 0; i < g_videos.size(); i++) {
        char nm[64]; snprintf(nm, 64, "prayer_%03u.mp4", (unsigned)(i + 1));
        if (!ZipAddFile(f, g_videos[i], nm, ents, dt, dd)) { fclose(f); return false; }
    }
    std::wstring txt;
    for (size_t i = 0; i < g_videos.size(); i++) {
        wchar_t nm[64]; swprintf(nm, 64, L"prayer_%03u.mp4", (unsigned)(i + 1));
        txt += std::wstring(nm) + L"  |  " + g_lines[i] + L"\r\n";
    }
    ZipAddMem(f, "prayer_lines.txt", "\xEF\xBB\xBF" + ToUTF8(txt), ents, dt, dd);
    uint32_t cdOff = (uint32_t)_ftelli64(f);
    std::vector<BYTE> cd;
    for (auto& e : ents) {
        put32(cd, 0x02014b50); put16(cd, 20); put16(cd, 20); put16(cd, 0); put16(cd, 0);
        put16(cd, e.t); put16(cd, e.d); put32(cd, e.crc); put32(cd, e.size); put32(cd, e.size);
        put16(cd, (uint16_t)e.name.size()); put16(cd, 0); put16(cd, 0); put16(cd, 0); put16(cd, 0);
        put32(cd, 0); put32(cd, e.offset);
        cd.insert(cd.end(), e.name.begin(), e.name.end());
    }
    fwrite(cd.data(), 1, cd.size(), f);
    std::vector<BYTE> eo;
    put32(eo, 0x06054b50); put16(eo, 0); put16(eo, 0);
    put16(eo, (uint16_t)ents.size()); put16(eo, (uint16_t)ents.size());
    put32(eo, (uint32_t)cd.size()); put32(eo, cdOff); put16(eo, 0);
    fwrite(eo.data(), 1, eo.size(), f); fclose(f); return true;
}

// ---------------- Worker: parallel CPU pool with OOM-safe sequential retry ----------------
struct EncResult { std::wstring path; HRESULT hr = E_FAIL; };
static std::vector<EncResult> g_results;
static std::atomic<size_t> g_next(0);
static std::atomic<int> g_prog(0);

static unsigned PoolSize() {
    unsigned K = std::thread::hardware_concurrency();
    if (K < 2) K = 2; if (K > 8) K = 8;
    return K;
}
static void EncodeOne(size_t i) {
    Bitmap bmp(VID_W, VID_H, PixelFormat24bppRGB);
    const std::wstring* bgp = nullptr;
    if (g_bgMode == 2 && !g_bgPaths.empty() && !g_bgPick.empty())
        bgp = &g_bgPaths[g_bgPick[i % g_bgPick.size()] % g_bgPaths.size()];
    RenderPrayerFrame(g_lines[i], bmp, bgp);
    std::vector<BYTE> nv12; BitmapToNV12(bmp, nv12);
    wchar_t nm[64]; swprintf(nm, 64, L"\\prayer_%03u.mp4", (unsigned)(i + 1));
    std::wstring path = g_runDir + nm;
    HRESULT hr;
    if (!g_musicPath.empty() && !g_musicPcmFull.empty()) {
        std::vector<BYTE> pcm; SlicePcm5s(g_musicPcmFull, pcm);   // random window per video
        hr = EncodeMp4(path, nv12, 0, &pcm);
    } else {
        size_t vi = 0;
        if (!g_varValid.empty() && !g_varPick.empty())
            vi = g_varValid[g_varPick[i % g_varPick.size()] % g_varValid.size()];
        hr = EncodeMp4(path, nv12, vi, nullptr);
    }
    if (FAILED(hr)) { DeleteFileW(path.c_str()); g_results[i].hr = hr; g_results[i].path.clear(); }
    else { g_results[i].hr = S_OK; g_results[i].path = path; }
}
static void EncodeTask() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    GdiplusStartupInput gsi; ULONG_PTR gt = 0; GdiplusStartup(&gt, &gsi, nullptr);
    for (;;) {
        size_t i = g_next.fetch_add(1);
        if (i >= g_lines.size() || g_cancel.load()) break;
        EncodeOne(i);
        if (SUCCEEDED(g_results[i].hr)) {
            int d = ++g_prog;
            PostMessageW(g_hwnd, WM_APP_PROGRESS, (WPARAM)d, (LPARAM)g_total);
        }
    }
    if (gt) GdiplusShutdown(gt);
    CoUninitialize();
}
static void WorkerMain() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    GdiplusStartupInput gsi; ULONG_PTR gt = 0; GdiplusStartup(&gt, &gsi, nullptr);
    HRESULT mhr = MFStartup(MF_VERSION);
    if (FAILED(mhr)) { PostMessageW(g_hwnd, WM_APP_FAIL, (WPARAM)mhr, (LPARAM)0); if (gt) GdiplusShutdown(gt); CoUninitialize(); return; }
    if (!g_musicPath.empty()) {
        g_musicPcmFull.clear();
        if (FAILED(DecodeToPcm(g_musicPath, g_musicPcmFull)) || g_musicPcmFull.empty()) {
            PostMessageW(g_hwnd, WM_APP_FAIL, (WPARAM)MF_E_UNSUPPORTED_FORMAT, (LPARAM)0);
            MFShutdown(); if (gt) GdiplusShutdown(gt); CoUninitialize(); return;
        }
        g_customAudio = true;
    } else {
        g_customAudio = false;
        g_bgPcmFull.clear();
        if (!g_bgMp3.empty()) {
            std::wstring mp = g_baseDir + L"\\bg_src.mp3";
            HANDLE f = CreateFileW(mp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (f != INVALID_HANDLE_VALUE) { DWORD wr = 0; WriteFile(f, g_bgMp3.data(), (DWORD)g_bgMp3.size(), &wr, nullptr); CloseHandle(f); }
            DecodeToPcm(mp, g_bgPcmFull);
            DeleteFileW(mp.c_str());
        }
        if (g_varCount == 0 && g_bgPcmFull.empty()) {
            PostMessageW(g_hwnd, WM_APP_FAIL, (WPARAM)E_UNEXPECTED, (LPARAM)0);
            MFShutdown(); if (gt) GdiplusShutdown(gt); CoUninitialize(); return;
        }
    }
    g_results.assign(g_lines.size(), EncResult());
    g_next = 0; g_prog = 0;
    unsigned K = PoolSize();
    if ((int)K > g_total) K = (unsigned)g_total;
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < K; t++) pool.emplace_back(EncodeTask);
    for (auto& th : pool) th.join();
    for (size_t i = 0; i < g_results.size() && !g_cancel.load(); i++) {
        if (SUCCEEDED(g_results[i].hr)) continue;
        g_results[i].hr = E_FAIL;
        EncodeOne(i);
        if (SUCCEEDED(g_results[i].hr)) {
            int d = ++g_prog;
            PostMessageW(g_hwnd, WM_APP_PROGRESS, (WPARAM)d, (LPARAM)g_total);
        }
    }
    g_videos.clear();
    int fails = 0; HRESULT fh = E_FAIL; int fi = 0;
    for (size_t i = 0; i < g_results.size(); i++) {
        if (SUCCEEDED(g_results[i].hr)) g_videos.push_back(g_results[i].path);
        else { fails++; if (fh == E_FAIL) { fh = g_results[i].hr; fi = (int)i + 1; } }
    }
    if (fails > 0) PostMessageW(g_hwnd, WM_APP_FAIL, (WPARAM)fh, (LPARAM)fi);
    else PostMessageW(g_hwnd, WM_APP_DONE, (WPARAM)g_videos.size(), 0);
    MFShutdown();
    if (gt) GdiplusShutdown(gt);
    CoUninitialize();
}

// ---------------- UI: 1000x250 rounded bar - flat, dropdown menus ----------------
static const int UI_W = 1000, UI_H = 250;
static HBRUSH g_editBg = nullptr;
static bool g_canSave = false;
static int g_hover = 0, g_pressBtn = 0;
static bool g_tracking = false;
static int g_menuOpen = 0;    // 0 none, 1 background, 2 music
static std::wstring g_statusText = L"Ready - paste lines, set options, then Generate.";
static Color g_statusColor(255, 255, 255, 255);

struct UiRects { RectF dot, title, spec, minb, closeb, bord, edit, bgn, mus, gen, save, prog, row, summ, status; };
static UiRects ComputeUI() {
    UiRects u;
    u.dot    = RectF(Sf(16.f), Sf(26.f), Sf(12.f), Sf(12.f));
    u.title  = RectF(Sf(36.f), Sf(20.f), Sf(170.f), Sf(26.f));
    u.spec   = RectF(Sf(16.f), Sf(54.f), Sf(190.f), Sf(14.f));
    u.minb   = RectF(Sf(902.f), Sf(8.f), Sf(44.f), Sf(26.f));
    u.closeb = RectF(Sf(950.f), Sf(8.f), Sf(44.f), Sf(26.f));
    u.bord   = RectF(Sf(220.f), Sf(20.f), Sf(400.f), Sf(210.f));
    u.edit   = RectF(Sf(223.f), Sf(23.f), Sf(394.f), Sf(204.f));
    u.bgn    = RectF(Sf(634.f), Sf(40.f), Sf(170.f), Sf(36.f));
    u.mus    = RectF(Sf(816.f), Sf(40.f), Sf(170.f), Sf(36.f));
    u.gen    = RectF(Sf(634.f), Sf(86.f), Sf(220.f), Sf(44.f));
    u.save   = RectF(Sf(866.f), Sf(86.f), Sf(120.f), Sf(44.f));
    u.prog   = RectF(Sf(634.f), Sf(142.f), Sf(352.f), Sf(8.f));
    u.row    = RectF(Sf(634.f), Sf(158.f), Sf(352.f), Sf(14.f));
    u.summ   = RectF(Sf(634.f), Sf(180.f), Sf(352.f), Sf(14.f));
    u.status = RectF(Sf(634.f), Sf(202.f), Sf(352.f), Sf(16.f));
    return u;
}
static GraphicsPath* RoundRectPath(const RectF& r, REAL rad) {
    GraphicsPath* p = new GraphicsPath(); REAL d = rad * 2.f;
    if (d > r.Width) d = r.Width; if (d > r.Height) d = r.Height;
    if (d < 1.f) d = 1.f;
    p->AddArc(r.X, r.Y, d, d, 180.f, 90.f);
    p->AddArc(r.GetRight() - d, r.Y, d, d, 270.f, 90.f);
    p->AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0.f, 90.f);
    p->AddArc(r.X, r.GetBottom() - d, d, d, 90.f, 90.f);
    p->CloseFigure(); return p;
}
static void SetStatus(const std::wstring& t, Color c) { g_statusText = t; g_statusColor = c; InvalidateRect(g_hwnd, nullptr, FALSE); }
static RectF MenuRect(int menu) {
    UiRects u = ComputeUI();
    if (menu == 1) return RectF(u.bgn.X, u.bgn.GetBottom() + Sf(6.f), Sf(190.f), Sf(6.f + 3.f * 32.f + 6.f));
    if (menu == 2) return RectF(u.mus.GetRight() - Sf(190.f), u.mus.GetBottom() + Sf(6.f), Sf(190.f), Sf(6.f + 2.f * 32.f + 6.f));
    return RectF(0.f, 0.f, 0.f, 0.f);
}
static RectF MenuItemRect(int menu, int idx) {
    RectF m = MenuRect(menu);
    return RectF(m.X + Sf(6.f), m.Y + Sf(6.f) + (REAL)idx * Sf(32.f), m.Width - Sf(12.f), Sf(30.f));
}
static std::wstring BuildSummary() {
    std::wstring s = L"BG: ";
    if (g_bgMode == 2 && !g_bgPaths.empty()) s += std::to_wstring(g_bgPaths.size()) + L" images, random";
    else if (g_bgMode == 1) s += L"solid color";
    else s += L"black";
    s += L"   \u2022   Music: ";
    if (g_musicPath.empty()) s += L"built-in, random segments";
    else { const wchar_t* nm = wcsrchr(g_musicPath.c_str(), L'\\'); s += nm ? nm + 1 : g_musicPath.c_str(); }
    return s;
}

static void DrawVBtn(Graphics& g, const RectF& r, const wchar_t* label, bool enabled, bool hover, bool pressed, bool playIcon) {
    Color fill;
    if (!enabled)     fill = Color(255, 38, 38, 38);
    else if (pressed) fill = Color(255, 179, 18, 31);
    else if (hover)   fill = Color(255, 244, 47, 66);
    else              fill = Color(255, 225, 29, 46);
    SolidBrush br(fill);
    GraphicsPath* p = RoundRectPath(r, r.Height / 2.f);
    g.FillPath(&br, p);
    if (!enabled) { Pen pe(Color(255, 58, 58, 58), 1.f); g.DrawPath(&pe, p); }
    delete p;
    Color tc = enabled ? Color(255, 255, 255, 255) : Color(255, 107, 107, 107);
    SolidBrush tb(tc);
    Font f(&g_famBold[0], Sf(12.f), FontStyleRegular, UnitPixel);
    StringFormat sf; sf.SetAlignment(StringAlignmentNear); sf.SetLineAlignment(StringAlignmentCenter);
    RectF bb; g.MeasureString(label, -1, &f, PointF(0.f, 0.f), &sf, &bb);
    REAL iconW = Sf(13.f), gap = Sf(7.f);
    REAL x = r.X + (r.Width - (iconW + gap + bb.Width)) / 2.f, cy = r.Y + r.Height / 2.f;
    if (playIcon) {
        PointF pts[3] = { PointF(x, cy - Sf(6.5f)), PointF(x, cy + Sf(6.5f)), PointF(x + iconW, cy) };
        g.FillPolygon(&tb, pts, 3);
    } else {
        REAL sw = Sf(4.5f);
        g.FillRectangle(&tb, x + iconW / 2.f - sw / 2.f, cy - Sf(7.f), sw, Sf(8.f));
        PointF pts[3] = { PointF(x + iconW / 2.f - Sf(5.5f), cy + Sf(1.f)), PointF(x + iconW / 2.f + Sf(5.5f), cy + Sf(1.f)), PointF(x + iconW / 2.f, cy + Sf(6.5f)) };
        g.FillPolygon(&tb, pts, 3);
        g.FillRectangle(&tb, x, cy + Sf(8.5f), iconW, Sf(2.f));
    }
    g.DrawString(label, -1, &f, RectF(x + iconW + gap, r.Y, bb.Width + 4.f, r.Height), &sf, &tb);
}
static void DrawDropBtn(Graphics& g, const RectF& r, const wchar_t* label, bool hover, bool open) {
    GraphicsPath* p = RoundRectPath(r, Sf(9.f));
    SolidBrush fill(Color(255, open ? 38 : (hover ? 34 : 28), open ? 38 : (hover ? 34 : 28), open ? 38 : (hover ? 34 : 28)));
    g.FillPath(&fill, p);
    Pen bo(Color(255, open || hover ? 225 : 64, 29, open || hover ? 46 : 64), 1.f);
    g.DrawPath(&bo, p); delete p;
    Font f(&g_famBold[0], Sf(12.f), FontStyleRegular, UnitPixel);
    StringFormat sf; sf.SetAlignment(StringAlignmentNear); sf.SetLineAlignment(StringAlignmentCenter);
    SolidBrush white(Color(255, 255, 255, 255));
    g.DrawString(label, -1, &f, RectF(r.X + Sf(14.f), r.Y, r.Width - Sf(40.f), r.Height), &sf, &white);
    REAL cx2 = r.GetRight() - Sf(18.f), cy = r.Y + r.Height / 2.f;
    PointF pts[3] = { PointF(cx2 - Sf(4.5f), cy - Sf(2.5f)), PointF(cx2 + Sf(4.5f), cy - Sf(2.5f)), PointF(cx2, cy + Sf(3.5f)) };
    SolidBrush cb(Color(255, 225, 29, 46)); g.FillPolygon(&cb, pts, 3);
}
static void DrawMenu(Graphics& g, int menu) {
    RectF m = MenuRect(menu);
    GraphicsPath* p = RoundRectPath(m, Sf(10.f));
    SolidBrush pb(Color(255, 30, 30, 30)); g.FillPath(&pb, p);
    Pen bo(Color(255, 62, 62, 62), 1.f); g.DrawPath(&bo, p);
    delete p;
    int n = menu == 1 ? 3 : 2;
    Font f(&g_famBold[0], Sf(11.f), FontStyleRegular, UnitPixel);
    StringFormat sf; sf.SetAlignment(StringAlignmentNear); sf.SetLineAlignment(StringAlignmentCenter);
    for (int k = 0; k < n; k++) {
        RectF ir = MenuItemRect(menu, k);
        int id = 10 + (menu == 1 ? 0 : 3) + k;
        std::wstring label;
        if (id == 10) label = L"Add Images\u2026";
        else if (id == 11) label = L"Solid Color\u2026";
        else if (id == 12) label = L"Clear Background";
        else if (id == 13) label = L"Choose Music File\u2026";
        else label = g_musicPath.empty() ? L"\u2713 Built-in Music" : L"Built-in Music";
        if (g_hover == id) {
            GraphicsPath* ip = RoundRectPath(ir, Sf(8.f));
            SolidBrush hb(Color(255, 225, 29, 46)); g.FillPath(&hb, ip); delete ip;
        }
        SolidBrush tb(Color(255, 255, 255, 255));
        g.DrawString(label.c_str(), -1, &f, RectF(ir.X + Sf(12.f), ir.Y, ir.Width - Sf(16.f), ir.Height), &sf, &tb);
    }
}
static void DrawTitleBtn(Graphics& g, const RectF& r, bool isClose, bool hover) {
    if (hover) {
        Color hc = isClose ? Color(255, 225, 29, 46) : Color(255, 42, 42, 42);
        GraphicsPath* p = RoundRectPath(RectF(r.X + Sf(3.f), r.Y + Sf(2.f), r.Width - Sf(6.f), r.Height - Sf(4.f)), Sf(7.f));
        SolidBrush hb(hc); g.FillPath(&hb, p); delete p;
    }
    Pen icon(Color(255, 235, 235, 235), Sf(1.5f));
    REAL cx = r.X + r.Width / 2.f, cy = r.Y + r.Height / 2.f;
    if (isClose) {
        REAL s = Sf(4.5f);
        g.DrawLine(&icon, cx - s, cy - s, cx + s, cy + s);
        g.DrawLine(&icon, cx + s, cy - s, cx - s, cy + s);
    } else {
        REAL s = Sf(5.5f);
        g.DrawLine(&icon, cx - s, cy, cx + s, cy);
    }
}
static void PaintUI(HDC hdc) {
    RECT rc; GetClientRect(g_hwnd, &rc); int w = rc.right, h = rc.bottom;
    if (w < 8 || h < 8) return;
    Bitmap buf(w, h, PixelFormat32bppARGB);
    Graphics g(&buf);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    UiRects u = ComputeUI();

    SolidBrush bgB(Color(255, 16, 16, 16));
    g.FillRectangle(&bgB, 0, 0, w, h);

    // left identity zone
    SolidBrush red(Color(255, 225, 29, 46));
    g.FillEllipse(&red, u.dot.X, u.dot.Y, u.dot.Width, u.dot.Height);
    Font fT(&g_famBlack[0], Sf(15.f), FontStyleRegular, UnitPixel);
    SolidBrush white(Color(255, 255, 255, 255));
    StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(L"SHORTS GENERATOR", -1, &fT, u.title, &sfL, &white);
    Font fS(&g_famBold[0], Sf(9.5f), FontStyleRegular, UnitPixel);
    SolidBrush dim(Color(255, 155, 160, 166));
    g.DrawString(L"1080\u00D71920 \u2022 5s \u2022 H.264 \u2022 OFFLINE", -1, &fS, u.spec, &sfL, &dim);
    DrawTitleBtn(g, u.minb, false, g_hover == 7);
    DrawTitleBtn(g, u.closeb, true, g_hover == 8);

    // input card
    SolidBrush card(Color(255, 22, 22, 22));
    GraphicsPath* cp = RoundRectPath(u.bord, Sf(9.f)); g.FillPath(&card, cp); delete cp;
    Pen border(Color(255, 225, 29, 46), 1.f);
    GraphicsPath* bp = RoundRectPath(u.bord, Sf(9.f)); g.DrawPath(&border, bp); delete bp;

    // controls
    DrawDropBtn(g, u.bgn, L"Background", g_hover == 3, g_menuOpen == 1);
    DrawDropBtn(g, u.mus, L"Music", g_hover == 4, g_menuOpen == 2);
    DrawVBtn(g, u.gen, L"Generate Videos", !g_busy.load(), g_hover == 1, g_pressBtn == 1, true);
    DrawVBtn(g, u.save, L"Save All (ZIP)", g_canSave && !g_busy.load(), g_hover == 2, g_pressBtn == 2, false);

    // progress + rows
    GraphicsPath* tp = RoundRectPath(u.prog, u.prog.Height / 2.f);
    SolidBrush trk(Color(255, 31, 31, 31)); g.FillPath(&trk, tp); delete tp;
    float frac = g_total > 0 ? (float)g_done / (float)g_total : 0.f;
    if (frac > 0.f) {
        RectF fr = u.prog; fr.Width = max(u.prog.Width * frac, u.prog.Height);
        GraphicsPath* fp = RoundRectPath(fr, fr.Height / 2.f);
        SolidBrush pb(Color(255, 225, 29, 46)); g.FillPath(&pb, fp); delete fp;
    }
    wchar_t lt[96], rt[32];
    if (g_total > 0) { swprintf(lt, 96, L"Generated %d / %d videos", g_done, g_total); swprintf(rt, 32, L"%d%%", g_done * 100 / g_total); }
    else { wcscpy_s(lt, L"Waiting for generation"); wcscpy_s(rt, L"0%"); }
    Font fR(&g_famBold[0], Sf(10.f), FontStyleRegular, UnitPixel);
    SolidBrush rowC(Color(255, 235, 235, 235));
    StringFormat sfR; sfR.SetAlignment(StringAlignmentFar); sfR.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(lt, -1, &fR, u.row, &sfL, &rowC);
    g.DrawString(rt, -1, &fR, u.row, &sfR, &rowC);
    std::wstring summ = BuildSummary();
    g.DrawString(summ.c_str(), -1, &fR, u.summ, &sfL, &dim);
    Font fSt(&g_famBold[0], Sf(10.f), FontStyleRegular, UnitPixel);
    SolidBrush stB(g_statusColor);
    StringFormat sfE; sfE.SetTrimming(StringTrimmingEllipsisCharacter); sfE.SetFormatFlags(StringFormatFlagsNoWrap);
    g.DrawString(g_statusText.c_str(), -1, &fSt, u.status, &sfE, &stB);

    // dropdown on top
    if (g_menuOpen) DrawMenu(g, g_menuOpen);

    // flat outer border
    Pen ob(Color(255, 46, 46, 46), 1.f);
    GraphicsPath* wp = RoundRectPath(RectF(0.5f, 0.5f, (REAL)w - 1.f, (REAL)h - 1.f), Sf(20.f));
    g.DrawPath(&ob, wp); delete wp;

    Graphics scr(hdc); scr.DrawImage(&buf, 0, 0);
}

// ---------------- Option handlers ----------------
static void OnPickImages() {
    if (g_busy.load()) return;
    static std::vector<wchar_t> buf; buf.assign(65536, 0);
    OPENFILENAMEW ofn = { sizeof(ofn) };
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"Images\0*.jpg;*.jpeg;*.png;*.bmp;*.gif\0All files\0*.*\0";
    ofn.lpstrFile = buf.data(); ofn.nMaxFile = (DWORD)buf.size();
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = L"Select background image or images";
    if (!GetOpenFileNameW(&ofn)) return;
    std::vector<std::wstring> picks;
    const wchar_t* p = buf.data();
    if (p[wcslen(p) + 1] == 0) picks.push_back(p);
    else {
        std::wstring dir = p; p += dir.size() + 1;
        while (*p) { std::wstring f = p; picks.push_back(dir + L"\\" + f); p += f.size() + 1; }
    }
    int loaded = 0;
    for (size_t k = 0; k < picks.size(); k++) {
        Bitmap tmp(picks[k].c_str());
        if (tmp.GetLastStatus() != Ok || tmp.GetWidth() < 8 || tmp.GetHeight() < 8) continue;
        g_bgPaths.push_back(picks[k]);
        loaded++;
    }
    if (loaded > 0) {
        g_bgMode = 2;
        wchar_t s[160]; swprintf(s, 160, L"Background: %u image or images - each video randomly picks one.", (unsigned)g_bgPaths.size());
        SetStatus(s, Color(255, 255, 255, 255));
    } else SetStatus(L"No valid images could be loaded.", Color(255, 255, 82, 82));
}
static void OnPickColor() {
    if (g_busy.load()) return;
    static COLORREF cust[16] = {0};
    CHOOSECOLORW cc = { sizeof(cc) };
    cc.hwndOwner = g_hwnd;
    cc.rgbResult = RGB((BYTE)g_bgSolid.GetR(), (BYTE)g_bgSolid.GetG(), (BYTE)g_bgSolid.GetB());
    cc.lpCustColors = cust;
    cc.Flags = CC_RGBINIT | CC_FULLOPEN;
    if (!ChooseColorW(&cc)) return;
    g_bgSolid = Color(255, GetRValue(cc.rgbResult), GetGValue(cc.rgbResult), GetBValue(cc.rgbResult));
    g_bgMode = 1;
    SetStatus(L"Background: solid color - applied to every video.", Color(255, 255, 255, 255));
}
static void OnClearBackground() {
    if (g_busy.load()) return;
    g_bgPaths.clear(); g_bgPick.clear(); g_bgMode = 0;
    SetStatus(L"Background cleared - videos use pure black.", Color(255, 255, 255, 255));
}
static void OnPickMusic() {
    if (g_busy.load()) return;
    wchar_t file[MAX_PATH] = {0};
    OPENFILENAMEW ofn = { sizeof(ofn) };
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"Audio\0*.mp3;*.wav;*.m4a;*.wma\0All files\0*.*\0";
    ofn.lpstrFile = file; ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = L"Select background music";
    if (!GetOpenFileNameW(&ofn)) return;
    g_musicPath = file;
    const wchar_t* nm = wcsrchr(file, L'\\'); nm = nm ? nm + 1 : file;
    wchar_t s[256]; swprintf(s, 256, L"Music: %.60s - used for all videos.", nm);
    SetStatus(s, Color(255, 255, 255, 255));
}
static void OnBuiltInMusic() {
    if (g_busy.load()) return;
    g_musicPath.clear(); g_customAudio = false; g_musicPcmFull.clear();
    SetStatus(L"Music: built-in track restored.", Color(255, 255, 255, 255));
}
static void OnGenerate() {
    if (g_busy.load()) return;
    int len = GetWindowTextLengthW(g_edit);
    std::wstring text(len + 1, L'\0');
    GetWindowTextW(g_edit, &text[0], len + 1); text.resize(len);
    auto lines = SplitLines(text);
    if (lines.empty()) { SetStatus(L"Please type at least one prayer line first.", Color(255, 255, 200, 90)); return; }
    if (g_worker.joinable()) g_worker.join();
    g_lines = lines; g_videos.clear();
    g_runDir = g_baseDir + L"\\run_" + std::to_wstring(GetTickCount64());
    CreateDirectoryW(g_runDir.c_str(), nullptr);
    g_total = (int)lines.size(); g_done = 0; g_cancel = false; g_busy = true; g_canSave = false;
    g_bgPick.clear();
    if (g_bgMode == 2 && !g_bgPaths.empty()) {
        srand((unsigned)(GetTickCount64() & 0xFFFFFFFFu));
        g_bgPick.resize(lines.size());
        for (size_t i = 0; i < lines.size(); i++) g_bgPick[i] = (size_t)rand() % g_bgPaths.size();
    }
    g_varPick.clear();
    if (!g_varValid.empty()) {
        g_varPick.resize(lines.size());
        for (size_t i = 0; i < lines.size(); i++) g_varPick[i] = (size_t)rand() % g_varValid.size();
    }
    wchar_t s[160]; swprintf(s, 160, L"Generating %d videos with %u parallel encoders...", g_total, PoolSize());
    SetStatus(s, Color(255, 255, 255, 255));
    g_worker = std::thread(WorkerMain);
}
static void OnSave() {
    if (g_busy.load() || g_videos.empty()) { SetStatus(L"Generate videos first, then save.", Color(255, 255, 200, 90)); return; }
    wchar_t file[MAX_PATH] = L"Shorts-Generator-Videos.zip";
    OPENFILENAMEW ofn = { sizeof(ofn) };
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"ZIP archive\0*.zip\0All files\0*.*\0";
    ofn.lpstrFile = file; ofn.nMaxFile = MAX_PATH; ofn.lpstrDefExt = L"zip";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&ofn)) return;
    SetStatus(L"Saving ZIP...", Color(255, 255, 255, 255)); UpdateWindow(g_hwnd);
    if (SaveAllZip(file)) {
        wchar_t msg[160]; swprintf(msg, 160, L"Saved %u videos to ZIP.", (unsigned)g_videos.size());
        SetStatus(msg, Color(255, 90, 255, 140));
        MessageBoxW(g_hwnd, (std::wstring(msg) + L"\n\n" + file).c_str(), L"Shorts Generator", MB_OK | MB_ICONINFORMATION);
    } else SetStatus(L"Could not write the ZIP file.", Color(255, 255, 82, 82));
}
static int HitBtn(const POINT& pt) {
    UiRects u = ComputeUI();
    auto inR = [&](const RectF& r) {
        return pt.x >= (LONG)r.X && pt.x <= (LONG)r.GetRight() && pt.y >= (LONG)r.Y && pt.y <= (LONG)r.GetBottom();
    };
    if (inR(u.closeb)) return 8;
    if (inR(u.minb)) return 7;
    if (g_menuOpen) {
        int n = g_menuOpen == 1 ? 3 : 2;
        for (int k = 0; k < n; k++)
            if (inR(MenuItemRect(g_menuOpen, k))) return 10 + (g_menuOpen == 1 ? 0 : 3) + k;
        if (g_menuOpen == 1 && inR(u.bgn)) return 3;
        if (g_menuOpen == 2 && inR(u.mus)) return 4;
        return -1;
    }
    if (inR(u.bgn)) return 3;
    if (inR(u.mus)) return 4;
    if (inR(u.gen))  return g_busy.load() ? 0 : 1;
    if (inR(u.save)) return (g_canSave && !g_busy.load()) ? 2 : 0;
    return 0;
}
static LRESULT CALLBACK EditProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
    if (m == WM_CHAR && w == 1) return 0;
    if (m == WM_KEYDOWN && w == VK_RETURN) { PostMessageW(g_hwnd, WM_COMMAND, IDC_BTN_GEN, 0); return 0; }
    return CallWindowProcW(g_editOrig, h, m, w, l);
}
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        UiRects u = ComputeUI();
        int ex = (int)u.edit.X, ey = (int)u.edit.Y, ew = (int)u.edit.Width, eh = (int)u.edit.Height;
        g_edit = CreateWindowExW(0, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
            ex, ey, ew, eh, hwnd, (HMENU)IDC_EDIT, g_hInst, nullptr);
        SendMessageW(g_edit, WM_SETFONT, (WPARAM)g_editFont, TRUE);
        SendMessageW(g_edit, EM_SETLIMITTEXT, 0x7FFFFFFF, 0);
        SendMessageW(g_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(S(8), S(8)));
        HRGN rg = CreateRoundRectRgn(0, 0, ew + 1, eh + 1, S(7), S(7));
        SetWindowRgn(g_edit, rg, TRUE);
        g_editOrig = (WNDPROC)SetWindowLongPtrW(g_edit, GWLP_WNDPROC, (LONG_PTR)EditProc);
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)wParam;
        SetTextColor(dc, RGB(255, 255, 255));
        SetBkColor(dc, RGB(24, 24, 24));
        return (LRESULT)g_editBg;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_BTN_GEN) OnGenerate();
        else if (LOWORD(wParam) == IDC_BTN_SAVE) OnSave();
        return 0;
    case WM_MOUSEMOVE: {
        POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        int hb = HitBtn(pt); if (hb < 0) hb = 0;
        if (g_pressBtn == 0 && hb != g_hover) { g_hover = hb; InvalidateRect(hwnd, nullptr, FALSE); }
        SetCursor(LoadCursorW(nullptr, hb ? IDC_HAND : IDC_ARROW));
        if (!g_tracking) { TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 }; TrackMouseEvent(&tme); g_tracking = true; }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_tracking = false;
        if (g_pressBtn == 0 && g_hover != 0) { g_hover = 0; InvalidateRect(hwnd, nullptr, FALSE); }
        return 0;
    case WM_LBUTTONDOWN: {
        POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        int hb = HitBtn(pt);
        if (hb == -1) { g_menuOpen = 0; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (hb) { g_pressBtn = hb; g_hover = hb; SetCapture(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (g_menuOpen == 0) {
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(pt.x, pt.y));
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        if (g_pressBtn) {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            int hb = HitBtn(pt);
            int fire = g_pressBtn; g_pressBtn = 0; ReleaseCapture();
            InvalidateRect(hwnd, nullptr, FALSE);
            if (hb == fire || fire == 3 || fire == 4) {
                if (fire == 1) OnGenerate();
                else if (fire == 2) OnSave();
                else if (fire == 3) g_menuOpen = (g_menuOpen == 1) ? 0 : 1;
                else if (fire == 4) g_menuOpen = (g_menuOpen == 2) ? 0 : 2;
                else if (fire == 7) ShowWindow(hwnd, SW_MINIMIZE);
                else if (fire == 8) SendMessageW(hwnd, WM_CLOSE, 0, 0);
                else if (fire >= 10) {
                    g_menuOpen = 0;
                    if (fire == 10) OnPickImages();
                    else if (fire == 11) OnPickColor();
                    else if (fire == 12) OnClearBackground();
                    else if (fire == 13) OnPickMusic();
                    else if (fire == 14) OnBuiltInMusic();
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    }
    case WM_APP_PROGRESS:
        g_done = (int)wParam; g_total = (int)lParam;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_APP_DONE: {
        g_busy = false; if (g_worker.joinable()) g_worker.join();
        g_canSave = g_videos.size() > 0;
        wchar_t s[160]; swprintf(s, 160, L"Done! %u videos generated - click Save All ZIP.", (unsigned)wParam);
        SetStatus(s, Color(255, 90, 255, 140));
        return 0;
    }
    case WM_APP_FAIL: {
        g_busy = false; if (g_worker.joinable()) g_worker.join();
        g_canSave = g_videos.size() > 0;
        wchar_t s[256];
        if (g_customAudio)
            swprintf(s, 256, L"Custom music failed 0x%08X. Custom music needs Windows 8+. Built-in music works everywhere.", (unsigned)wParam);
        else if (wParam == (WPARAM)MF_E_UNSUPPORTED_FORMAT)
            swprintf(s, 256, L"Could not decode the selected music file. Try MP3 or WAV.");
        else
            swprintf(s, 256, L"Encoder error 0x%08X on video %d. Completed videos can still be saved.", (unsigned)wParam, (int)lParam);
        SetStatus(s, Color(255, 255, 82, 82));
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd, &ps);
        PaintUI(dc);
        EndPaint(hwnd, &ps); return 0;
    }
    case WM_CLOSE:
        if (g_busy.load()) { g_cancel = true; if (g_worker.joinable()) g_worker.join(); g_busy = false; }
        DestroyWindow(hwnd); return 0;
    case WM_DESTROY:
        DeleteTree(g_baseDir);
        if (g_editFont) DeleteObject(g_editFont);
        if (g_editBg) DeleteObject(g_editBg);
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    g_hInst = hInstance;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    HRESULT mhr = MFStartup(MF_VERSION);
    GdiplusStartupInput gsi; GdiplusStartup(&g_gdip, &gsi, nullptr);
    HDC sdc = GetDC(nullptr); g_dpi = GetDeviceCaps(sdc, LOGPIXELSX); ReleaseDC(nullptr, sdc);
    if (!InitAssetsAndFonts()) { MessageBoxW(nullptr, L"Failed to initialize bundled fonts and assets.", L"Shorts Generator", MB_ICONERROR); return 1; }
    if (FAILED(mhr)) MessageBoxW(nullptr, L"Media Foundation is unavailable.", L"Shorts Generator", MB_ICONWARNING);
    g_editFont = CreateFontW(-S(14), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
        OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, L"Poppins");
    g_editBg = CreateSolidBrush(RGB(24, 24, 24));
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc; wc.hInstance = hInstance;
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_APPICON));
    wc.hIconSm = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON, 16, 16, 0);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"ShortsGeneratorWnd";
    RegisterClassExW(&wc);
    int ww = S(UI_W), wh = S(UI_H);
    g_hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"Shorts Generator",
        WS_POPUP | WS_CLIPCHILDREN,
        (GetSystemMetrics(SM_CXSCREEN) - ww) / 2, (GetSystemMetrics(SM_CYSCREEN) - wh) / 2,
        ww, wh, nullptr, nullptr, hInstance, nullptr);
    if (!g_hwnd) return 1;
    HRGN wr = CreateRoundRectRgn(0, 0, ww, wh, S(20), S(20));
    SetWindowRgn(g_hwnd, wr, TRUE);
    ShowWindow(g_hwnd, nCmdShow); UpdateWindow(g_hwnd); SetFocus(g_edit);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (!IsDialogMessageW(g_hwnd, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    if (SUCCEEDED(mhr)) MFShutdown();
    CoUninitialize();
    return 0;
}
