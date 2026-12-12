#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwctype>

#include "resource.h"

#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"advapi32.lib")

using namespace Gdiplus;
typedef std::wstring W;
typedef std::vector<W> VW;

static const wchar_t* APP_TITLE = L"Shorts Generator";
static const wchar_t* HEADING   = L"TODAY PRAYER";
static const int VID_W = 1080, VID_H = 1920;
static const float WRAP_X = 200.f, WRAP_Y = 300.f, WRAP_W = 680.f, WRAP_H = 1320.f;
static const float HEAD_H = 200.f, PRAY_H = 720.f, GAP = 60.f;
static const float HEAD_Y = WRAP_Y + (WRAP_H - (HEAD_H + GAP + PRAY_H)) * 0.5f;
static const float PRAY_Y = HEAD_Y + HEAD_H + GAP;

#define WM_UPD_PROG  (WM_USER+1)
#define WM_UPD_STAT  (WM_USER+2)
#define WM_DONE      (WM_USER+3)
#define WM_READY     (WM_USER+4)

static HINSTANCE g_hInst = nullptr;
static HWND g_hWnd=nullptr, g_hEdit=nullptr, g_hProg=nullptr, g_hStatus=nullptr;
static HWND g_hGen=nullptr, g_hSave=nullptr, g_hOpen=nullptr, g_hClear=nullptr;
static ULONG_PTR g_gdi = 0;
static PrivateFontCollection g_fcB, g_fcD;
static FontFamily g_famB[1], g_famD[1];
static INT g_nB=0, g_nD=0;
static W g_base, g_ffmpeg, g_bgmp3, g_outDir;
static std::atomic<bool> g_ready(false), g_running(false), g_cancel(false);
static std::atomic<int> g_done(0), g_total(0);
static VW g_videos;
static std::mutex g_vmtx, g_smtx;
static W g_status = L"Preparing...";

static W Jn(const W& a, const W& b){
    if(a.empty()) return b;
    if(a.back()==L'\\'||a.back()==L'/') return a+b;
    return a+L"\\"+b;
}
static bool Fex(const W& p){
    DWORD a=GetFileAttributesW(p.c_str());
    return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_DIRECTORY);
}
static bool Mkd(const W& p){
    return CreateDirectoryW(p.c_str(),nullptr)||GetLastError()==ERROR_ALREADY_EXISTS;
}
static W Trm(const W& s){
    size_t a=0,b=s.size();
    while(a<b&&iswspace(s[a]))++a;
    while(b>a&&iswspace(s[b-1]))--b;
    return s.substr(a,b-a);
}
static VW Lns(const W& s){
    VW o; W c;
    for(wchar_t ch:s){
        if(ch==L'\n'){W t=Trm(c);if(!t.empty())o.push_back(t);c.clear();}
        else if(ch!=L'\r') c+=ch;
    }
    W t=Trm(c); if(!t.empty())o.push_back(t);
    return o;
}
static W Pad(int n,int w){
    W s=std::to_wstring(n);
    while((int)s.size()<w) s=L"0"+s;
    return s;
}
static void SStat(const W& s){ std::lock_guard<std::mutex> lk(g_smtx); g_status=s; }
static W GStat(){ std::lock_guard<std::mutex> lk(g_smtx); return g_status; }

static bool XRes(int id, const W& path){
    HRSRC hr=FindResourceW(g_hInst,MAKEINTRESOURCEW(id),RT_RCDATA);
    if(!hr) return false;
    HGLOBAL hg=LoadResource(g_hInst,hr);
    if(!hg) return false;
    DWORD sz=SizeofResource(g_hInst,hr);
    const void* d=LockResource(hg);
    if(!d||!sz) return false;
    HANDLE h=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE) return false;
    DWORD w=0; BOOL ok=WriteFile(h,d,sz,&w,nullptr);
    CloseHandle(h);
    return ok&&w==sz;
}


/* ── load a font from an RCDATA resource into a PrivateFontCollection ── */
static bool LoadFontRes(int resId, PrivateFontCollection& fc, const wchar_t* tag) {
    HRSRC hr = FindResourceW(g_hInst, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hr) return false;
    HGLOBAL hg = LoadResource(g_hInst, hr);
    if (!hg) return false;
    DWORD sz = SizeofResource(g_hInst, hr);
    const void* d = LockResource(hg);
    if (!d || sz < 100) return false;
    Status s = fc.AddMemoryFont(d, (INT)sz);
    return s == Ok;
}

/* load one font from an RCDATA resource into a PrivateFontCollection */
static bool LoadFontRes(int resId, PrivateFontCollection& fc) {
    HRSRC hr = FindResourceW(g_hInst, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hr) return false;
    HGLOBAL hg = LoadResource(g_hInst, hr);
    if (!hg) return false;
    DWORD sz = SizeofResource(g_hInst, hr);
    const void* d = LockResource(hg);
    if (!d || sz < 100) return false;
    return fc.AddMemoryFont(d, (INT)sz) == Ok;
}

static bool LoadFonts() {
    if (!LoadFontRes(IDR_FONT_BLACK, g_fcB)) return false;
    if (!LoadFontRes(IDR_FONT_BOLD,  g_fcD)) return false;
    g_fcB.GetFamilies(1, g_famB, &g_nB);
    g_fcD.GetFamilies(1, g_famD, &g_nD);
    return g_nB >= 1 && g_nD >= 1;
}

static bool PngClsid(CLSID* c){
    UINT n=0,sz=0;
    GetImageEncodersSize(&n,&sz);
    if(!sz) return false;
    std::vector<BYTE> buf(sz);
    ImageCodecInfo* info=(ImageCodecInfo*)buf.data();
    GetImageEncoders(n,sz,info);
    for(UINT i=0;i<n;i++)
        if(wcscmp(info[i].MimeType,L"image/png")==0){*c=info[i].Clsid;return true;}
    return false;
}

static float FitSz(Graphics& g, FontFamily* fm, const W& txt, float mw, float mh, bool wrap){
    StringFormat sf;
    sf.SetAlignment(StringAlignmentCenter);
    sf.SetLineAlignment(StringAlignmentCenter);
    if(wrap) sf.SetFormatFlags(StringFormatFlagsLineLimit);
    else     sf.SetFormatFlags(StringFormatFlagsNoWrap);
    float lo=4.f, hi=200.f, best=lo;
    for(int i=0;i<20;i++){
        float mid=(lo+hi)*.5f;
        Font f(fm,mid,FontStyleRegular,UnitPixel);
        RectF lay(0,0,mw,wrap?mh:10000.f);
        RectF bb;
        g.MeasureString(txt.c_str(),-1,&f,lay,&sf,&bb);
        if(bb.Width<=mw&&bb.Height<=mh){best=mid;lo=mid;}else hi=mid;
    }
    return best;
}

static bool Render(const W& line, const W& png, W& err){
    Bitmap bmp(VID_W,VID_H,PixelFormat32bppARGB);
    Graphics g(&bmp);
    g.Clear(Color(255,0,0,0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    SolidBrush wh(Color(255,255,255,255));
    StringFormat sf;
    sf.SetAlignment(StringAlignmentCenter);
    sf.SetLineAlignment(StringAlignmentCenter);
    if(g_nB>=1){
        float hs=FitSz(g,&g_famB[0],HEADING,WRAP_W-8,HEAD_H-8,false);
        Font hf(&g_famB[0],hs,FontStyleRegular,UnitPixel);
        g.DrawString(HEADING,-1,&hf,RectF(WRAP_X,HEAD_Y,WRAP_W,HEAD_H),&sf,&wh);
    }
    if(g_nD>=1){
        StringFormat sw;
        sw.SetAlignment(StringAlignmentCenter);
        sw.SetLineAlignment(StringAlignmentCenter);
        sw.SetFormatFlags(StringFormatFlagsLineLimit);
        float ps=FitSz(g,&g_famD[0],line,WRAP_W-8,PRAY_H-8,true);
        Font pf(&g_famD[0],ps,FontStyleRegular,UnitPixel);
        g.DrawString(line.c_str(),-1,&pf,RectF(WRAP_X,PRAY_Y,WRAP_W,PRAY_H),&sw,&wh);
    }
    CLSID pc;
    if(!PngClsid(&pc)){err=L"No PNG encoder";return false;}
    if(bmp.Save(png.c_str(),&pc,nullptr)!=Ok){err=L"PNG save failed";return false;}
    return true;
}

static bool RunFF(const W& cmd, W& err){
    STARTUPINFOW si={sizeof(si)};
    si.dwFlags=STARTF_USESHOWWINDOW; si.wShowWindow=SW_HIDE;
    PROCESS_INFORMATION pi={};
    W c=cmd;
    if(!CreateProcessW(nullptr,&c[0],nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){
        err=L"CreateProcess failed"; return false;
    }
    WaitForSingleObject(pi.hProcess,120000);
    DWORD ec=1; GetExitCodeProcess(pi.hProcess,&ec);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    if(ec!=0){err=L"ffmpeg exit "+std::to_wstring(ec);return false;}
    return true;
}

static bool Encode(const W& png, const W& out, W& err){
    W cmd=L"\""+g_ffmpeg+L"\" -y -hide_banner -loglevel error "
          L"-loop 1 -framerate 30 -i \""+png+L"\" "
          L"-stream_loop -1 -i \""+g_bgmp3+L"\" "
          L"-t 5 -c:v libx264 -preset medium -tune stillimage -profile:v high -level 4.0 "
          L"-pix_fmt yuv420p -r 30 -g 60 -c:a aac -b:a 192k -ar 44100 -ac 2 "
          L"-movflags +faststart \""+out+L"\"";
    return RunFF(cmd,err);
}

static uint32_t crc_t[256]; static bool crc_ok=false;
static void CrcInit(){
    for(uint32_t i=0;i<256;i++){uint32_t c=i;for(int j=0;j<8;j++)c=(c&1)?(0xEDB88320^(c>>1)):(c>>1);crc_t[i]=c;}
    crc_ok=true;
}
static uint32_t Crc32(const void* d,size_t n){
    if(!crc_ok)CrcInit();
    uint32_t c=0xFFFFFFFF;const uint8_t*p=(const uint8_t*)d;
    for(size_t i=0;i<n;i++)c=crc_t[(c^p[i])&0xFF]^(c>>8);
    return c^0xFFFFFFFF;
}
static void W16(std::vector<uint8_t>&v,uint16_t x){v.push_back(x&0xFF);v.push_back((x>>8)&0xFF);}
static void W32(std::vector<uint8_t>&v,uint32_t x){for(int i=0;i<4;i++){v.push_back(x&0xFF);x>>=8;}}

static bool MkZip(const VW& flist, const W& zpath, W& err){
    HANDLE hz=CreateFileW(zpath.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(hz==INVALID_HANDLE_VALUE){err=L"Cannot create ZIP";return false;}
    struct Ent{std::string nm;uint32_t crc,sz,off;};
    std::vector<Ent> ents;
    uint32_t off=0;
    for(auto&fp:flist){
        HANDLE hf=CreateFileW(fp.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        if(hf==INVALID_HANDLE_VALUE) continue;
        DWORD fsz=GetFileSize(hf,nullptr);
        std::vector<uint8_t> buf(fsz);
        DWORD rd=0; ReadFile(hf,buf.data(),fsz,&rd,nullptr); CloseHandle(hf);
        W fn=fp.substr(fp.find_last_of(L"\\/")+1);
        std::string na(fn.begin(),fn.end());
        uint32_t crc=Crc32(buf.data(),buf.size());
        std::vector<uint8_t> lh;
        W32(lh,0x04034b50); W16(lh,20); W16(lh,0); W16(lh,0);
        W16(lh,0); W16(lh,0x21); W32(lh,crc);
        W32(lh,(uint32_t)buf.size()); W32(lh,(uint32_t)buf.size());
        W16(lh,(uint16_t)na.size()); W16(lh,0);
        lh.insert(lh.end(),na.begin(),na.end());
        DWORD w=0;
        WriteFile(hz,lh.data(),(DWORD)lh.size(),&w,nullptr);
        WriteFile(hz,buf.data(),(DWORD)buf.size(),&w,nullptr);
        ents.push_back({na,crc,(uint32_t)buf.size(),off});
        off+=(uint32_t)lh.size()+(uint32_t)buf.size();
    }
    uint32_t cdOff=off, cdSz=0;
    for(auto&e:ents){
        std::vector<uint8_t> cd;
        W32(cd,0x02014b50); W16(cd,20); W16(cd,20); W16(cd,0); W16(cd,0);
        W16(cd,0); W16(cd,0x21); W32(cd,e.crc);
        W32(cd,e.sz); W32(cd,e.sz);
        W16(cd,(uint16_t)e.nm.size()); W16(cd,0); W16(cd,0);
        W16(cd,0); W16(cd,0); W32(cd,0); W32(cd,e.off);
        cd.insert(cd.end(),e.nm.begin(),e.nm.end());
        DWORD w=0; WriteFile(hz,cd.data(),(DWORD)cd.size(),&w,nullptr);
        cdSz+=(uint32_t)cd.size();
    }
    std::vector<uint8_t> ecd;
    W32(ecd,0x06054b50); W16(ecd,0); W16(ecd,0);
    W16(ecd,(uint16_t)ents.size()); W16(ecd,(uint16_t)ents.size());
    W32(ecd,cdSz); W32(ecd,cdOff); W16(ecd,0);
    DWORD w=0; WriteFile(hz,ecd.data(),(DWORD)ecd.size(),&w,nullptr);
    CloseHandle(hz);
    return true;
}

static W TS(){
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t b[64];
    swprintf_s(b,L"%04d%02d%02d_%02d%02d%02d",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond);
    return W(b);
}

static void Worker(VW lines){
    g_running=true; g_done=0; g_total=(int)lines.size();
    W sdir=Jn(g_outDir,L"session_"+TS());
    Mkd(sdir);
    for(int i=0;i<(int)lines.size();i++){
        if(g_cancel) break;
        SStat(L"Rendering "+std::to_wstring(i+1)+L"/"+std::to_wstring(g_total));
        PostMessageW(g_hWnd,WM_UPD_STAT,0,0);
        W png=Jn(g_base,L"frame.png"), e;
        if(!Render(lines[i],png,e)){SStat(L"Error: "+e);break;}
        W vid=Jn(sdir,L"video_"+Pad(i+1,3)+L".mp4");
        SStat(L"Encoding "+std::to_wstring(i+1)+L"/"+std::to_wstring(g_total));
        PostMessageW(g_hWnd,WM_UPD_STAT,0,0);
        if(!Encode(png,vid,e)){SStat(L"Error: "+e);DeleteFileW(png.c_str());break;}
        DeleteFileW(png.c_str());
        {std::lock_guard<std::mutex> lk(g_vmtx); g_videos.push_back(vid);}
        g_done=i+1;
        PostMessageW(g_hWnd,WM_UPD_PROG,0,0);
    }
    g_running=false;
    PostMessageW(g_hWnd,WM_DONE,0,0);
}

static COLORREF BtnColor(int id){
    switch(id){
        case IDC_GEN:   return RGB(0,180,120);
        case IDC_SAVE:  return RGB(220,60,120);
        case IDC_OPEN:  return RGB(100,60,220);
        case IDC_CLEAR: return RGB(80,80,100);
    }
    return RGB(60,60,80);
}
static const wchar_t* BtnText(int id){
    switch(id){
        case IDC_GEN:   return g_running.load()?L"CANCEL":L"GENERATE VIDEOS";
        case IDC_SAVE:  return L"SAVE ZIP";
        case IDC_OPEN:  return L"OPEN FOLDER";
        case IDC_CLEAR: return L"CLEAR";
    }
    return L"";
}

static LRESULT CALLBACK WndProc(HWND hw,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:{
        g_hWnd=hw;
        RECT rc; GetClientRect(hw,&rc);
        int Wd=rc.right, Hh=rc.bottom;
        g_hEdit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",
            WS_CHILD|WS_VISIBLE|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,
            20,60,Wd-40,Hh-200,hw,(HMENU)IDC_EDIT,g_hInst,nullptr);
        SendMessageW(g_hEdit,EM_SETLIMITTEXT,0x7FFFFFFF,0);
        int by=Hh-120, bw=(Wd-100)/4;
        g_hGen  =CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,20,          by,bw,44,hw,(HMENU)IDC_GEN,  g_hInst,nullptr);
        g_hSave =CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,20+bw+20,    by,bw,44,hw,(HMENU)IDC_SAVE, g_hInst,nullptr);
        g_hOpen =CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,20+2*(bw+20),by,bw,44,hw,(HMENU)IDC_OPEN, g_hInst,nullptr);
        g_hClear=CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,20+3*(bw+20),by,bw,44,hw,(HMENU)IDC_CLEAR,g_hInst,nullptr);
        g_hProg=CreateWindowExW(0,PROGRESS_CLASSW,L"",WS_CHILD|WS_VISIBLE,20,Hh-60,Wd-40,20,hw,(HMENU)IDC_PROG,g_hInst,nullptr);
        SendMessageW(g_hProg,PBM_SETRANGE,0,MAKELPARAM(0,100));
        g_hStatus=CreateWindowExW(0,L"STATIC",L"Preparing...",WS_CHILD|WS_VISIBLE|SS_LEFT,20,Hh-34,Wd-40,20,hw,(HMENU)IDC_STATUS,g_hInst,nullptr);
        return 0;
    }
    case WM_PAINT:{
        PAINTSTRUCT ps; HDC dc=BeginPaint(hw,&ps);
        RECT rc; GetClientRect(hw,&rc);
        HDC mem=CreateCompatibleDC(dc);
        HBITMAP bm=CreateCompatibleBitmap(dc,rc.right,rc.bottom);
        HGDIOBJ ob=SelectObject(mem,bm);
        for(int y=0;y<rc.bottom;y++){
            float t=(float)y/rc.bottom;
            int r=(int)(25+15*t), g=(int)(15+10*t), b=(int)(50+20*t);
            HPEN p=CreatePen(PS_SOLID,1,RGB(r,g,b));
            HPEN op=(HPEN)SelectObject(mem,p);
            MoveToEx(mem,0,y,nullptr); LineTo(mem,rc.right,y);
            SelectObject(mem,op); DeleteObject(p);
        }
        SetBkMode(mem,TRANSPARENT);
        SetTextColor(mem,RGB(255,255,255));
        HFONT hf=CreateFontW(-28,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        HFONT of=(HFONT)SelectObject(mem,hf);
        RECT tr={10,10,rc.right,50};
        DrawTextW(mem,APP_TITLE,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        SelectObject(mem,of); DeleteObject(hf);
        BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY);
        SelectObject(mem,ob); DeleteObject(bm); DeleteDC(mem);
        EndPaint(hw,&ps);
        return 0;
    }
    case WM_DRAWITEM:{
        DRAWITEMSTRUCT* di=(DRAWITEMSTRUCT*)lp;
        RECT r=di->rcItem; HDC dc=di->hDC;
        bool pressed=(di->itemState&ODS_SELECTED)!=0;
        bool disabled=(di->itemState&ODS_DISABLED)!=0;
        COLORREF c=BtnColor(di->CtlID);
        if(pressed) c=RGB(GetRValue(c)*3/4,GetGValue(c)*3/4,GetBValue(c)*3/4);
        if(disabled) c=RGB(60,60,70);
        HBRUSH br=CreateSolidBrush(c); FillRect(dc,&r,br); DeleteObject(br);
        HPEN pn=CreatePen(PS_SOLID,2,RGB(255,255,255));
        HPEN op2=(HPEN)SelectObject(dc,pn);
        HBRUSH ob2=(HBRUSH)SelectObject(dc,GetStockObject(NULL_BRUSH));
        RoundRect(dc,r.left,r.top,r.right,r.bottom,10,10);
        SelectObject(dc,op2); SelectObject(dc,ob2); DeleteObject(pn);
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,disabled?RGB(120,120,130):RGB(255,255,255));
        HFONT hf2=CreateFontW(-16,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        HFONT of2=(HFONT)SelectObject(dc,hf2);
        DrawTextW(dc,BtnText(di->CtlID),-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        SelectObject(dc,of2); DeleteObject(hf2);
        return TRUE;
    }
    case WM_CTLCOLORSTATIC:{
        HDC dc=(HDC)wp;
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,RGB(200,200,220));
        return (LRESULT)GetStockObject(NULL_BRUSH);
    }
    case WM_CTLCOLOREDIT:{
        HDC dc=(HDC)wp;
        SetBkColor(dc,RGB(30,25,50));
        SetTextColor(dc,RGB(255,255,255));
        static HBRUSH hb=CreateSolidBrush(RGB(30,25,50));
        return (LRESULT)hb;
    }
    case WM_COMMAND:{
        int id=LOWORD(wp);
        if(id==IDC_GEN){
            if(g_running){g_cancel=true;return 0;}
            if(!g_ready){MessageBoxW(hw,L"Engine still loading...",APP_TITLE,MB_ICONINFORMATION);return 0;}
            int n=GetWindowTextLengthW(g_hEdit);
            if(n==0){MessageBoxW(hw,L"Enter at least one prayer line.",APP_TITLE,MB_ICONINFORMATION);return 0;}
            W txt(n+1,0); GetWindowTextW(g_hEdit,&txt[0],n+1); txt.resize(n);
            VW lines=Lns(txt);
            if(lines.empty()){MessageBoxW(hw,L"No valid lines found.",APP_TITLE,MB_ICONINFORMATION);return 0;}
            g_cancel=false;
            {std::lock_guard<std::mutex> lk(g_vmtx); g_videos.clear();}
            std::thread(Worker,lines).detach();
        }
        else if(id==IDC_SAVE){
            VW vids; {std::lock_guard<std::mutex> lk(g_vmtx); vids=g_videos;}
            if(vids.empty()){MessageBoxW(hw,L"No videos yet.",APP_TITLE,MB_ICONINFORMATION);return 0;}
            wchar_t fn[MAX_PATH]=L"ShortsGenerator_Videos.zip";
            OPENFILENAMEW ofn={sizeof(ofn)};
            ofn.hwndOwner=hw;
            ofn.lpstrFilter=L"ZIP Files (*.zip)\0*.zip\0";
            ofn.lpstrFile=fn; ofn.nMaxFile=MAX_PATH;
            ofn.Flags=OFN_OVERWRITEPROMPT;
            ofn.lpstrDefExt=L"zip";
            if(GetSaveFileNameW(&ofn)){
                W e;
                if(MkZip(vids,fn,e)) MessageBoxW(hw,L"ZIP saved!",APP_TITLE,MB_ICONINFORMATION);
                else MessageBoxW(hw,e.c_str(),APP_TITLE,MB_ICONERROR);
            }
        }
        else if(id==IDC_OPEN){
            if(!g_outDir.empty()) ShellExecuteW(hw,L"open",g_outDir.c_str(),nullptr,nullptr,SW_SHOW);
        }
        else if(id==IDC_CLEAR){
            if(!g_running) SetWindowTextW(g_hEdit,L"");
        }
        return 0;
    }
    case WM_UPD_PROG:{
        int t=g_total.load(), d=g_done.load();
        if(t>0) SendMessageW(g_hProg,PBM_SETPOS,(WPARAM)(d*100/t),0);
        return 0;
    }
    case WM_UPD_STAT:{ SetWindowTextW(g_hStatus,GStat().c_str()); return 0; }
    case WM_DONE:{
        int d=g_done.load(), t=g_total.load();
        W msg=L"Done! "+std::to_wstring(d)+L"/"+std::to_wstring(t)+L" videos generated.";
        SStat(msg); SetWindowTextW(g_hStatus,msg.c_str());
        MessageBoxW(hw,msg.c_str(),APP_TITLE,MB_ICONINFORMATION);
        InvalidateRect(hw,nullptr,TRUE);
        return 0;
    }
    case WM_READY:{
        g_ready=true;
        SStat(L"Ready — paste prayer lines and press GENERATE");
        SetWindowTextW(g_hStatus,GStat().c_str());
        return 0;
    }
    case WM_SIZE:{
        RECT rc; GetClientRect(hw,&rc);
        int Wd=rc.right, Hh=rc.bottom;
        MoveWindow(g_hEdit,20,60,Wd-40,Hh-200,TRUE);
        int by=Hh-120, bw=(Wd-100)/4;
        MoveWindow(g_hGen,  20,          by,bw,44,TRUE);
        MoveWindow(g_hSave, 20+bw+20,    by,bw,44,TRUE);
        MoveWindow(g_hOpen, 20+2*(bw+20),by,bw,44,TRUE);
        MoveWindow(g_hClear,20+3*(bw+20),by,bw,44,TRUE);
        MoveWindow(g_hProg,20,Hh-60,Wd-40,20,TRUE);
        MoveWindow(g_hStatus,20,Hh-34,Wd-40,20,TRUE);
        InvalidateRect(hw,nullptr,TRUE);
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hw,msg,wp,lp);
}

int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,LPWSTR,int nShow){
    g_hInst=hi;
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    INITCOMMONCONTROLSEX icc={sizeof(icc),ICC_STANDARD_CLASSES|ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&icc);
    GdiplusStartupInput gsi;
    if(GdiplusStartup(&g_gdi,&gsi,nullptr)!=Ok) return 1;

    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH,tmp);
    g_base=Jn(tmp,L"ShortsGenerator"); Mkd(g_base);
    g_ffmpeg=Jn(g_base,L"ffmpeg.exe");
    g_bgmp3=Jn(g_base,L"bg.mp3");
    g_outDir=Jn(g_base,L"output"); Mkd(g_outDir);

    if(!XRes(IDR_FFMPEG,g_ffmpeg)){
        MessageBoxW(nullptr,L"Failed to extract ffmpeg.exe from EXE resources.",APP_TITLE,MB_ICONERROR);
        return 1;
    }
    if(!XRes(IDR_BGMP3,g_bgmp3)){
        MessageBoxW(nullptr,L"Failed to extract bg.mp3 from EXE resources.",APP_TITLE,MB_ICONERROR);
        return 1;
    }
    if(!LoadFonts()){
        MessageBoxW(nullptr,L"Failed to load embedded Poppins fonts.",APP_TITLE,MB_ICONERROR);
        return 1;
    }

    WNDCLASSEXW wc={sizeof(wc)};
    wc.style=CS_HREDRAW|CS_VREDRAW;
    wc.lpfnWndProc=WndProc;
    wc.hInstance=hi;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.hbrBackground=nullptr;
    wc.lpszClassName=L"SGWndClass";
    wc.hIcon=(HICON)LoadImageW(hi,MAKEINTRESOURCEW(IDI_ICON1),IMAGE_ICON,32,32,LR_DEFAULTCOLOR);
    wc.hIconSm=(HICON)LoadImageW(hi,MAKEINTRESOURCEW(IDI_ICON1),IMAGE_ICON,16,16,LR_DEFAULTCOLOR);
    RegisterClassExW(&wc);

    g_hWnd=CreateWindowExW(0,L"SGWndClass",APP_TITLE,WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,900,700,nullptr,nullptr,hi,nullptr);
    if(!g_hWnd) return 1;
    ShowWindow(g_hWnd,nShow); UpdateWindow(g_hWnd);
    PostMessageW(g_hWnd,WM_READY,0,0);

    MSG m;
    while(GetMessageW(&m,nullptr,0,0)>0){ TranslateMessage(&m); DispatchMessageW(&m); }
    GdiplusShutdown(g_gdi);
    return 0;
}
