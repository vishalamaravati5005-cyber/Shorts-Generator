#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <algorithm>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cwctype>
using std::min; using std::max;
#include <gdiplus.h>
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"ole32.lib")
using namespace Gdiplus;
typedef std::wstring W; typedef std::vector<W> VW;
static std::string U8(const W& w);
static bool g_head=false; static W g_dbg;
static void DBG(const W& m){ if(g_dbg.empty())return;
  W p=g_dbg+L"\\selftest.log";
  HANDLE h=CreateFileW(p.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  if(h==INVALID_HANDLE_VALUE)return; SetFilePointer(h,0,0,FILE_END);
  std::string s=U8(m)+"\r\n"; DWORD w; WriteFile(h,s.data(),(DWORD)s.size(),&w,0); CloseHandle(h);}
static std::string U8(const W& w);
static bool g_head=false; static W g_dbg;
static void DBG(const W& m){ if(g_dbg.empty())return;
  W p=g_dbg+L"\\selftest.log";
  HANDLE h=CreateFileW(p.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  if(h==INVALID_HANDLE_VALUE)return; SetFilePointer(h,0,0,FILE_END);
  std::string s=U8(m)+"\r\n"; DWORD w; WriteFile(h,s.data(),(DWORD)s.size(),&w,0); CloseHandle(h);}
#define ICO 101
#define RFB 201
#define RFD 202
#define RMP 203
#define RFF 204
#define EDT 1001
#define BTN_GEN 1002
#define BTN_SAVE 1003
#define BTN_OPEN 1004
#define BTN_CLR 1005
#define UM_P (WM_APP+1)
#define UM_D (WM_APP+2)
#define UM_R (WM_APP+3)
static const wchar_t* TITLE=L"Shorts Generator";
static const float WX=200,WY=300,WW=680,WH=1320,HH=200,PH=720,GAP=60;
static const float HY=WY+(WH-(HH+GAP+PH))/2, PY=HY+HH+GAP;
static HINSTANCE hI; static HWND hM,hE,hG,hS,hO,hC; static ULONG_PTR gT;
static PrivateFontCollection fcB,fcD; static FontFamily *fB,*fD; static HFONT hF; static HBRUSH hBr;
static std::recursive_mutex gMx; static std::mutex sMx;
static W dBase,dAst,dFrm,dOut,dSes,pFF,pMP3,pFB,pFD;
static std::atomic<bool> ready(false),running(false),cancel(false),alive(false);
static VW vids; static W st1=L"Preparing offline engine...",st2=L"1080x1920 | 5 seconds | H.264 (AVC) + AAC | fully offline",err1;
static int tot=0,done=0; static float tgt=0,shw=0,sc=1;
static int S(int v){return (int)(v*sc+.5f);} static float Sc(float v){return v*sc;}
static W Jn(const W&a,const W&b){if(a.empty())return b; if(a.back()==L'\\'||a.back()==L'/')return a+b; return a+L"\\"+b;}
static bool Fex(const W&p){DWORD a=GetFileAttributesW(p.c_str());return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY);}
static long long Fsz(const W&p){WIN32_FILE_ATTRIBUTE_DATA d;if(!GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&d))return -1;return ((long long)d.nFileSizeHigh<<32)|d.nFileSizeLow;}
static bool Md(const W&p){int r=SHCreateDirectoryExW(0,p.c_str(),0);return r==ERROR_SUCCESS||r==ERROR_ALREADY_EXISTS||r==ERROR_FILE_EXISTS;}
static W Trm(const W&s){size_t a=0,b=s.size();while(a<b&&iswspace(s[a]))++a;while(b>a&&iswspace(s[b-1]))--b;return s.substr(a,b-a);}
static VW Lns(const W&s){VW o;W c;for(wchar_t ch:s){if(ch==L'\n'){W t=Trm(c);if(!t.empty())o.push_back(t);c.clear();}else if(ch!=L'\r')c.push_back(ch);}W t=Trm(c);if(!t.empty())o.push_back(t);return o;}
static std::string U8(const W&w){if(w.empty())return "";int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),0,0,0,0);std::string s(n,0);WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),&s[0],n,0,0);return s;}
static W Bnm(const W&p){size_t i=p.find_last_of(L"\\/");return i==W::npos?p:p.substr(i+1);}
static W Shp(const W&p){wchar_t b[1024];DWORD n=GetShortPathNameW(p.c_str(),b,1024);return (n>0&&n<1024)?W(b,n):p;}
static W Pad(int v,int w){W s=std::to_wstring(v);while((int)s.size()<w)s=L"0"+s;return s;}
static void Stat(const W&a,const W&b){std::lock_guard<std::mutex> k(sMx);st1=a;if(!b.empty())st2=b;}
static VW Vid(){std::lock_guard<std::mutex> k(sMx);return vids;}
static bool Res(int id,const W&path){
  HRSRC hr=FindResourceW(hI,MAKEINTRESOURCEW(id),RT_RCDATA);if(!hr)return false;
  DWORD sz=SizeofResource(hI,hr);HGLOBAL hg=LoadResource(hI,hr);if(!hg||!sz)return false;
  void* p=LockResource(hg);if(!p)return false;
  if(Fex(path)&&Fsz(path)==(long long)sz)return true;
  W tmp=path+L".tmp";HANDLE h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  if(h==INVALID_HANDLE_VALUE)return false;DWORD w=0;BOOL ok=WriteFile(h,p,sz,&w,0);CloseHandle(h);
  if(!ok||w!=sz){DeleteFileW(tmp.c_str());return false;}
  if(!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING)){DeleteFileW(tmp.c_str());return false;}
  return true;}
static bool Wr(const W&d){if(!Md(d))return false;W p=Jn(d,L".probe");HANDLE h=CreateFileW(p.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h==INVALID_HANDLE_VALUE)return false;CloseHandle(h);DeleteFileW(p.c_str());return true;}
static void Paths(){
  W c;PWSTR pub=0;
  if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Public,0,0,&pub))&&pub){c=Jn(pub,L"ShortsGenerator");CoTaskMemFree(pub);}
  if(c.empty()||!Wr(c)){wchar_t b[MAX_PATH];DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",b,MAX_PATH);c=n?Jn(W(b,n),L"ShortsGenerator"):L"";
    if(c.empty()||!Wr(c)){wchar_t t[MAX_PATH];GetTempPathW(MAX_PATH,t);c=Jn(t,L"ShortsGenerator");Wr(c);}}
  dBase=c;dAst=Jn(c,L"assets");dFrm=Jn(c,L"frames");dOut=Jn(c,L"output");
  Md(dAst);Md(dFrm);Md(dOut);
  pFF=Jn(dAst,L"ffmpeg.exe");pMP3=Jn(dAst,L"bg.mp3");pFB=Jn(dAst,L"Poppins-Black.ttf");pFD=Jn(dAst,L"Poppins-Bold.ttf");}
static bool Fonts(){
  {Status s1=fcB.AddFontFile(pFB.c_str());DBG(L"AddFontFile black="+std::to_wstring((int)s1));if(s1!=Ok)return false;}
  {Status s2=fcD.AddFontFile(pFD.c_str());DBG(L"AddFontFile bold="+std::to_wstring((int)s2));if(s2!=Ok)return false;}
  FontFamily* a=new FontFamily[1];INT n=0;if(fcB.GetFamilies(1,a,&n)!=Ok||n<1)return false;fB=&a[0];
  FontFamily* b=new FontFamily[1];n=0;if(fcD.GetFamilies(1,b,&n)!=Ok||n<1)return false;fD=&b[0];
  AddFontResourceExW(pFD.c_str(),FR_PRIVATE,0);WCHAR nm[64]=L"Poppins";fD->GetFamilyName(nm);
  hF=CreateFontW(-S(19),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,nm);
  return true;}
static bool Png(CLSID* c){UINT n=0,s=0;GetImageEncodersSize(&n,&s);if(!s)return false;std::vector<BYTE> b(s);
  ImageCodecInfo* i=(ImageCodecInfo*)b.data();GetImageEncoders(n,s,i);
  for(UINT k=0;k<n;k++)if(wcscmp(i[k].MimeType,L"image/png")==0){*c=i[k].Clsid;return true;}return false;}
static float Fit(Graphics& g,FontFamily* fm,const W& t,float mw,float mh,bool wrap,const StringFormat* bs){
  StringFormat* f=bs->Clone();
  if(!wrap)f->SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
  float lo=3,hi=wrap?220.f:400.f,best=lo;
  for(int i=0;i<20;i++){float mid=(lo+hi)*.5f;Font fnt(fm,mid,FontStyleRegular,UnitPixel);
    SizeF area(wrap?mw:100000.f,100000.f),need(0,0);
    g.MeasureString(t.c_str(),-1,&fnt,area,f,&need);
    if(need.Width<=mw+.5f&&need.Height<=mh){best=mid;lo=mid;}else hi=mid;}
  delete f;return best;}
static bool Frm(const W& line,const W& png,W& err){
  std::lock_guard<std::recursive_mutex> k(gMx);
  if(!fB||!fD){err=L"Fonts not loaded.";return false;}
  Bitmap bmp(1080,1920,PixelFormat32bppARGB);
  if(bmp.GetLastStatus()!=Ok){err=L"Frame alloc failed.";return false;}
  Graphics g(&bmp);g.Clear(Color(255,0,0,0));
  g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetCompositingQuality(CompositingQualityHighQuality);
  g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
  StringFormat fmt(StringFormat::GenericTypographic());
  fmt.SetAlignment(StringAlignmentCenter);fmt.SetLineAlignment(StringAlignmentCenter);
  fmt.SetTrimming(StringTrimmingNone);fmt.SetHotkeyPrefix(HotkeyPrefixNone);fmt.SetFormatFlags(StringFormatFlagsLineLimit);
  SolidBrush wh(Color(255,255,255,255));W head=L"TODAY PRAYER";
  float hs=Fit(g,fB,head,WW-6,HH-6,false,&fmt),ps=Fit(g,fD,line,WW-6,PH-6,true,&fmt);
  Font fh(fB,hs,FontStyleRegular,UnitPixel),fp(fD,ps,FontStyleRegular,UnitPixel);
  g.DrawString(head.c_str(),-1,&fh,RectF(WX,HY,WW,HH),&fmt,&wh);
  g.DrawString(line.c_str(),-1,&fp,RectF(WX,PY,WW,PH),&fmt,&wh);
  CLSID c;if(!Png(&c)){err=L"No PNG encoder.";return false;}
  if(bmp.Save(png.c_str(),&c,0)!=Ok){err=L"Cannot write frame.";return false;}
  return true;}
static bool Run(const W& cmd,const W& logp,DWORD& code,std::atomic<bool>* cx){
  SECURITY_ATTRIBUTES sa;sa.nLength=sizeof(sa);sa.lpSecurityDescriptor=0;sa.bInheritHandle=TRUE;
  HANDLE hl=CreateFileW(logp.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  if(hl==INVALID_HANDLE_VALUE)hl=0;
  STARTUPINFOW si;ZeroMemory(&si,sizeof(si));si.cb=sizeof(si);HANDLE hn=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,0);
  si.dwFlags=STARTF_USESTDHANDLES;si.hStdOutput=hl;si.hStdError=hl;si.hStdInput=(hn==INVALID_HANDLE_VALUE)?0:hn;
  PROCESS_INFORMATION pi;ZeroMemory(&pi,sizeof(pi));
  std::vector<wchar_t> buf(cmd.begin(),cmd.end());buf.push_back(0);
  BOOL ok=CreateProcessW(0,buf.data(),0,0,TRUE,CREATE_NO_WINDOW,0,dBase.c_str(),&si,&pi);
  if(hl)CloseHandle(hl);if(hn!=INVALID_HANDLE_VALUE)CloseHandle(hn);
  if(!ok){DBG(L"CreateProcess FAILED err="+std::to_wstring(GetLastError()));return false;}CloseHandle(pi.hThread);
  DBG(L"encoder launched, waiting (max 180s)");
  ULONGLONG t0=GetTickCount64();
  for(;;){DWORD w=WaitForSingleObject(pi.hProcess,200);if(w==WAIT_OBJECT_0||w==WAIT_FAILED)break;
    if(cx&&cx->load()){DBG(L"cancel -> kill");TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,3000);break;}
    if(GetTickCount64()-t0>180000ULL){DBG(L"TIMEOUT -> kill encoder");TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,3000);break;}}
  DBG(L"encoder finished");
  GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);return true;}
static W Tail(const W& p){HANDLE h=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
  if(h==INVALID_HANDLE_VALUE)return L"";DWORD sz=GetFileSize(h,0);if(sz>32768)SetFilePointer(h,(LONG)(sz-32768),0,FILE_BEGIN);
  std::string s;char b[4096];DWORD rd=0;while(ReadFile(h,b,sizeof(b),&rd,0)&&rd)s.append(b,rd);CloseHandle(h);
  W w;int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),0,0);
  if(n>0){w.resize(n);MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),&w[0],n);}
  if(w.size()>800)w=L"..."+w.substr(w.size()-800);return w;}
static bool Enc(const W& png,const W& out,W& err,std::atomic<bool>* cx){
  if(!Fex(pFF)){err=L"Encoder missing.";return false;}
  if(!Fex(pMP3)){err=L"bg.mp3 missing.";return false;}
  W lp=Jn(dFrm,L"encode.log");
  W cmd=L"\""+Shp(pFF)+L"\" -hide_banner -loglevel error -nostdin -y -loop 1 -framerate 30 -i \""+Shp(png)
    +L"\" -stream_loop -1 -i \""+Shp(pMP3)+L"\" -t 5 -c:v libx264 -preset medium -tune stillimage -profile:v high -level 4.0 "
    L"-pix_fmt yuv420p -r 30 -g 60 -c:a aac -b:a 192k -ar 44100 -ac 2 "
    L"-af \"afade=t=in:st=0:d=0.25,afade=t=out:st=4.6:d=0.4\" -movflags +faststart \""+out+L"\"";
  DWORD code=1;
  if(!Run(cmd,lp,code,cx)){err=L"Cannot start encoder.";return false;}
  if(cx&&cx->load()){err=L"Cancelled.";return false;}
  if(code!=0){err=L"Encoder error "+std::to_wstring(code)+L": "+Tail(lp);return false;}
  if(!Fex(out)||Fsz(out)<4096){err=L"Video not created: "+Tail(lp);return false;}
  return true;}
static uint32_t CT[256];static bool CI=false;
static void IC(){for(uint32_t i=0;i<256;i++){uint32_t c=i;for(int k=0;k<8;k++)c=(c&1)?(0xEDB88320u^(c>>1)):(c>>1);CT[i]=c;}CI=true;}
static bool WA(HANDLE h,const void* d,size_t n){const BYTE* p=(const BYTE*)d;
  while(n){DWORD c=(DWORD)min<size_t>(n,1u<<20),w=0;if(!WriteFile(h,p,c,&w,0)||!w)return false;p+=w;n-=w;}return true;}
static bool Zip(const VW& fs,const W& zp,W& err){
  if(!CI)IC();
  HANDLE h=CreateFileW(zp.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  if(h==INVALID_HANDLE_VALUE){err=L"Cannot create zip.";return false;}
  auto p16=[&](uint16_t v){return WA(h,&v,2);};auto p32=[&](uint32_t v){return WA(h,&v,4);};
  SYSTEMTIME st;GetLocalTime(&st);
  uint16_t dt=(uint16_t)((st.wHour<<11)|(st.wMinute<<5)|(st.wSecond/2));
  uint16_t dd=(uint16_t)(((st.wYear-1980)<<9)|(st.wMonth<<5)|st.wDay);
  struct E{std::string n;uint32_t c,s,o;};std::vector<E> es;uint32_t off=0;bool ok=true;BYTE buf[65536];
  for(size_t i=0;i<fs.size()&&ok;i++){
    HANDLE f=CreateFileW(fs[i].c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(f==INVALID_HANDLE_VALUE){err=L"Cannot read "+fs[i];ok=false;break;}
    uint32_t crc=0xFFFFFFFFu,tt=0;DWORD rd=0;
    while(ReadFile(f,buf,sizeof(buf),&rd,0)&&rd){const BYTE* q=buf;for(DWORD k=0;k<rd;k++)crc=CT[(crc^q[k])&0xFF]^(crc>>8);tt+=rd;}
    crc^=0xFFFFFFFFu;SetFilePointer(f,0,0,FILE_BEGIN);
    E e;e.n=U8(Bnm(fs[i]));e.c=crc;e.s=tt;e.o=off;
    ok=p32(0x04034b50)&&p16(20)&&p16(0x0800)&&p16(0)&&p16(dt)&&p16(dd)&&p32(crc)&&p32(tt)&&p32(tt)&&p16((uint16_t)e.n.size())&&p16(0)&&WA(h,e.n.data(),e.n.size());
    off+=30u+(uint32_t)e.n.size();
    while(ok&&ReadFile(f,buf,sizeof(buf),&rd,0)&&rd)ok=WA(h,buf,rd);
    off+=tt;CloseHandle(f);es.push_back(e);}
  uint32_t co=off,cs=0;
  for(size_t i=0;i<es.size()&&ok;i++){E& e=es[i];
    ok=p32(0x02014b50)&&p16(20)&&p16(20)&&p16(0x0800)&&p16(0)&&p16(dt)&&p16(dd)&&p32(e.c)&&p32(e.s)&&p32(e.s)
      &&p16((uint16_t)e.n.size())&&p16(0)&&p16(0)&&p16(0)&&p16(0)&&p32(0)&&p32(e.o)&&WA(h,e.n.data(),e.n.size());
    cs+=46u+(uint32_t)e.n.size();}
  if(ok)ok=p32(0x06054b50)&&p16(0)&&p16(0)&&p16((uint16_t)es.size())&&p16((uint16_t)es.size())&&p32(cs)&&p32(co)&&p16(0);
  CloseHandle(h);
  if(!ok){err=L"Zip write failed.";DeleteFileW(zp.c_str());return false;}
  return true;}
static void RR(GraphicsPath& p,const RectF& r,float rad){float d=rad*2;
  if(d>r.Width)d=r.Width;if(d>r.Height)d=r.Height;if(d<1)d=1;
  p.AddArc(r.X,r.Y,d,d,180,90);p.AddArc(r.GetRight()-d,r.Y,d,d,270,90);
  p.AddArc(r.GetRight()-d,r.GetBottom()-d,d,d,0,90);p.AddArc(r.X,r.GetBottom()-d,d,d,90,90);p.CloseFigure();}
struct RR_{RECT e,g,s,o,c,p;int ct,cb,sy,dy;};
static RR_ Lay(HWND hw){RECT c;GetClientRect(hw,&c);int Wd=c.right,Ht=c.bottom,m=S(22);RR_ r{};
  r.ct=S(96);r.cb=Ht-S(196);if(r.cb<r.ct+S(140))r.cb=r.ct+S(140);
  r.e={m+S(14),r.ct+S(44),Wd-m-S(14),r.cb-S(14)};
  int by=Ht-S(178),bh=S(50),x=m;
  r.g={x,by,x+S(232),by+bh};x+=S(244);r.s={x,by,x+S(190),by+bh};x+=S(202);
  r.o={x,by,x+S(184),by+bh};x+=S(196);r.c={x,by,x+S(132),by+bh};
  r.p={m,Ht-S(112),Wd-m,Ht-S(80)};r.sy=Ht-S(70);r.dy=Ht-S(44);return r;}
static void Mv(HWND h,const RECT& r){MoveWindow(h,r.left,r.top,r.right-r.left,r.bottom-r.top,TRUE);}
static void DoL(HWND hw){RR_ r=Lay(hw);Mv(hE,r.e);Mv(hG,r.g);Mv(hS,r.s);Mv(hO,r.o);Mv(hC,r.c);}
static W BT(int id){if(id==BTN_GEN)return running.load()?L"CANCEL":L"GENERATE VIDEOS";
  if(id==BTN_SAVE)return L"SAVE ZIP";if(id==BTN_OPEN)return L"OPEN FOLDER";return L"CLEAR";}
static void Upd(){bool rn=running.load();
  EnableWindow(hG,ready.load());EnableWindow(hS,!rn&&!Vid().empty());EnableWindow(hC,!rn);
  SendMessageW(hE,EM_SETREADONLY,rn?TRUE:FALSE,0);
  HWND bs[]={hG,hS,hO,hC};for(HWND b:bs)if(b)InvalidateRect(b,0,TRUE);
  if(hM)InvalidateRect(hM,0,FALSE);}
static void DB(LPDRAWITEMSTRUCT d){
  std::lock_guard<std::recursive_mutex> k(gMx);
  Graphics g(d->hDC);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
  RectF r((float)d->rcItem.left,(float)d->rcItem.top,(float)(d->rcItem.right-d->rcItem.left),(float)(d->rcItem.bottom-d->rcItem.top));
  r.Inflate(-1.f,-1.f);bool dis=(d->itemState&ODS_DISABLED)!=0,sel=(d->itemState&ODS_SELECTED)!=0;
  if(sel)r.Offset(0.f,1.f);
  Color a(255,74,62,116),b(255,104,92,152);
  if(d->CtlID==BTN_GEN){a=Color(255,0,229,160);b=Color(255,0,180,216);}
  else if(d->CtlID==BTN_SAVE){a=Color(255,255,77,157);b=Color(255,255,154,61);}
  else if(d->CtlID==BTN_OPEN){a=Color(255,124,77,255);b=Color(255,179,136,255);}
  if(dis){a=Color(255,58,52,80);b=Color(255,74,68,98);}
  GraphicsPath p;RR(p,r,Sc(13.f));LinearGradientBrush br(r,a,b,LinearGradientModeHorizontal);g.FillPath(&br,&p);
  if(sel){SolidBrush ov(Color(50,0,0,0));g.FillPath(&ov,&p);}
  if(d->itemState&ODS_FOCUS){Pen pn(Color(160,255,255,255),1.4f);g.DrawPath(&pn,&p);}
  StringFormat sf(StringFormat::GenericTypographic());sf.SetAlignment(StringAlignmentCenter);
  sf.SetLineAlignment(StringAlignmentCenter);sf.SetFormatFlags(StringFormatFlagsNoClip);
  Font f(fD,Sc(14.f),FontStyleRegular,UnitPixel);SolidBrush tx(dis?Color(255,150,145,172):Color(255,255,255,255));
  W t=BT(d->CtlID);g.DrawString(t.c_str(),-1,&f,r,&sf,&tx);}
static void Pnt(HWND hw,HDC dc){
  RECT c;GetClientRect(hw,&c);int Wd=c.right,Ht=c.bottom;if(Wd<2||Ht<2)return;
  std::lock_guard<std::recursive_mutex> k(gMx);
  HDC mem=CreateCompatibleDC(dc);HBITMAP bm=CreateCompatibleBitmap(dc,Wd,Ht);HGDIOBJ ol=SelectObject(mem,bm);
  {Graphics g(mem);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
   RectF all(0.f,0.f,(float)Wd,(float)Ht);
   LinearGradientBrush bg(all,Color(255,28,17,58),Color(255,8,10,24),LinearGradientModeVertical);g.FillRectangle(&bg,all);
   SolidBrush b1(Color(46,255,77,157)),b2(Color(40,0,229,160)),b3(Color(34,124,77,255));
   g.FillEllipse(&b1,(float)Wd-Sc(240.f),-Sc(140.f),Sc(360.f),Sc(300.f));
   g.FillEllipse(&b2,-Sc(160.f),(float)Ht-Sc(220.f),Sc(340.f),Sc(300.f));
   g.FillEllipse(&b3,(float)Wd*.45f,(float)Ht*.35f,Sc(300.f),Sc(260.f));
   StringFormat lf(StringFormat::GenericTypographic());lf.SetFormatFlags(StringFormatFlagsNoClip);
   lf.SetTrimming(StringTrimmingEllipsisCharacter);
   StringFormat ct(StringFormat::GenericTypographic());ct.SetAlignment(StringAlignmentCenter);ct.SetLineAlignment(StringAlignmentCenter);
   SolidBrush wh(Color(255,255,255,255)),lav(Color(255,183,166,255)),lbl(Color(255,168,150,255)),
     stc(Color(255,235,230,255)),dtc(Color(255,150,140,190));
   Font fT(fB,Sc(30.f),FontStyleRegular,UnitPixel),fS(fD,Sc(12.5f),FontStyleRegular,UnitPixel),
     fL(fD,Sc(12.f),FontStyleRegular,UnitPixel),fP(fD,Sc(13.f),FontStyleRegular,UnitPixel),fD2(fD,Sc(11.f),FontStyleRegular,UnitPixel);
   g.DrawString(TITLE,-1,&fT,RectF(Sc(22.f),Sc(16.f),(float)Wd-Sc(300.f),Sc(44.f)),&lf,&wh);
   g.DrawString(L"Offline prayer shorts  -  1080 x 1920  -  5s  -  H.264 (AVC) + AAC",-1,&fS,
                RectF(Sc(23.f),Sc(60.f),(float)Wd-Sc(300.f),Sc(24.f)),&lf,&lav);
   RectF bd((float)Wd-Sc(250.f),Sc(22.f),Sc(228.f),Sc(36.f));GraphicsPath bp;RR(bp,bd,Sc(18.f));
   LinearGradientBrush bb(bd,Color(255,255,77,157),Color(255,255,201,60),LinearGradientModeHorizontal);g.FillPath(&bb,&bp);
   g.DrawString(L"100% OFFLINE  -  NO INTERNET",-1,&fL,bd,&ct,&wh);
   RR_ R=Lay(hw);
   RectF cd((float)R.e.left-Sc(14.f),(float)R.ct,(float)(Wd-2*(R.e.left-S(14))),(float)(R.cb-R.ct));
   GraphicsPath cp;RR(cp,cd,Sc(16.f));SolidBrush cf(Color(255,33,23,66));g.FillPath(&cf,&cp);
   Pen cn(Color(255,96,76,168),1.4f);g.DrawPath(&cn,&cp);
   g.DrawString(L"PRAYER LINES   -   ONE VIDEO PER LINE   -   NO LENGTH LIMIT",-1,&fL,
                RectF(cd.X+Sc(16.f),cd.Y+Sc(13.f),cd.Width-Sc(32.f),Sc(22.f)),&lf,&lbl);
   RectF pr((float)R.p.left,(float)R.p.top,(float)(R.p.right-R.p.left),(float)(R.p.bottom-R.p.top));
   GraphicsPath tp;RR(tp,pr,pr.Height*.5f);SolidBrush tk(Color(255,42,31,77));g.FillPath(&tk,&tp);
   float fr=shw;if(fr<0)fr=0;if(fr>1)fr=1;
   if(fr>.001f){float w=pr.Width*fr;if(w<pr.Height)w=pr.Height;if(w>pr.Width)w=pr.Width;
     RectF f2(pr.X,pr.Y,w,pr.Height);GraphicsPath fp;RR(fp,f2,pr.Height*.5f);
     LinearGradientBrush fb(f2,Color(255,255,77,157),Color(255,0,229,160),LinearGradientModeHorizontal);g.FillPath(&fb,&fp);}
   wchar_t pb[160];swprintf(pb,160,L"%d%%   -   %d / %d videos generated",(int)(fr*100.f+.5f),done,tot);
   g.DrawString(pb,-1,&fL,pr,&ct,&wh);
   W a,b;{std::lock_guard<std::mutex> k2(sMx);a=st1;b=st2;}
   g.DrawString(a.c_str(),-1,&fP,RectF(Sc(23.f),(float)R.sy,(float)Wd-Sc(46.f),Sc(24.f)),&lf,&stc);
   g.DrawString(b.c_str(),-1,&fD2,RectF(Sc(23.f),(float)R.dy,(float)Wd-Sc(46.f),Sc(22.f)),&lf,&dtc);}
  BitBlt(dc,0,0,Wd,Ht,mem,0,0,SRCCOPY);SelectObject(mem,ol);DeleteObject(bm);DeleteDC(mem);}
static W Slug(const W& s){W o;for(wchar_t c:s){if(o.size()>=26)break;
  if((c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||(c>=L'0'&&c<=L'9'))o.push_back(c);
  else if(c==L' '&&!o.empty()&&o.back()!=L'_')o.push_back(L'_');}
  while(!o.empty()&&o.back()==L'_')o.pop_back();if(o.empty())o=L"prayer";return o;}
static void Work(VW ls){
  alive=true;SYSTEMTIME st;GetLocalTime(&st);wchar_t sb[80];
  swprintf(sb,80,L"session_%04d%02d%02d_%02d%02d%02d",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond);
  W dir=Jn(dOut,sb);Md(dir);
  {std::lock_guard<std::mutex> k(sMx);vids.clear();dSes=dir;}
  tot=(int)ls.size();done=0;tgt=0;err1.clear();bool bad=false;int made=0;
  for(int i=0;i<(int)ls.size();i++){
    if(cancel.load())break;
    Stat(L"Rendering video "+std::to_wstring(i+1)+L" of "+std::to_wstring(tot)+L" ...",ls[i].substr(0,min<size_t>(110,ls[i].size())));
    tgt=(i+.30f)/tot;PostMessageW(hM,UM_P,0,0);
    W png=Jn(dFrm,L"frame_"+Pad(i+1,4)+L".png"),e;
    DBG(L"render "+std::to_wstring(i+1));if(!Frm(ls[i],png,e)){err1=e;bad=true;break;}
    Stat(L"Encoding H.264 video "+std::to_wstring(i+1)+L" of "+std::to_wstring(tot)+L" ...",L"1080x1920 - 5s - 30fps - AAC 192k");
    tgt=(i+.60f)/tot;PostMessageW(hM,UM_P,0,0);
    W out=Jn(Shp(dir),Pad(i+1,3)+L"_"+Slug(ls[i])+L".mp4");
    if(!Enc(png,out,e,&cancel)){DeleteFileW(png.c_str());if(!cancel.load()){err1=e;bad=true;}break;}
    DeleteFileW(png.c_str());
    {std::lock_guard<std::mutex> k(sMx);vids.push_back(out);}
    made=++done;tgt=(float)(i+1)/tot;
    Stat(L"Generated "+std::to_wstring(made)+L" / "+std::to_wstring(tot)+L" videos",Bnm(out));
    PostMessageW(hM,UM_P,0,0);}
  running=false;alive=false;PostMessageW(hM,UM_D,(WPARAM)made,(LPARAM)(bad?1:0));}
static void Gen(HWND hw){
  if(!ready.load()){MessageBoxW(hw,L"Engine still preparing, please wait.",TITLE,MB_ICONINFORMATION);return;}
  int n=GetWindowTextLengthW(hE);W t;t.resize(n+1);GetWindowTextW(hE,&t[0],n+1);t.resize(n);
  VW ls=Lns(t);
  if(ls.empty()){MessageBoxW(hw,L"Paste at least one prayer line.\nOne line = one video.",TITLE,MB_ICONINFORMATION);return;}
  cancel=false;running=true;done=0;tot=(int)ls.size();tgt=0;shw=0;
  Stat(L"Starting...",L"Preparing session folder");Upd();std::thread(Work,ls).detach();}
static void Save(HWND hw){
  VW v=Vid();
  if(v.empty()){MessageBoxW(hw,L"No videos yet. Press GENERATE VIDEOS first.",TITLE,MB_ICONINFORMATION);return;}
  wchar_t fn[MAX_PATH]=L"ShortsGenerator_Videos.zip";OPENFILENAMEW o;ZeroMemory(&o,sizeof(o));
  o.lStructSize=sizeof(o);o.hwndOwner=hw;o.lpstrFilter=L"ZIP archive (*.zip)\0*.zip\0All files (*.*)\0*.*\0";
  o.lpstrFile=fn;o.nMaxFile=MAX_PATH;o.lpstrDefExt=L"zip";o.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
  if(!GetSaveFileNameW(&o))return;
  SetCursor(LoadCursor(0,IDC_WAIT));Stat(L"Packaging "+std::to_wstring(v.size())+L" videos...",fn);
  InvalidateRect(hw,0,FALSE);UpdateWindow(hw);
  W e;bool ok=Zip(v,fn,e);SetCursor(LoadCursor(0,IDC_ARROW));
  if(!ok){MessageBoxW(hw,e.c_str(),TITLE,MB_ICONERROR);Stat(L"ZIP failed.",e);}
  else{Stat(L"ZIP saved ("+std::to_wstring(v.size())+L" videos).",fn);
       MessageBoxW(hw,(L"Saved "+std::to_wstring(v.size())+L" videos to:\n"+W(fn)).c_str(),TITLE,MB_ICONINFORMATION);}
  InvalidateRect(hw,0,FALSE);}
static void Log(const W& dir,const W& msg){W p=Jn(dir,L"selftest.log");
  HANDLE h=CreateFileW(p.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ,0,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  if(h!=INVALID_HANDLE_VALUE){std::string s=U8(msg)+"\r\n";DWORD w;WriteFile(h,s.data(),(DWORD)s.size(),&w,0);CloseHandle(h);}}
static int SelfTest(const W& dirIn){
  wchar_t fb[MAX_PATH];GetFullPathNameW(dirIn.c_str(),MAX_PATH,fb,0);W dir=fb;
  Md(dir);g_dbg=dir;Log(dir,L"selftest start");DBG(L"extracting ffmpeg...");
  if(!Res(RFF,pFF)){Log(dir,L"FAIL ffmpeg");return 2;}DBG(L"ffmpeg ready");DBG(L"ffmpeg ready");
  W lng;for(int i=0;i<40;i++)lng+=L"Lord, thank You for this day, guide my steps and fill my heart with peace. ";
  VW ls={L"Lord, guide my steps today and fill my heart with peace.",Trm(lng)},outs;
  for(int i=0;i<2;i++){W e,png=Jn(dir,L"f"+Pad(i+1,2)+L".png");
    DBG(L"render "+std::to_wstring(i+1));DBG(L"render "+std::to_wstring(i+1));if(!Frm(ls[i],png,e)){Log(dir,L"FAIL render: "+e);return 3;}DBG(L"render ok");
    W out=Jn(Shp(dir),L"selftest_"+Pad(i+1,2)+L".mp4");
    DBG(L"encode "+std::to_wstring(i+1));DBG(L"encode "+std::to_wstring(i+1));if(!Enc(png,out,e,0)){Log(dir,L"FAIL encode: "+e);return 4;}DBG(L"encode ok");
    outs.push_back(out);DeleteFileW(png.c_str());Log(dir,L"ok "+Bnm(out));}
  W e;if(!Zip(outs,Jn(dir,L"selftest.zip"),e)){Log(dir,L"FAIL zip: "+e);return 5;}
  Log(dir,L"OK");return 0;}
static LRESULT CALLBACK WP(HWND hw,UINT ms,WPARAM wp,LPARAM lp){
  switch(ms){
  case WM_CREATE:
    hM=hw;
    hE=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN|ES_NOHIDESEL,0,0,10,10,hw,(HMENU)EDT,hI,0);
    SendMessageW(hE,EM_SETLIMITTEXT,(WPARAM)0x7FFFFFFF,0);
    if(hF)SendMessageW(hE,WM_SETFONT,(WPARAM)hF,TRUE);
    hG=CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,0,0,10,10,hw,(HMENU)BTN_GEN,hI,0);
    hS=CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,0,0,10,10,hw,(HMENU)BTN_SAVE,hI,0);
    hO=CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,0,0,10,10,hw,(HMENU)BTN_OPEN,hI,0);
    hC=CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,0,0,10,10,hw,(HMENU)BTN_CLR,hI,0);
    DoL(hw);SetTimer(hw,1,40,0);Upd();return 0;
  case WM_SIZE:DoL(hw);InvalidateRect(hw,0,FALSE);return 0;
  case WM_GETMINMAXINFO:{LPMINMAXINFO m=(LPMINMAXINFO)lp;RECT r={0,0,S(900),S(680)};
    AdjustWindowRectEx(&r,WS_OVERLAPPEDWINDOW,FALSE,0);m->ptMinTrackSize.x=r.right-r.left;m->ptMinTrackSize.y=r.bottom-r.top;return 0;}
  case WM_ERASEBKGND:return 1;
  case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(hw,&ps);Pnt(hw,dc);EndPaint(hw,&ps);return 0;}
  case WM_TIMER:{float d=tgt-shw;if(d>.0005f||d<-.0005f){shw+=d*.25f;if(shw>1)shw=1;
    RR_ R=Lay(hw);RECT ir={R.p.left-2,R.p.top-2,R.p.right+2,R.p.bottom+2};InvalidateRect(hw,&ir,FALSE);}return 0;}
  case WM_CTLCOLOREDIT:case WM_CTLCOLORSTATIC:{HDC dc=(HDC)wp;SetBkColor(dc,RGB(23,16,46));SetTextColor(dc,RGB(255,255,255));
    if(!hBr)hBr=CreateSolidBrush(RGB(23,16,46));return (LRESULT)hBr;}
  case WM_DRAWITEM:DB((LPDRAWITEMSTRUCT)lp);return TRUE;
  case WM_COMMAND:{int id=LOWORD(wp);
    if(id==BTN_GEN){if(running.load()){cancel=true;Stat(L"Cancelling...",L"Finishing current step");Upd();}else Gen(hw);}
    else if(id==BTN_SAVE)Save(hw);
    else if(id==BTN_OPEN){W d;{std::lock_guard<std::mutex> k(sMx);d=dSes.empty()?dOut:dSes;}Md(d);ShellExecuteW(hw,L"open",d.c_str(),0,0,SW_SHOWNORMAL);}
    else if(id==BTN_CLR&&!running.load()){SetWindowTextW(hE,L"");tgt=shw=0;done=tot=0;
      {std::lock_guard<std::mutex> k(sMx);vids.clear();}Stat(L"Cleared. Ready.",L"One line = one 5 second 1080x1920 video");Upd();}
    return 0;}
  case UM_P:InvalidateRect(hw,0,FALSE);return 0;
  case UM_R:if(wp)Stat(L"Ready. Paste prayer lines and press GENERATE VIDEOS.",L"Output: "+dOut);
    else Stat(L"Engine preparation FAILED.",L"");Upd();return 0;
  case UM_D:{int made=(int)wp;bool bad=(lp!=0);tgt=tot?(float)done/tot:0.f;
    if(bad){Stat(L"Stopped: "+std::to_wstring(made)+L" videos generated.",err1);MessageBoxW(hw,err1.c_str(),TITLE,MB_ICONERROR);}
    else if(cancel.load())Stat(L"Cancelled - "+std::to_wstring(made)+L" videos generated.",L"Press SAVE ZIP to export");
    else Stat(L"Finished! "+std::to_wstring(made)+L" videos generated. Press SAVE ZIP.",L"Folder: "+dSes);
    Upd();return 0;}
  case WM_CLOSE:if(running.load()){if(MessageBoxW(hw,L"Generation running. Cancel and exit?",TITLE,MB_YESNO|MB_ICONQUESTION)!=IDYES)return 0;cancel=true;}
    DestroyWindow(hw);return 0;
  case WM_DESTROY:KillTimer(hw,1);PostQuitMessage(0);return 0;}
  return DefWindowProcW(hw,ms,wp,lp);}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,LPWSTR,int ns){
  /* SG_PATCH_V2 */ hI=hi;
  SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
  {const wchar_t* cl=GetCommandLineW();
   if(wcsstr(cl,L"--probe")){
     int a0=0;LPWSTR* v0=CommandLineToArgvW(cl,&a0);W d0=L"probe_out";
     for(int i=1;i<a0;i++)if(_wcsicmp(v0[i],L"--probe")==0&&i+1<a0)d0=v0[i+1];
     wchar_t f0[MAX_PATH];GetFullPathNameW(d0.c_str(),MAX_PATH,f0,0);W dir=f0;
     SHCreateDirectoryExW(0,dir.c_str(),0);
     int ok=0;
     ok+=Res(RFB,Jn(dir,L"Poppins-Black.ttf"))?1:0;
     ok+=Res(RFD,Jn(dir,L"Poppins-Bold.ttf"))?1:0;
     ok+=Res(RMP,Jn(dir,L"bg.mp3"))?1:0;
     ok+=Res(RFF,Jn(dir,L"ffmpeg.exe"))?1:0;
     HANDLE h=CreateFileW(Jn(dir,L"probe.log").c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
     if(h!=INVALID_HANDLE_VALUE){std::string t="extracted="+std::to_string(ok)+"\r\n";DWORD w;WriteFile(h,t.data(),(DWORD)t.size(),&w,0);CloseHandle(h);}
     if(v0)LocalFree(v0);
     ExitProcess(ok==4?0:9);
   }
   g_head=(wcsstr(cl,L"--selftest")!=0);
   if(g_head){
     int a1=0;LPWSTR* v1=CommandLineToArgvW(cl,&a1);W d1=L"selftest_out";
     for(int i=1;i<a1;i++)if(_wcsicmp(v1[i],L"--selftest")==0&&i+1<a1)d1=v1[i+1];
     wchar_t f1[MAX_PATH];GetFullPathNameW(d1.c_str(),MAX_PATH,f1,0);g_dbg=f1;
     SHCreateDirectoryExW(0,g_dbg.c_str(),0);if(v1)LocalFree(v1);
     DBG(L"=== SELFTEST START ===");
     std::thread([](){ Sleep(240000); DBG(L"GLOBAL WATCHDOG FIRED"); ExitProcess(90); }).detach();
   }}
  hI=hi;
  SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
  SetProcessDPIAware();
  g_head=(wcsstr(GetCommandLineW(),L"--selftest")!=0);
  if(g_head){int a0=0;LPWSTR* v0=CommandLineToArgvW(GetCommandLineW(),&a0);W d0=L"selftest_out";
    for(int i=1;i<a0;i++)if(_wcsicmp(v0[i],L"--selftest")==0&&i+1<a0)d0=v0[i+1];
    wchar_t f0[MAX_PATH];GetFullPathNameW(d0.c_str(),MAX_PATH,f0,0);g_dbg=f0;
    SHCreateDirectoryExW(0,g_dbg.c_str(),0);if(v0)LocalFree(v0);
    DBG(L"=== SELFTEST START ===");}
  INITCOMMONCONTROLSEX ic;ic.dwSize=sizeof(ic);ic.dwICC=ICC_STANDARD_CLASSES;InitCommonControlsEx(&ic);
  GdiplusStartupInput gsi;if(GdiplusStartup(&gT,&gsi,0)!=Ok)return 1;
  HDC s=GetDC(0);sc=GetDeviceCaps(s,LOGPIXELSX)/96.f;ReleaseDC(0,s);
  if(sc<1)sc=1;if(sc>3)sc=3;
  Paths();DBG(L"base="+dBase);
  DBG(L"extract black="+std::to_wstring((int)Res(RFB,pFB)));
  DBG(L"extract bold="+std::to_wstring((int)Res(RFD,pFD)));
  DBG(L"extract mp3="+std::to_wstring((int)Res(RMP,pMP3)));
  if(!Fonts()){DBG(L"FONTS FAILED");if(!g_head)MessageBoxW(0,L"Cannot load bundled Poppins fonts.",TITLE,MB_ICONERROR);ExitProcess(1);}
  DBG(L"fonts loaded");
  int ac=0;LPWSTR* av=CommandLineToArgvW(GetCommandLineW(),&ac);bool st=false;W sd=L"selftest_out";
  for(int i=1;i<ac;i++)if(_wcsicmp(av[i],L"--selftest")==0){st=true;if(i+1<ac)sd=av[i+1];}
  if(st){int rc=SelfTest(sd);DBG(L"selftest rc="+std::to_wstring(rc));if(av)LocalFree(av);ExitProcess(rc);return rc;}
  if(av)LocalFree(av);
  WNDCLASSEXW wc;ZeroMemory(&wc,sizeof(wc));wc.cbSize=sizeof(wc);wc.style=CS_HREDRAW|CS_VREDRAW;
  wc.lpfnWndProc=WP;wc.hInstance=hi;wc.hCursor=LoadCursor(0,IDC_ARROW);
  wc.hIcon=(HICON)LoadImageW(hi,MAKEINTRESOURCEW(ICO),IMAGE_ICON,32,32,LR_DEFAULTCOLOR);
  wc.hIconSm=(HICON)LoadImageW(hi,MAKEINTRESOURCEW(ICO),IMAGE_ICON,16,16,LR_DEFAULTCOLOR);
  wc.lpszClassName=L"SGWnd";RegisterClassExW(&wc);
  RECT r={0,0,S(1040),S(760)};AdjustWindowRectEx(&r,WS_OVERLAPPEDWINDOW,FALSE,0);
  HWND hw=CreateWindowExW(0,wc.lpszClassName,TITLE,WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,
                          r.right-r.left,r.bottom-r.top,0,0,hi,0);
  if(!hw)return 1;ShowWindow(hw,ns);UpdateWindow(hw);
  std::thread([](){bool ok=Res(RFF,pFF)&&Fex(pMP3);ready=ok;PostMessageW(hM,UM_R,ok?1:0,0);}).detach();
  MSG m;while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
  cancel=true;for(int i=0;i<60&&alive.load();i++)Sleep(50);
  ExitProcess(0);return 0;}
