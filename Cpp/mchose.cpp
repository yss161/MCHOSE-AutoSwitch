// ============================================================
//  MCHOSE 耳机自动切换 —— 原生 C++ 版
//  Win32 + GDI/GDI+ 自绘界面，不依赖任何运行时
//  功能与 C# 版一致：HID 探针判定耳机在线、自动切默认播放设备、
//  托盘常驻、开机自启、配置与日志
// ============================================================
#ifndef UNICODE
#define UNICODE
#endif

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <gdiplus.h>
#include <objbase.h>
#include <mmsystem.h>
#include <winhttp.h>
#include <wincrypt.h>
#include <stdlib.h>
#include <cwctype>
#include <cmath>

#include <string>
#include <vector>
#include <deque>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <hidpi.h>
#include <cwchar>
#include <algorithm>

#pragma comment(lib, "comctl32.lib")

using namespace Gdiplus;

// ---------------- 主题调色板 ----------------
// 旧版自绘界面同样支持浅色 / 深色主题（深色配色与新版 WPF 界面保持一致）。
static bool g_uiDark = false;
static COLORREF C_BG = RGB(0xF5, 0xF7, 0xFA);
static COLORREF C_CARD = RGB(0xFF, 0xFF, 0xFF);
static COLORREF C_BORDER = RGB(0xE6, 0xEB, 0xF2);
static COLORREF C_TEXT_MAIN = RGB(0x1F, 0x27, 0x33);
static COLORREF C_TEXT_SUB = RGB(0x5C, 0x67, 0x75);
static COLORREF C_TEXT_MUTED = RGB(0x8A, 0x94, 0xA6);
static COLORREF C_PRIMARY = RGB(0x2E, 0x94, 0x8C);
static COLORREF C_PRIMARY_HOVER = RGB(0x37, 0xA6, 0x9D);
static COLORREF C_PRIMARY_DOWN = RGB(0x20, 0x6E, 0x69);
static COLORREF C_BTN_BORDER = RGB(0xDC, 0xE3, 0xEC);
static COLORREF C_BTN_HOVER = RGB(0xF4, 0xF8, 0xFC);
static COLORREF C_BTN_DOWN = RGB(0xE9, 0xF0, 0xF6);
static COLORREF C_BTN_TEXT = RGB(0x33, 0x40, 0x4F);
static COLORREF C_INPUT_BG = RGB(0xFF, 0xFF, 0xFF);
static COLORREF C_INPUT_BORDER = RGB(0xD3, 0xDB, 0xE6);
static COLORREF C_TRACK = RGB(0xE6, 0xEC, 0xF3);
static COLORREF C_TRACK_BORDER = RGB(0xE3, 0xE9, 0xF1);
static COLORREF C_SUCCESS = RGB(0x11, 0x97, 0x6B);
static COLORREF C_WARN = RGB(0xC9, 0x7A, 0x16);
static COLORREF C_DANGER = RGB(0xD9, 0x53, 0x4F);
static COLORREF C_INFO = RGB(0x0E, 0x8F, 0xA3);
static COLORREF C_ON_PRIMARY = RGB(0xFF, 0xFF, 0xFF);
static COLORREF C_DD_BORDER = RGB(0xCE, 0xD7, 0xE1);
static COLORREF C_SCROLL = RGB(0xC5, 0xCE, 0xD9);
static COLORREF C_SCROLL_ACTIVE = RGB(0x8F, 0x9D, 0xAD);
static COLORREF C_CHK_BORDER = RGB(0xB9, 0xC0, 0xC8);
static COLORREF C_STEP_HOVER = RGB(0xEC, 0xF3, 0xF6);
static COLORREF C_STEP_DOWN = RGB(0xD9, 0xE7, 0xEA);
static COLORREF C_STEP_ARROW = RGB(0x46, 0x53, 0x63);
static COLORREF C_STEP_DISABLED = RGB(0xB4, 0xBE, 0xCC);
static COLORREF C_BTN_DISABLED_BG = RGB(0xF1, 0xF3, 0xF6);
static COLORREF C_BTN_DISABLED_BORDER = RGB(0xE3, 0xE8, 0xEF);
static COLORREF C_BTN_DISABLED_TEXT = RGB(0xA4, 0xAC, 0xB8);
static COLORREF C_DANGER_BG = RGB(0xFD, 0xF0, 0xEE);
static COLORREF C_DANGER_BG_HOVER = RGB(0xFD, 0xEC, 0xEA);
static COLORREF C_DANGER_BG_DOWN = RGB(0xF7, 0xD9, 0xD5);
static COLORREF C_DANGER_BORDER = RGB(0xE8, 0xA0, 0x97);
static COLORREF C_DANGER_TEXT = RGB(0xC0, 0x39, 0x2B);
static COLORREF C_LOG_BG = RGB(0xFF, 0xFF, 0xFF);

static void ApplyUiPalette(bool dark)
{
    g_uiDark = dark;
    if (dark)
    {
        C_BG = RGB(0x10, 0x14, 0x18);
        C_CARD = RGB(0x1A, 0x20, 0x28);
        C_BORDER = RGB(0x2A, 0x32, 0x3E);
        C_TEXT_MAIN = RGB(0xE8, 0xEE, 0xF6);
        C_TEXT_SUB = RGB(0xA7, 0xB2, 0xC2);
        C_TEXT_MUTED = RGB(0x7C, 0x87, 0x98);
        C_PRIMARY = RGB(0x35, 0xC9, 0x9A);
        C_PRIMARY_HOVER = RGB(0x48, 0xD9, 0xAC);
        C_PRIMARY_DOWN = RGB(0x2A, 0xB0, 0x87);
        C_BTN_BORDER = RGB(0x3A, 0x46, 0x56);
        C_BTN_HOVER = RGB(0x26, 0x31, 0x3F);
        C_BTN_DOWN = RGB(0x2D, 0x39, 0x49);
        C_BTN_TEXT = RGB(0xE8, 0xEE, 0xF6);
        C_INPUT_BG = RGB(0x12, 0x18, 0x20);
        C_INPUT_BORDER = RGB(0x3A, 0x46, 0x56);
        C_TRACK = RGB(0x2B, 0x34, 0x40);
        C_TRACK_BORDER = RGB(0x2B, 0x34, 0x40);
        C_SUCCESS = RGB(0x3D, 0xD5, 0x9E);
        C_WARN = RGB(0xE6, 0xA8, 0x4B);
        C_DANGER = RGB(0xF0, 0x71, 0x67);
        C_INFO = RGB(0x4D, 0xD0, 0xE1);
        C_ON_PRIMARY = RGB(0x07, 0x13, 0x0F);
        C_DD_BORDER = RGB(0x3A, 0x46, 0x56);
        C_SCROLL = RGB(0x3B, 0x47, 0x56);
        C_SCROLL_ACTIVE = RGB(0x6B, 0x7A, 0x8E);
        C_CHK_BORDER = RGB(0x5A, 0x66, 0x78);
        C_STEP_HOVER = RGB(0x26, 0x31, 0x3F);
        C_STEP_DOWN = RGB(0x2D, 0x39, 0x49);
        C_STEP_ARROW = RGB(0xE8, 0xEE, 0xF6);
        C_STEP_DISABLED = RGB(0x5A, 0x66, 0x78);
        C_BTN_DISABLED_BG = RGB(0x1A, 0x20, 0x28);
        C_BTN_DISABLED_BORDER = RGB(0x2A, 0x32, 0x3E);
        C_BTN_DISABLED_TEXT = RGB(0x5A, 0x66, 0x78);
        C_DANGER_BG = RGB(0x2A, 0x1D, 0x20);
        C_DANGER_BG_HOVER = RGB(0x36, 0x23, 0x26);
        C_DANGER_BG_DOWN = RGB(0x42, 0x29, 0x2C);
        C_DANGER_BORDER = RGB(0x8A, 0x4B, 0x49);
        C_DANGER_TEXT = RGB(0xF0, 0x71, 0x67);
        C_LOG_BG = RGB(0x0D, 0x11, 0x16);
    }
    else
    {
        C_BG = RGB(0xF5, 0xF7, 0xFA);
        C_CARD = RGB(0xFF, 0xFF, 0xFF);
        C_BORDER = RGB(0xE6, 0xEB, 0xF2);
        C_TEXT_MAIN = RGB(0x1F, 0x27, 0x33);
        C_TEXT_SUB = RGB(0x5C, 0x67, 0x75);
        C_TEXT_MUTED = RGB(0x8A, 0x94, 0xA6);
        C_PRIMARY = RGB(0x2E, 0x94, 0x8C);
        C_PRIMARY_HOVER = RGB(0x37, 0xA6, 0x9D);
        C_PRIMARY_DOWN = RGB(0x20, 0x6E, 0x69);
        C_BTN_BORDER = RGB(0xDC, 0xE3, 0xEC);
        C_BTN_HOVER = RGB(0xF4, 0xF8, 0xFC);
        C_BTN_DOWN = RGB(0xE9, 0xF0, 0xF6);
        C_BTN_TEXT = RGB(0x33, 0x40, 0x4F);
        C_INPUT_BG = RGB(0xFF, 0xFF, 0xFF);
        C_INPUT_BORDER = RGB(0xD3, 0xDB, 0xE6);
        C_TRACK = RGB(0xE6, 0xEC, 0xF3);
        C_TRACK_BORDER = RGB(0xE3, 0xE9, 0xF1);
        C_SUCCESS = RGB(0x11, 0x97, 0x6B);
        C_WARN = RGB(0xC9, 0x7A, 0x16);
        C_DANGER = RGB(0xD9, 0x53, 0x4F);
        C_INFO = RGB(0x0E, 0x8F, 0xA3);
        C_ON_PRIMARY = RGB(0xFF, 0xFF, 0xFF);
        C_DD_BORDER = RGB(0xCE, 0xD7, 0xE1);
        C_SCROLL = RGB(0xC5, 0xCE, 0xD9);
        C_SCROLL_ACTIVE = RGB(0x8F, 0x9D, 0xAD);
        C_CHK_BORDER = RGB(0xB9, 0xC0, 0xC8);
        C_STEP_HOVER = RGB(0xEC, 0xF3, 0xF6);
        C_STEP_DOWN = RGB(0xD9, 0xE7, 0xEA);
        C_STEP_ARROW = RGB(0x46, 0x53, 0x63);
        C_STEP_DISABLED = RGB(0xB4, 0xBE, 0xCC);
        C_BTN_DISABLED_BG = RGB(0xF1, 0xF3, 0xF6);
        C_BTN_DISABLED_BORDER = RGB(0xE3, 0xE8, 0xEF);
        C_BTN_DISABLED_TEXT = RGB(0xA4, 0xAC, 0xB8);
        C_DANGER_BG = RGB(0xFD, 0xF0, 0xEE);
        C_DANGER_BG_HOVER = RGB(0xFD, 0xEC, 0xEA);
        C_DANGER_BG_DOWN = RGB(0xF7, 0xD9, 0xD5);
        C_DANGER_BORDER = RGB(0xE8, 0xA0, 0x97);
        C_DANGER_TEXT = RGB(0xC0, 0x39, 0x2B);
        C_LOG_BG = RGB(0xFF, 0xFF, 0xFF);
    }
}

// 子控件背景画刷（随主题重建）
static HBRUSH UiBrushLog()
{
    static HBRUSH br = NULL;
    static COLORREF col = 0;
    if (br && col == C_LOG_BG) return br;
    if (br) DeleteObject(br);
    br = CreateSolidBrush(C_LOG_BG);
    col = C_LOG_BG;
    return br;
}

static HBRUSH UiBrushInput()
{
    static HBRUSH br = NULL;
    static COLORREF col = 0;
    if (br && col == C_INPUT_BG) return br;
    if (br) DeleteObject(br);
    br = CreateSolidBrush(C_INPUT_BG);
    col = C_INPUT_BG;
    return br;
}

static HBRUSH UiBrushCard()
{
    static HBRUSH br = NULL;
    static COLORREF col = 0;
    if (br && col == C_CARD) return br;
    if (br) DeleteObject(br);
    br = CreateSolidBrush(C_CARD);
    col = C_CARD;
    return br;
}

// Win10 2004+/Win11 暗色标题栏（DwmSetWindowAttribute 19=旧版，20=新版）
static void SetWindowDarkTitle(HWND hwnd, bool dark)
{
    if (!hwnd) return;
    HMODULE dm = GetModuleHandleW(L"dwmapi.dll");
    if (!dm) dm = LoadLibraryW(L"dwmapi.dll");
    if (!dm) return;
    typedef HRESULT (WINAPI *PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
    PFN_DwmSetWindowAttribute fn = (PFN_DwmSetWindowAttribute)GetProcAddress(dm, "DwmSetWindowAttribute");
    if (!fn) return;
    BOOL v = dark ? TRUE : FALSE;
    fn(hwnd, 20, &v, sizeof(v));
    fn(hwnd, 19, &v, sizeof(v));
    SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

static const wchar_t* APP_VERSION = L"v1.5.1";
static const wchar_t* RELEASE_URL = L"https://github.com/yss161/MCHOSE-AutoSwitch/releases/latest";

// ---------------- 全局 ----------------
static HINSTANCE g_hInst = NULL;
static HWND g_hWnd = NULL;
// 启动参数带 --classic-ui 时仍用旧 Win32 界面；默认托盘唤起独立 WPF 新界面
static bool g_classicUiMode = false;
// 新版 WPF 界面通过命名管道订阅麦克风电平
static volatile LONG g_bridgeMicOn = 0;
static volatile LONG g_uiPipeConnected = 0;
static int g_dpi = 96;
static float g_scale = 1.0f;
static GdiplusStartupInput g_gdiIn;
static ULONG_PTR g_gdiToken = 0;

static int S(int v) { return (int)(v * g_scale + 0.5f); }

// ---------------- 工具 ----------------
static std::wstring Fmt(const wchar_t* fmt, ...)
{
    wchar_t buf[1024];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, 1023, fmt, ap);
    va_end(ap);
    buf[1023] = 0;
    return std::wstring(buf);
}

static std::wstring Upper(std::wstring s)
{
    for (size_t i = 0; i < s.size(); i++) s[i] = towupper(s[i]);
    return s;
}

static bool Contains(const std::wstring& s, const wchar_t* sub)
{
    return s.find(sub) != std::wstring::npos;
}

// UTF-8 追加写文件
static void AppendUtf8(const std::wstring& path, const std::wstring& text)
{
    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    int len = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), NULL, 0, NULL, NULL);
    if (len > 0)
    {
        std::string u8(len, 0);
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), &u8[0], len, NULL, NULL);
        DWORD w = 0;
        WriteFile(h, u8.data(), (DWORD)u8.size(), &w, NULL);
    }
    CloseHandle(h);
}

// ---------------- 配置 ----------------
struct Endpoint
{
    std::wstring Id;
    std::wstring Name;
    bool Active;
};

struct PrefsT
{
    std::wstring Dir;
    std::wstring IniPath;
    std::wstring LogPath;
    std::wstring OfflineId;
    std::wstring OfflineName;
    std::wstring OnlineId;
    int PollMs;
    bool Pause;
    // 电量辅助功能：默认 15 分钟查一次；0 = 关闭自动查询
    int BatteryPollMin;
    bool ShowBatteryTray;
    bool LowBatteryNotify;
    // 手机蓝牙音频（A2DP Sink）辅助功能
    bool PhoneAudioAuto;
    std::wstring PhoneAudioDeviceId;
    std::wstring PhoneAudioDeviceName;
    bool PhoneAudioDisconnectOffline;
    bool PhoneAudioReconnectOnce;
    // 设备记忆：连上耳机前使用的默认扬声器/麦克风，断开或退出时恢复
    std::wstring SpeakerRestoreId;
    std::wstring SpeakerRestoreName;
    std::wstring MicRestoreId;
    std::wstring MicRestoreName;
    // 辅助功能：耳机连上时自动切换到耳机麦克风并解除静音
    bool MicAutoSwitch;
    // 自动更新：启动时每天检查一次（只提示，不自动安装）；记录上次检查日期
    bool AutoUpdateCheck;
    std::wstring LastUpdateCheck;
    // 旧版自绘界面主题：false=浅色（默认），true=深色
    bool UiDark;

    PrefsT() : PollMs(100), Pause(false), BatteryPollMin(15), ShowBatteryTray(true), LowBatteryNotify(true),
        PhoneAudioAuto(false), PhoneAudioDisconnectOffline(true), PhoneAudioReconnectOnce(false), MicAutoSwitch(true), AutoUpdateCheck(true), UiDark(false) {}
};

static PrefsT g_pref;
static CRITICAL_SECTION g_logLock;
static CRITICAL_SECTION g_cfgLock;
// 运行日志的最近 500 行内存副本：新版 WPF 界面通过命名管道读取，避免每次重读文件
static std::deque<std::wstring> g_logRing;
static volatile LONG g_logSeq = 0;

static void PrefsInit()
{
    wchar_t appdata[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    g_pref.Dir = (n > 0 && n < MAX_PATH) ? appdata : L".";
    g_pref.Dir += L"\\MCHOSE-AutoSwitch-Cpp";
    CreateDirectoryW(g_pref.Dir.c_str(), NULL);
    g_pref.IniPath = g_pref.Dir + L"\\settings.ini";
    g_pref.LogPath = g_pref.Dir + L"\\app.log";

    if (GetFileAttributesW(g_pref.IniPath.c_str()) == INVALID_FILE_ATTRIBUTES) return;

    wchar_t buf[2048];
    auto rd = [&](const wchar_t* key) -> std::wstring {
        buf[0] = 0;
        GetPrivateProfileStringW(L"cfg", key, L"", buf, 2047, g_pref.IniPath.c_str());
        return std::wstring(buf);
    };
    g_pref.OfflineId = rd(L"OfflineId");
    g_pref.OfflineName = rd(L"OfflineName");
    g_pref.OnlineId = rd(L"OnlineId");
    std::wstring pm = rd(L"PollMs");
    if (pm.size() > 0) g_pref.PollMs = _wtoi(pm.c_str());
    g_pref.Pause = (rd(L"PauseMonitor") == L"1");
    std::wstring bp = rd(L"BatteryPollMin");
    if (bp.size() > 0) g_pref.BatteryPollMin = _wtoi(bp.c_str());
    std::wstring sb = rd(L"ShowBatteryTray");
    if (sb.size() > 0) g_pref.ShowBatteryTray = (sb == L"1");
    std::wstring lb = rd(L"LowBatteryNotify");
    if (lb.size() > 0) g_pref.LowBatteryNotify = (lb == L"1");
    g_pref.PhoneAudioDeviceId = rd(L"PhoneAudioDeviceId");
    g_pref.PhoneAudioDeviceName = rd(L"PhoneAudioDeviceName");
    std::wstring pa = rd(L"PhoneAudioAuto");
    if (pa.size() > 0) g_pref.PhoneAudioAuto = (pa == L"1");
    std::wstring pd = rd(L"PhoneAudioDisconnectOffline");
    if (pd.size() > 0) g_pref.PhoneAudioDisconnectOffline = (pd == L"1");
    std::wstring prc = rd(L"PhoneAudioReconnectOnce");
    if (prc.size() > 0) g_pref.PhoneAudioReconnectOnce = (prc == L"1");
    g_pref.SpeakerRestoreId = rd(L"SpeakerRestoreId");
    g_pref.SpeakerRestoreName = rd(L"SpeakerRestoreName");
    g_pref.MicRestoreId = rd(L"MicRestoreId");
    g_pref.MicRestoreName = rd(L"MicRestoreName");
    std::wstring ma = rd(L"MicAutoSwitch");
    if (ma.size() > 0) g_pref.MicAutoSwitch = (ma != L"0");
    std::wstring au = rd(L"AutoUpdateCheck");
    if (au.size() > 0) g_pref.AutoUpdateCheck = (au != L"0");
    g_pref.LastUpdateCheck = rd(L"LastUpdateCheck");
    std::wstring ud = rd(L"UiDark");
    if (ud.size() > 0) g_pref.UiDark = (ud == L"1");
    if (g_pref.PollMs < 60) g_pref.PollMs = 100;
    if (g_pref.BatteryPollMin < 0) g_pref.BatteryPollMin = 15;
    if (g_pref.BatteryPollMin > 1440) g_pref.BatteryPollMin = 1440;
}

static void PrefsSave()
{
    EnterCriticalSection(&g_cfgLock);
    WritePrivateProfileStringW(L"cfg", L"OfflineId", g_pref.OfflineId.c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"OfflineName", g_pref.OfflineName.c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"OnlineId", g_pref.OnlineId.c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"PollMs", Fmt(L"%d", g_pref.PollMs).c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"PauseMonitor", g_pref.Pause ? L"1" : L"0", g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"BatteryPollMin", Fmt(L"%d", g_pref.BatteryPollMin).c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"ShowBatteryTray", g_pref.ShowBatteryTray ? L"1" : L"0", g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"LowBatteryNotify", g_pref.LowBatteryNotify ? L"1" : L"0", g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"PhoneAudioAuto", g_pref.PhoneAudioAuto ? L"1" : L"0", g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"PhoneAudioDeviceId", g_pref.PhoneAudioDeviceId.c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"PhoneAudioDeviceName", g_pref.PhoneAudioDeviceName.c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"PhoneAudioDisconnectOffline", g_pref.PhoneAudioDisconnectOffline ? L"1" : L"0", g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"PhoneAudioReconnectOnce", g_pref.PhoneAudioReconnectOnce ? L"1" : L"0", g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"SpeakerRestoreId", g_pref.SpeakerRestoreId.c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"SpeakerRestoreName", g_pref.SpeakerRestoreName.c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"MicRestoreId", g_pref.MicRestoreId.c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"MicRestoreName", g_pref.MicRestoreName.c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"MicAutoSwitch", g_pref.MicAutoSwitch ? L"1" : L"0", g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"AutoUpdateCheck", g_pref.AutoUpdateCheck ? L"1" : L"0", g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"LastUpdateCheck", g_pref.LastUpdateCheck.c_str(), g_pref.IniPath.c_str());
    WritePrivateProfileStringW(L"cfg", L"UiDark", g_pref.UiDark ? L"1" : L"0", g_pref.IniPath.c_str());
    LeaveCriticalSection(&g_cfgLock);
}

static void Log(const std::wstring& msg);

// 开机自启
static const wchar_t* RUNKEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* RUNNAME = L"MCHOSE AutoSwitch Cpp";

static bool GetAutoStart()
{
    HKEY k = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUNKEY, 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    bool has = false;
    wchar_t buf[1024];
    DWORD sz = sizeof(buf), type = 0;
    has = (RegQueryValueExW(k, RUNNAME, NULL, &type, (LPBYTE)buf, &sz) == ERROR_SUCCESS);
    RegCloseKey(k);
    return has;
}

static void SetAutoStart(bool on)
{
    HKEY k = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUNKEY, 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return;
    if (on)
    {
        wchar_t path[MAX_PATH]; path[0] = 0;
        GetModuleFileNameW(NULL, path, MAX_PATH);
        std::wstring v = Fmt(L"\"%s\"", path);
        RegSetValueExW(k, RUNNAME, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t)));
    }
    else RegDeleteValueW(k, RUNNAME);
    RegCloseKey(k);
}

// ---------------- 日志 ----------------
static void Log(const std::wstring& msg)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    std::wstring line = Fmt(L"[%04d-%02d-%02d %02d:%02d:%02d.%03d] ",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds) + msg + L"\r\n";
    std::wstring plain = line.size() >= 2 ? line.substr(0, line.size() - 2) : line;
    EnterCriticalSection(&g_logLock);
    {
        g_logRing.push_back(plain);
        while (g_logRing.size() > 500) g_logRing.pop_front();
        g_logSeq++;
    }
    // 日志超过 512 KB 就轮转成 app.log.1（只留一份旧的），防止常驻运行日志无限膨胀
    {
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if (GetFileAttributesExW(g_pref.LogPath.c_str(), GetFileExInfoStandard, &fad) &&
            fad.nFileSizeHigh == 0 && fad.nFileSizeLow > 512 * 1024)
        {
            std::wstring old = g_pref.LogPath + L".1";
            DeleteFileW(old.c_str());
            MoveFileExW(g_pref.LogPath.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING);
        }
        AppendUtf8(g_pref.LogPath, line);
    }
    LeaveCriticalSection(&g_logLock);

    // 同步一行到界面日志框（WM_APP+2 由 UI 线程处理）
    if (g_hWnd)
    {
        std::wstring* p = new std::wstring(plain);
        if (!PostMessageW(g_hWnd, (UINT)(WM_APP + 2), (WPARAM)p, 0)) delete p;
    }
}

// ---------------- COM 接口（自己声明，避免额外依赖）----------------
static const CLSID CLSID_Enumerator = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static const IID IID_IMMDeviceEnumeratorX = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static const IID IID_IMMDeviceX = { 0xD666063F, 0x1587, 0x4E43, { 0x81, 0xF1, 0xB9, 0x48, 0xE8, 0x07, 0x36, 0x3F } };
static const CLSID CLSID_PolicyConfig = { 0x870AF99C, 0x171D, 0x4F9E, { 0xAF, 0x0D, 0xE6, 0x3D, 0xF4, 0x0C, 0x2B, 0xC9 } };
static const IID IID_IPolicyConfigX = { 0xF8679F50, 0x850A, 0x41CF, { 0x9C, 0x72, 0x43, 0x0F, 0x29, 0x02, 0x90, 0xC8 } };
static const IID IID_IAudioEndpointVolumeX = { 0x5CDF2C82, 0x841E, 0x4546, { 0x97, 0x22, 0x0C, 0xF7, 0x40, 0x78, 0x22, 0x9A } };

struct IMMDeviceX : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE Activate(const IID& iid, DWORD ctx, void* p, void** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE OpenPropertyStore(DWORD access, void** store) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetId(LPWSTR* id) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetState(DWORD* state) = 0;
};

struct IMMDeviceEnumeratorX : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE EnumAudioEndpoints(int flow, DWORD mask, void** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDefaultAudioEndpoint(int flow, int role, IMMDeviceX** dev) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDevice(LPCWSTR id, IMMDeviceX** dev) = 0;
    virtual HRESULT STDMETHODCALLTYPE RegisterEndpointNotificationCallback(void* cb) = 0;
    virtual HRESULT STDMETHODCALLTYPE UnregisterEndpointNotificationCallback(void* cb) = 0;
};

struct IPolicyConfigX : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(LPCWSTR, void**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(LPCWSTR, int, void**) = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat(LPCWSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(LPCWSTR, void*, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(LPCWSTR, int, void*, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(LPCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(LPCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(LPCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(LPCWSTR, const void*, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(LPCWSTR, const void*, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(LPCWSTR id, int role) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility(LPCWSTR, int) = 0;
};

// IAudioEndpointVolume 前 13 个方法（IUnknown 之后），顺序必须与 windows SDK 一致
struct IAudioEndpointVolumeX : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE RegisterControlChangeNotify(void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE UnregisterControlChangeNotify(void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetChannelCount(UINT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMasterVolumeLevel(float, const GUID*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMasterVolumeLevelScalar(float, const GUID*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMasterVolumeLevel(float*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMasterVolumeLevelScalar(float*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetChannelVolumeLevel(UINT, float, const GUID*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetChannelVolumeLevelScalar(UINT, float, const GUID*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetChannelVolumeLevel(UINT, float*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetChannelVolumeLevelScalar(UINT, float*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMute(BOOL, const GUID*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMute(BOOL*) = 0;
};

// ---------------- 音频 ----------------
static const wchar_t* RENDER_KEY = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Render";
static const wchar_t* CAPTURE_KEY = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Capture";
static const wchar_t* PK_NAME = L"{b3f8fa53-0004-438e-9003-51a46e139bfc},6";
static const wchar_t* PK_FORM = L"{a45c254e-df1c-4efd-8020-67d146a850e0},2";

static std::wstring RegStr(HKEY root, const std::wstring& sub, const wchar_t* val)
{
    std::wstring out;
    HKEY k = NULL;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS) return out;
    wchar_t buf[1024];
    DWORD sz = sizeof(buf), type = 0;
    if (RegQueryValueExW(k, val, NULL, &type, (LPBYTE)buf, &sz) == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ))
    {
        buf[(sz / sizeof(wchar_t)) < 1023 ? (sz / sizeof(wchar_t)) : 1023] = 0;
        out = buf;
    }
    RegCloseKey(k);
    return out;
}

static std::vector<Endpoint> ListFromRegistry(const wchar_t* key, const wchar_t* idPrefix)
{
    std::vector<Endpoint> list;
    HKEY root = NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &root) != ERROR_SUCCESS) return list;

    DWORD idx = 0;
    wchar_t name[256];
    DWORD nlen = 0;
    while (true)
    {
        nlen = 255;
        if (RegEnumKeyExW(root, idx++, name, &nlen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        std::wstring guid(name, nlen);
        std::wstring sub = std::wstring(key) + L"\\" + guid;

        DWORD state = 0, sz = sizeof(state), type = 0;
        HKEY k = NULL;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, sub.c_str(), 0, KEY_READ, &k) == ERROR_SUCCESS)
        {
            RegQueryValueExW(k, L"DeviceState", NULL, &type, (LPBYTE)&state, &sz);
            RegCloseKey(k);
        }
        std::wstring props = sub + L"\\Properties";
        std::wstring devName = RegStr(HKEY_LOCAL_MACHINE, props, PK_NAME);
        if (devName.empty()) continue;
        std::wstring formName = RegStr(HKEY_LOCAL_MACHINE, props, PK_FORM);

        Endpoint ep;
        ep.Id = std::wstring(idPrefix) + guid;
        ep.Name = formName.empty() ? devName : (devName + L" (" + formName + L")");
        ep.Active = (state == 1);
        list.push_back(ep);
    }
    RegCloseKey(root);

    std::sort(list.begin(), list.end(), [](const Endpoint& a, const Endpoint& b) {
        if (a.Active != b.Active) return a.Active;
        return _wcsicmp(a.Name.c_str(), b.Name.c_str()) < 0;
        });
    return list;
}

static std::vector<Endpoint> ListRender()
{
    return ListFromRegistry(RENDER_KEY, L"{0.0.0.00000000}.");
}

static std::vector<Endpoint> ListCapture()
{
    return ListFromRegistry(CAPTURE_KEY, L"{0.0.1.00000000}.");
}

static std::wstring NameOf(const std::wstring& id)
{
    if (id.empty()) return L"(无)";
    std::vector<Endpoint> list = ListRender();
    for (size_t i = 0; i < list.size(); i++)
        if (list[i].Id == id) return list[i].Name;
    return id;
}

static std::wstring NameOfCapture(const std::wstring& id)
{
    if (id.empty()) return L"(无)";
    std::vector<Endpoint> list = ListCapture();
    for (size_t i = 0; i < list.size(); i++)
        if (list[i].Id == id) return list[i].Name;
    return id;
}

static bool IsActiveRender(const std::wstring& id)
{
    if (id.empty()) return false;
    std::vector<Endpoint> list = ListRender();
    for (size_t i = 0; i < list.size(); i++)
        if (list[i].Id == id) return list[i].Active;
    return false;
}

static bool IsActiveCapture(const std::wstring& id)
{
    if (id.empty()) return false;
    std::vector<Endpoint> list = ListCapture();
    for (size_t i = 0; i < list.size(); i++)
        if (list[i].Id == id) return list[i].Active;
    return false;
}

static bool IsHandsFreeName(const std::wstring& upperName)
{
    return Contains(upperName, L"HANDS-FREE") || Contains(upperName, L"HANDSFREE") || Contains(upperName, L"免提");
}

static std::wstring FindHeadsetId()
{
    std::vector<Endpoint> list = ListRender();
    for (size_t i = 0; i < list.size(); i++)
        if (list[i].Active && Contains(Upper(list[i].Name), L"MCHOSE")) return list[i].Id;
    return L"";
}

static bool IsHeadset(const std::wstring& id)
{
    if (id.empty()) return false;
    if (Contains(Upper(NameOf(id)), L"MCHOSE")) return true;
    std::wstring h = FindHeadsetId();
    return !h.empty() && h == id;
}

static std::wstring FindHeadsetMicId()
{
    std::vector<Endpoint> list = ListCapture();
    for (size_t i = 0; i < list.size(); i++)
    {
        if (!list[i].Active) continue;
        std::wstring un = Upper(list[i].Name);
        if (Contains(un, L"MCHOSE") && !IsHandsFreeName(un)) return list[i].Id;
    }
    return L"";
}

static bool IsHeadsetMic(const std::wstring& id)
{
    if (id.empty()) return false;
    std::wstring un = Upper(NameOfCapture(id));
    if (Contains(un, L"MCHOSE") && !IsHandsFreeName(un)) return true;
    std::wstring h = FindHeadsetMicId();
    return !h.empty() && h == id;
}

static bool IsAnyMchoseCapture(const std::wstring& id)
{
    if (id.empty()) return false;
    return Contains(Upper(NameOfCapture(id)), L"MCHOSE");
}

static Endpoint* PickDefaultOffline(std::vector<Endpoint>& holder)
{
    holder = ListRender();
    for (size_t i = 0; i < holder.size(); i++)
        if (holder[i].Active && Contains(Upper(holder[i].Name), L"REALTEK")) return &holder[i];
    for (size_t i = 0; i < holder.size(); i++)
    {
        std::wstring un = Upper(holder[i].Name);
        if (holder[i].Active && !Contains(un, L"MCHOSE") && !Contains(un, L"MIXLINE") && !Contains(un, L"NVIDIA") && !Contains(un, L"网易"))
            return &holder[i];
    }
    for (size_t i = 0; i < holder.size(); i++)
        if (holder[i].Active && !Contains(Upper(holder[i].Name), L"MCHOSE")) return &holder[i];
    return NULL;
}

static Endpoint* PickDefaultMic(std::vector<Endpoint>& holder)
{
    holder = ListCapture();
    for (size_t i = 0; i < holder.size(); i++)
        if (holder[i].Active && Contains(Upper(holder[i].Name), L"REALTEK")) return &holder[i];
    for (size_t i = 0; i < holder.size(); i++)
    {
        if (!holder[i].Active) continue;
        std::wstring un = Upper(holder[i].Name);
        if (Contains(un, L"MCHOSE") || Contains(un, L"MIXLINE") || Contains(un, L"网易") || Contains(un, L"NVIDIA")) continue;
        if (IsHandsFreeName(un)) continue;
        return &holder[i];
    }
    for (size_t i = 0; i < holder.size(); i++)
        if (holder[i].Active && !Contains(Upper(holder[i].Name), L"MCHOSE")) return &holder[i];
    return NULL;
}

static std::wstring AudioGetDefaultIdFor(int flow)
{
    std::wstring out;
    IMMDeviceEnumeratorX* en = NULL;
    if (FAILED(CoCreateInstance(CLSID_Enumerator, NULL, CLSCTX_ALL, IID_IMMDeviceEnumeratorX, (void**)&en)) || !en)
        return out;
    IMMDeviceX* dev = NULL;
    if (SUCCEEDED(en->GetDefaultAudioEndpoint(flow, 1, &dev)) && dev)
    {
        LPWSTR id = NULL;
        if (SUCCEEDED(dev->GetId(&id)) && id)
        {
            out = id;
            CoTaskMemFree(id);
        }
        dev->Release();
    }
    en->Release();
    return out;
}

static std::wstring AudioGetDefaultId()
{
    return AudioGetDefaultIdFor(0);
}

static std::wstring AudioGetDefaultCaptureId()
{
    return AudioGetDefaultIdFor(1);
}

static std::wstring AudioSetDefault(const std::wstring& id)
{
    IPolicyConfigX* pc = NULL;
    HRESULT hr = CoCreateInstance(CLSID_PolicyConfig, NULL, CLSCTX_ALL, IID_IPolicyConfigX, (void**)&pc);
    if (FAILED(hr) || !pc) return Fmt(L"CoCreate 失败 0x%08X", hr);
    std::wstring r;
    for (int role = 0; role <= 2; role++)
    {
        HRESULT h = pc->SetDefaultEndpoint(id.c_str(), role);
        r += Fmt(L"r%d=0x%08X ", role, h);
    }
    pc->Release();
    return r;
}

// 返回 "already" / "unmuted" / 失败原因
static std::wstring AudioEnsureMicUnmuted(const std::wstring& id)
{
    IMMDeviceEnumeratorX* en = NULL;
    IMMDeviceX* dev = NULL;
    IAudioEndpointVolumeX* vol = NULL;
    std::wstring result;
    HRESULT hr = CoCreateInstance(CLSID_Enumerator, NULL, CLSCTX_ALL, IID_IMMDeviceEnumeratorX, (void**)&en);
    if (FAILED(hr) || !en) { if (en) en->Release(); return Fmt(L"打开音频枚举器失败(0x%08X)", hr); }
    hr = en->GetDevice(id.c_str(), &dev);
    if (FAILED(hr) || !dev) { en->Release(); return Fmt(L"打开麦克风端点失败(0x%08X)", hr); }
    hr = dev->Activate(IID_IAudioEndpointVolumeX, CLSCTX_ALL, NULL, (void**)&vol);
    if (FAILED(hr) || !vol)
    {
        dev->Release();
        en->Release();
        return Fmt(L"打开音量接口失败(0x%08X)", hr);
    }
    BOOL muted = FALSE;
    hr = vol->GetMute(&muted);
    if (FAILED(hr)) result = Fmt(L"读取静音状态失败(0x%08X)", hr);
    else if (!muted) result = L"already";
    else
    {
        GUID ctx = { 0, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } };
        hr = vol->SetMute(FALSE, &ctx);
        if (FAILED(hr)) result = Fmt(L"取消静音失败(0x%08X)", hr);
        else result = L"unmuted";
    }
    vol->Release();
    dev->Release();
    en->Release();
    return result;
}

// ---------- 耳机麦克风卡片：音量/静音读写（只在点击/拖动时调用） ----------
static IAudioEndpointVolumeX* OpenEndpointVolume(const std::wstring& id)
{
    if (id.empty()) return NULL;
    IMMDeviceEnumeratorX* en = NULL;
    if (FAILED(CoCreateInstance(CLSID_Enumerator, NULL, CLSCTX_ALL, IID_IMMDeviceEnumeratorX, (void**)&en)) || !en)
        return NULL;
    IMMDeviceX* dev = NULL;
    if (FAILED(en->GetDevice(id.c_str(), &dev)) || !dev)
    {
        en->Release();
        return NULL;
    }
    IAudioEndpointVolumeX* vol = NULL;
    HRESULT hr = dev->Activate(IID_IAudioEndpointVolumeX, CLSCTX_ALL, NULL, (void**)&vol);
    dev->Release();
    en->Release();
    if (FAILED(hr) || !vol) return NULL;
    return vol;
}

static bool AudioGetMicState(const std::wstring& id, bool* muted, float* volume)
{
    IAudioEndpointVolumeX* vol = OpenEndpointVolume(id);
    if (!vol) return false;
    BOOL m = FALSE;
    float v = 1.0f;
    HRESULT h1 = vol->GetMute(&m);
    HRESULT h2 = vol->GetMasterVolumeLevelScalar(&v);
    vol->Release();
    if (muted) *muted = (m != FALSE);
    if (volume) *volume = v;
    return SUCCEEDED(h1) || SUCCEEDED(h2);
}

static bool AudioSetMicVolume(const std::wstring& id, float scalar)
{
    if (scalar < 0.0f) scalar = 0.0f;
    if (scalar > 1.0f) scalar = 1.0f;
    IAudioEndpointVolumeX* vol = OpenEndpointVolume(id);
    if (!vol) return false;
    GUID ctx = { 0, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } };
    HRESULT hr = vol->SetMasterVolumeLevelScalar(scalar, &ctx);
    vol->Release();
    return SUCCEEDED(hr);
}

static bool AudioSetMicMute(const std::wstring& id, bool mute)
{
    IAudioEndpointVolumeX* vol = OpenEndpointVolume(id);
    if (!vol) return false;
    GUID ctx = { 0, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } };
    HRESULT hr = vol->SetMute(mute ? TRUE : FALSE, &ctx);
    vol->Release();
    return SUCCEEDED(hr);
}

// ---------- 实时电平采集（winmm waveIn，仅主窗口可见且默认录音是耳机麦克风时运行） ----------
static HWAVEIN g_micWave = NULL;
static WAVEHDR g_micHdr[2];
static short* g_micBuf[2] = { NULL, NULL };
static bool g_micPrepared[2] = { false, false };
static std::wstring g_micId;
static std::wstring g_micName;
static bool g_micTargetOk = false;
static bool g_micMuted = false;
static bool g_micMonFailed = false;
static bool g_micLogFail = false;
static int g_micVol = 100;
static int g_micLevel = 0;            // 0~100；-1 表示电平不可用
static float g_micSmooth = 0.0f;
static int g_micTick = 0;
static DWORD g_micNextOpenTry = 0;
static bool g_micVolDragging = false;

static void MicWaveStop()
{
    if (g_micWave)
    {
        waveInStop(g_micWave);
        waveInReset(g_micWave);
        for (int i = 0; i < 2; i++)
        {
            if (g_micPrepared[i])
            {
                waveInUnprepareHeader(g_micWave, &g_micHdr[i], sizeof(WAVEHDR));
                g_micPrepared[i] = false;
            }
        }
        waveInClose(g_micWave);
        g_micWave = NULL;
    }
    for (int i = 0; i < 2; i++)
    {
        if (g_micBuf[i]) { free(g_micBuf[i]); g_micBuf[i] = NULL; }
        g_micPrepared[i] = false;
        memset(&g_micHdr[i], 0, sizeof(WAVEHDR));
    }
}

static bool MicWaveStart()
{
    MicWaveStop();
    WAVEFORMATEX fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 1;
    fmt.nSamplesPerSec = 16000;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 2;
    fmt.nAvgBytesPerSec = 32000;
    if (waveInOpen(&g_micWave, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR || !g_micWave)
    {
        g_micWave = NULL;
        return false;
    }
    for (int i = 0; i < 2; i++)
    {
        g_micBuf[i] = (short*)malloc(800 * 2);
        if (!g_micBuf[i]) { MicWaveStop(); return false; }
        memset(&g_micHdr[i], 0, sizeof(WAVEHDR));
        g_micHdr[i].lpData = (LPSTR)g_micBuf[i];
        g_micHdr[i].dwBufferLength = 800 * 2;
        if (waveInPrepareHeader(g_micWave, &g_micHdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
        {
            MicWaveStop();
            return false;
        }
        g_micPrepared[i] = true;
        if (waveInAddBuffer(g_micWave, &g_micHdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
        {
            MicWaveStop();
            return false;
        }
    }
    if (waveInStart(g_micWave) != MMSYSERR_NOERROR)
    {
        MicWaveStop();
        return false;
    }
    return true;
}

static bool MicWavePoll(float& level01)
{
    level01 = 0.0f;
    if (!g_micWave) return false;
    bool got = false;
    double sumSq = 0.0;
    long total = 0;
    for (int i = 0; i < 2; i++)
    {
        WAVEHDR& hd = g_micHdr[i];
        if ((hd.dwFlags & WHDR_DONE) == 0) continue;
        long n = (long)(hd.dwBytesRecorded / 2);
        if (n > 800) n = 800;
        for (long k = 0; k < n; k++)
        {
            double v = (double)g_micBuf[i][k] / 32768.0;
            sumSq += v * v;
        }
        total += n;
        hd.dwFlags &= ~WHDR_DONE;   // 保留 WHDR_PREPARED，不能把 dwFlags 直接清零
        hd.dwBytesRecorded = 0;
        hd.dwLoops = 0;
        waveInAddBuffer(g_micWave, &g_micHdr[i], sizeof(WAVEHDR));
        got = true;
    }
    if (!got || total <= 0) return got;
    double rms = sqrt(sumSq / (double)total);
    if (rms <= 0.00001) { level01 = 0.0f; return true; }
    double db = 20.0 * log10(rms);
    double norm = (db + 60.0) / 60.0;
    if (norm < 0.0) norm = 0.0;
    if (norm > 1.0) norm = 1.0;
    level01 = (float)norm;
    return true;
}

// 播一小段静音，把目标端点的音频引擎叫起来，缩短「切完到真的出声」的间隔
static void WakeAudio()
{
    // 用 PlaySound 播放内存里的静音 WAV
    static std::vector<BYTE> wav;
    if (wav.empty())
    {
        int rate = 8000, ms = 120;
        int dataLen = rate * ms / 1000;
        int total = 44 + dataLen;
        wav.resize(total);
        BYTE* p = &wav[0];
        memcpy(p, "RIFF", 4);
        *(int*)(p + 4) = 36 + dataLen;
        memcpy(p + 8, "WAVEfmt ", 8);
        *(int*)(p + 16) = 16;
        *(short*)(p + 20) = 1;
        *(short*)(p + 22) = 1;
        *(int*)(p + 24) = rate;
        *(int*)(p + 28) = rate;
        *(short*)(p + 32) = 1;
        *(short*)(p + 34) = 8;
        memcpy(p + 36, "data", 4);
        *(int*)(p + 40) = dataLen;
        memset(p + 44, 0x80, dataLen);
    }
    PlaySoundA((LPCSTR)&wav[0], NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

// ---------------- HID 探针 ----------------
static const BYTE PROBE_CMD[4] = { 0x55, 0x11, 0x02, 0x00 };
// MCHOSE V9 PRO 电量查询：只读命令 55 65 01，回复 55 65 <percent> <status>
static const BYTE BATTERY_CMD[3] = { 0x55, 0x65, 0x01 };

static std::vector<std::wstring> HidPaths()
{
    std::vector<std::wstring> list;
    GUID hid = { 0x4d1e55b2, 0xf16f, 0x11cf, { 0x88, 0xcb, 0x00, 0x11, 0x11, 0x00, 0x00, 0x30 } };
    HDEVINFO set = SetupDiGetClassDevsW(&hid, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE) return list;

    SP_DEVICE_INTERFACE_DATA did;
    did.cbSize = sizeof(did);
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(set, NULL, &hid, i, &did); i++)
    {
        DWORD req = 0;
        SetupDiGetDeviceInterfaceDetailW(set, &did, NULL, 0, &req, NULL);
        if (req == 0) continue;
        std::vector<BYTE> buf(req);
        SP_DEVICE_INTERFACE_DETAIL_DATA_W* det = (SP_DEVICE_INTERFACE_DETAIL_DATA_W*)&buf[0];
        det->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (SetupDiGetDeviceInterfaceDetailW(set, &did, det, req, &req, NULL))
        {
            std::wstring p = det->DevicePath;
            std::wstring lo = p;
            for (size_t k = 0; k < lo.size(); k++) lo[k] = towlower(lo[k]);
            if (Contains(lo, L"vid_291d")) list.push_back(p);
        }
    }
    SetupDiDestroyDeviceInfoList(set);
    return list;
}

static bool HidIsProbeChannel(HANDLE h)
{
    PHIDP_PREPARSED_DATA pp = NULL;
    if (!HidD_GetPreparsedData(h, &pp)) return false;
    HIDP_CAPS caps;
    bool ok = (HidP_GetCaps(pp, &caps) == HIDP_STATUS_SUCCESS) && caps.UsagePage == 0xFF90;
    HidD_FreePreparsedData(pp);
    return ok;
}

struct Probe
{
    HANDLE h;
    HANDLE ev;   // 收发共用的重叠 IO 事件，整个 Probe 生命周期只建一个
    bool batteryOk;   // 仅 V9 PRO（PID_385D）允许发送电量查询

    Probe() : h(INVALID_HANDLE_VALUE), ev(NULL), batteryOk(false) {}

    bool Open()
    {
        batteryOk = false;
        std::vector<std::wstring> paths = HidPaths();
        for (size_t i = 0; i < paths.size(); i++)
        {
            HANDLE hh = CreateFileW(paths[i].c_str(), GENERIC_READ | GENERIC_WRITE,
                FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
            if (hh == INVALID_HANDLE_VALUE) continue;
            if (HidIsProbeChannel(hh))
            {
                h = hh;
                if (!ev) ev = CreateEventW(NULL, TRUE, FALSE, NULL);
                if (!ev) { CloseHandle(h); h = INVALID_HANDLE_VALUE; return false; }
                std::wstring up = Upper(paths[i]);
                batteryOk = Contains(up, L"PID_385D");
                return true;
            }
            CloseHandle(hh);
        }
        return false;
    }

    void Close()
    {
        if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); h = INVALID_HANDLE_VALUE; }
        if (ev) { CloseHandle(ev); ev = NULL; }
        batteryOk = false;
    }

    // 一次重叠 IO，收发共用同一个事件。
    // 之前每次 Ask 里建了两次 CreateEventW 但只关掉后一个（memset(ov) 把前一个句柄冲掉了），
    // 每 100ms 泄漏一个事件句柄，长时间运行能涨到几千个。
    // 返回 1 完成 / 0 超时（已取消） / -1 设备错误（接收器可能被拔出）
    int Io(bool isWrite, BYTE* buf, int timeoutMs, DWORD* done)
    {
        OVERLAPPED ov;
        memset(&ov, 0, sizeof(ov));
        ov.hEvent = ev;
        ResetEvent(ev);
        BOOL r = isWrite ? WriteFile(h, buf, 64, NULL, &ov) : ReadFile(h, buf, 64, NULL, &ov);
        if (!r)
        {
            if (GetLastError() != ERROR_IO_PENDING) return -1;
            if (WaitForSingleObject(ev, timeoutMs) != WAIT_OBJECT_0)
            {
                CancelIo(h);
                // 等取消真正完成再返回，否则栈上的 OVERLAPPED 还可能被内核写
                DWORD dummy = 0;
                GetOverlappedResult(h, &ov, &dummy, TRUE);
                return 0;
            }
        }
        if (!GetOverlappedResult(h, &ov, done, FALSE)) return -1;
        return 1;
    }

    // 返回 1 有应答 / 0 超时或无应答 / -1 通道出错
    // 读取时若混入耳机的 55 65 电量推送，解析出来继续等 55 11，不能当探针应答
    int Ask(int timeoutMs, int* batPct = NULL, int* batStatus = NULL)
    {
        if (h == INVALID_HANDLE_VALUE || !ev) return -1;

        BYTE out[64];
        memset(out, 0, sizeof(out));
        memcpy(out, PROBE_CMD, 4);

        DWORD wrote = 0;
        int w = Io(true, out, 120, &wrote);
        if (w <= 0) return w;

        ULONGLONG deadline = GetTickCount64() + (ULONGLONG)(timeoutMs > 0 ? timeoutMs : 1);
        for (int tries = 0; tries < 4; tries++)
        {
            ULONGLONG now = GetTickCount64();
            if (now >= deadline && tries > 0) return 0;
            int remain = (int)(deadline - now);
            if (remain < 1) remain = 1;
            BYTE in[64];
            memset(in, 0, sizeof(in));
            DWORD got = 0;
            int r = Io(false, in, remain, &got);
            if (r <= 0) return r;
            if (got >= 2 && in[0] == 0x55 && in[1] == 0x11) return 1;
            if (got >= 4 && in[0] == 0x55 && in[1] == 0x65 && in[2] <= 100)
            {
                if (batPct) *batPct = in[2];
                if (batStatus) *batStatus = in[3];
                if (GetTickCount64() >= deadline) return 0;
                continue;
            }
            if (GetTickCount64() >= deadline) return 0;
        }
        return 0;
    }

    // 返回 1 收到有效电量回复 / 0 超时或无对应报告 / -1 通道出错
    int AskBattery(int timeoutMs, int* pct, int* status)
    {
        if (h == INVALID_HANDLE_VALUE || !ev) return -1;
        if (!batteryOk) return 0;

        BYTE out[64];
        memset(out, 0, sizeof(out));
        memcpy(out, BATTERY_CMD, 3);
        DWORD wrote = 0;
        int w = Io(true, out, 120, &wrote);
        if (w <= 0) return w;

        ULONGLONG deadline = GetTickCount64() + (ULONGLONG)(timeoutMs > 0 ? timeoutMs : 1);
        for (int tries = 0; tries < 4; tries++)
        {
            ULONGLONG now = GetTickCount64();
            if (now >= deadline && tries > 0) return 0;
            int remain = (int)(deadline - now);
            if (remain < 1) remain = 1;
            BYTE in[64];
            memset(in, 0, sizeof(in));
            DWORD got = 0;
            int r = Io(false, in, remain, &got);
            if (r <= 0) return r;
            if (got >= 4 && in[0] == 0x55 && in[1] == 0x65)
            {
                if (in[2] <= 100)
                {
                    if (pct) *pct = in[2];
                    if (status) *status = in[3];
                    return 1;
                }
                return 0;
            }
            if (GetTickCount64() >= deadline) return 0;
        }
        return 0;
    }
};

static void NotifyState();

// ============================================================
//  手机蓝牙音频（Windows.Media.Audio.AudioPlaybackConnection）
//  辅助功能：耳机就绪后自动把已配对手机的蓝牙音频接到电脑。
//  直接使用 WinRT 的 ABI（combase.dll 动态取函数），不依赖 MinGW
//  的 windows.media.audio.h，也不引入任何额外 exe。
// ============================================================
typedef void* HSTRING;

static const IID IID_APCStaticsX = { 0xe60963a2, 0x69e6, 0x5ffc, { 0x9e, 0x13, 0x82, 0x4a, 0x85, 0x21, 0x3d, 0xaf } };
static const IID IID_ClosableX = { 0x30d5a829, 0x7fa4, 0x4026, { 0x83, 0xbb, 0xd7, 0x5b, 0xae, 0x4e, 0xa9, 0x9e } };
static const IID IID_DeviceInfoStaticsX = { 0xc17f100e, 0x3a46, 0x4a78, { 0x80, 0x13, 0x76, 0x9d, 0xc9, 0xb9, 0x73, 0x90 } };
static const IID IID_AsyncInfoX = { 0x00000036, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

struct IUnknownAbiX
{
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) = 0;
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;
    virtual ULONG STDMETHODCALLTYPE Release() = 0;
};

struct IInspectableAbiX : public IUnknownAbiX
{
    virtual HRESULT STDMETHODCALLTYPE GetIids(ULONG* count, IID** iids) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING* name) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTrustLevel(int* level) = 0;
};

struct IAsyncInfoAbiX : public IInspectableAbiX
{
    virtual HRESULT STDMETHODCALLTYPE get_Id(UINT32* id) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Status(int* status) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ErrorCode(HRESULT* err) = 0;
    virtual HRESULT STDMETHODCALLTYPE Cancel() = 0;
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
};

struct IAsyncOperationAbiX : public IInspectableAbiX
{
    // 前两个槽位只占位；这里只调用 GetResults（vtable 第 8 槽）
    virtual HRESULT STDMETHODCALLTYPE put_Completed(void* handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Completed(void** handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResults(void** result) = 0;
};

struct IDeviceInformationAbiX : public IInspectableAbiX
{
    virtual HRESULT STDMETHODCALLTYPE get_Id(HSTRING* id) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Name(HSTRING* name) = 0;
};

struct IDeviceInformationStaticsAbiX : public IInspectableAbiX
{
    virtual HRESULT STDMETHODCALLTYPE CreateFromIdAsync(HSTRING id, void** op) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateFromIdAsyncAdditionalProperties(HSTRING id, void* props, void** op) = 0;
    virtual HRESULT STDMETHODCALLTYPE FindAllAsync(void** op) = 0;
    virtual HRESULT STDMETHODCALLTYPE FindAllAsyncDeviceClass(int cls, void** op) = 0;
    virtual HRESULT STDMETHODCALLTYPE FindAllAsyncAqsFilter(HSTRING filter, void** op) = 0;
};

struct IVectorViewAbiX : public IInspectableAbiX
{
    virtual HRESULT STDMETHODCALLTYPE GetAt(UINT32 index, IDeviceInformationAbiX** item) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Size(UINT32* size) = 0;
};

struct IAudioPlaybackConnectionOpenResultAbiX : public IInspectableAbiX
{
    virtual HRESULT STDMETHODCALLTYPE get_Status(int* status) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ExtendedError(HRESULT* err) = 0;
};

struct IAudioPlaybackConnectionAbiX : public IInspectableAbiX
{
    virtual HRESULT STDMETHODCALLTYPE Start() = 0;
    virtual HRESULT STDMETHODCALLTYPE StartAsync(void** op) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_DeviceId(HSTRING* id) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_State(int* st) = 0;
    virtual HRESULT STDMETHODCALLTYPE Open(IAudioPlaybackConnectionOpenResultAbiX** res) = 0;
    virtual HRESULT STDMETHODCALLTYPE OpenAsync(void** op) = 0;
};

struct IAudioPlaybackConnectionStaticsAbiX : public IInspectableAbiX
{
    virtual HRESULT STDMETHODCALLTYPE GetDeviceSelector(HSTRING* selector) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryCreateFromId(HSTRING id, IAudioPlaybackConnectionAbiX** conn) = 0;
};

struct IClosableAbiX : public IInspectableAbiX
{
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
};

struct WinRtApiX
{
    HMODULE mod;
    HRESULT (WINAPI* RoInitialize)(int mode);
    void (WINAPI* RoUninitialize)();
    HRESULT (WINAPI* RoGetActivationFactory)(HSTRING cls, REFIID iid, void** out);
    HRESULT (WINAPI* WindowsCreateString)(PCWSTR src, UINT32 len, HSTRING* out);
    HRESULT (WINAPI* WindowsDeleteString)(HSTRING s);
    PCWSTR (WINAPI* WindowsGetStringRawBuffer)(HSTRING s, UINT32* len);
    bool ready;
};

static WinRtApiX g_winrt = { 0 };
static INIT_ONCE g_winrtOnce = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK WinRtInitOnce(PINIT_ONCE, PVOID, PVOID*)
{
    g_winrt.mod = LoadLibraryW(L"combase.dll");
    if (!g_winrt.mod) return TRUE;
    g_winrt.RoInitialize = (HRESULT (WINAPI*)(int))GetProcAddress(g_winrt.mod, "RoInitialize");
    g_winrt.RoUninitialize = (void (WINAPI*)())GetProcAddress(g_winrt.mod, "RoUninitialize");
    g_winrt.RoGetActivationFactory = (HRESULT (WINAPI*)(HSTRING, REFIID, void**))GetProcAddress(g_winrt.mod, "RoGetActivationFactory");
    g_winrt.WindowsCreateString = (HRESULT (WINAPI*)(PCWSTR, UINT32, HSTRING*))GetProcAddress(g_winrt.mod, "WindowsCreateString");
    g_winrt.WindowsDeleteString = (HRESULT (WINAPI*)(HSTRING))GetProcAddress(g_winrt.mod, "WindowsDeleteString");
    g_winrt.WindowsGetStringRawBuffer = (PCWSTR (WINAPI*)(HSTRING, UINT32*))GetProcAddress(g_winrt.mod, "WindowsGetStringRawBuffer");
    g_winrt.ready = g_winrt.RoInitialize && g_winrt.RoUninitialize && g_winrt.RoGetActivationFactory &&
        g_winrt.WindowsCreateString && g_winrt.WindowsDeleteString && g_winrt.WindowsGetStringRawBuffer;
    return TRUE;
}

static bool WinRtReady()
{
    InitOnceExecuteOnce(&g_winrtOnce, WinRtInitOnce, NULL, NULL);
    return g_winrt.ready;
}

struct WinRtScopeX
{
    bool ok;
    WinRtScopeX() : ok(false)
    {
        if (WinRtReady())
        {
            HRESULT hr = g_winrt.RoInitialize(1);   // RO_INIT_MULTITHREADED
            ok = SUCCEEDED(hr);
        }
    }
    ~WinRtScopeX() { if (ok && g_winrt.RoUninitialize) g_winrt.RoUninitialize(); }
};

static std::wstring WinRtTakeHString(HSTRING h)
{
    std::wstring out;
    if (!h || !g_winrt.WindowsGetStringRawBuffer) return out;
    UINT32 len = 0;
    PCWSTR p = g_winrt.WindowsGetStringRawBuffer(h, &len);
    if (p && len > 0) out.assign(p, len);
    if (g_winrt.WindowsDeleteString) g_winrt.WindowsDeleteString(h);
    return out;
}

struct WinRtHStrX
{
    HSTRING h;
    WinRtHStrX() : h(NULL) {}
    explicit WinRtHStrX(const std::wstring& s) : h(NULL)
    {
        if (g_winrt.WindowsCreateString) g_winrt.WindowsCreateString(s.c_str(), (UINT32)s.size(), &h);
    }
    ~WinRtHStrX() { if (h && g_winrt.WindowsDeleteString) g_winrt.WindowsDeleteString(h); }
};

static std::wstring HrHex(HRESULT hr)
{
    return Fmt(L"0x%08X", (unsigned int)hr);
}

static bool WinRtPhoneSupportedNow()
{
    WinRtScopeX scope;
    if (!scope.ok) return false;
    IAudioPlaybackConnectionStaticsAbiX* statics = NULL;
    WinRtHStrX cls(L"Windows.Media.Audio.AudioPlaybackConnection");
    HRESULT hr = g_winrt.RoGetActivationFactory(cls.h, IID_APCStaticsX, (void**)&statics);
    if (FAILED(hr) || !statics) return false;
    statics->Release();
    return true;
}

struct PhoneDeviceX
{
    std::wstring Id;
    std::wstring Name;
};

// 异步操作等待：轮询 IAsyncInfo::Status，完成后返回结果（失败返回错误码）
static HRESULT WinRtWaitAsyncOp(IAsyncOperationAbiX* op, void** result, DWORD timeoutMs)
{
    if (!op) return E_POINTER;
    IAsyncInfoAbiX* info = NULL;
    HRESULT hr = op->QueryInterface(IID_AsyncInfoX, (void**)&info);
    if (FAILED(hr) || !info) return FAILED(hr) ? hr : E_NOINTERFACE;

    ULONGLONG deadline = GetTickCount64() + timeoutMs;
    int st = 0;
    HRESULT err = S_OK;
    for (;;)
    {
        hr = info->get_Status(&st);
        if (FAILED(hr)) { info->Release(); return hr; }
        if (st != 0) break;   // 0 = Started
        if (GetTickCount64() >= deadline)
        {
            info->Cancel();
            info->Release();
            return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        }
        Sleep(10);
    }
    if (st == 3) { info->get_ErrorCode(&err); info->Release(); return FAILED(err) ? err : E_FAIL; }
    info->Release();
    if (st != 1) return E_ABORT;   // 2 = Canceled
    return op->GetResults(result);
}

static std::vector<PhoneDeviceX> WinRtListPhoneDevices(std::wstring* errOut)
{
    std::vector<PhoneDeviceX> list;
    WinRtScopeX scope;
    if (!scope.ok)
    {
        if (errOut) *errOut = L"系统不支持 WinRT";
        return list;
    }

    WinRtHStrX clsDev(L"Windows.Devices.Enumeration.DeviceInformation");
    IDeviceInformationStaticsAbiX* devStatics = NULL;
    HRESULT hr = g_winrt.RoGetActivationFactory(clsDev.h, IID_DeviceInfoStaticsX, (void**)&devStatics);
    if (FAILED(hr) || !devStatics)
    {
        if (errOut) *errOut = L"无法访问设备枚举接口（" + HrHex(hr) + L"）";
        return list;
    }

    WinRtHStrX clsApc(L"Windows.Media.Audio.AudioPlaybackConnection");
    IAudioPlaybackConnectionStaticsAbiX* apcStatics = NULL;
    hr = g_winrt.RoGetActivationFactory(clsApc.h, IID_APCStaticsX, (void**)&apcStatics);
    if (FAILED(hr) || !apcStatics)
    {
        devStatics->Release();
        if (errOut) *errOut = L"当前系统不支持手机音频（" + HrHex(hr) + L"）";
        return list;
    }

    HSTRING sel = NULL;
    hr = apcStatics->GetDeviceSelector(&sel);
    apcStatics->Release();
    if (FAILED(hr) || !sel)
    {
        devStatics->Release();
        if (errOut) *errOut = L"获取设备选择器失败（" + HrHex(hr) + L"）";
        return list;
    }

    IAsyncOperationAbiX* op = NULL;
    hr = devStatics->FindAllAsyncAqsFilter(sel, (void**)&op);
    g_winrt.WindowsDeleteString(sel);
    devStatics->Release();
    if (FAILED(hr) || !op)
    {
        if (errOut) *errOut = L"查找已配对手机失败（" + HrHex(hr) + L"）";
        return list;
    }

    IVectorViewAbiX* vec = NULL;
    hr = WinRtWaitAsyncOp(op, (void**)&vec, 8000);
    op->Release();
    if (FAILED(hr) || !vec)
    {
        if (errOut) *errOut = L"查找已配对手机超时或失败（" + HrHex(hr) + L"）";
        return list;
    }

    UINT32 count = 0;
    if (SUCCEEDED(vec->get_Size(&count)))
    {
        for (UINT32 i = 0; i < count; i++)
        {
            IDeviceInformationAbiX* dev = NULL;
            if (FAILED(vec->GetAt(i, &dev)) || !dev) continue;
            PhoneDeviceX pd;
            HSTRING hid = NULL, hname = NULL;
            if (SUCCEEDED(dev->get_Id(&hid))) pd.Id = WinRtTakeHString(hid);
            if (SUCCEEDED(dev->get_Name(&hname))) pd.Name = WinRtTakeHString(hname);
            dev->Release();
            if (!pd.Id.empty()) list.push_back(pd);
        }
    }
    vec->Release();

    std::sort(list.begin(), list.end(), [](const PhoneDeviceX& a, const PhoneDeviceX& b) {
        return _wcsicmp(a.Name.c_str(), b.Name.c_str()) < 0;
    });
    return list;
}

static void WinRtClosePhoneConn(IAudioPlaybackConnectionAbiX* conn)
{
    if (!conn) return;
    IClosableAbiX* cl = NULL;
    if (SUCCEEDED(conn->QueryInterface(IID_ClosableX, (void**)&cl)) && cl)
    {
        cl->Close();
        cl->Release();
    }
    conn->Release();
}

static int WinRtPhoneConnState(IAudioPlaybackConnectionAbiX* conn)
{
    if (!conn) return -1;
    int st = -1;
    if (FAILED(conn->get_State(&st))) return -1;
    return st;   // 0 = Closed, 1 = Opened
}

static bool WinRtOpenPhoneConn(const std::wstring& devId, IAudioPlaybackConnectionAbiX** outConn, std::wstring* errOut)
{
    *outConn = NULL;
    WinRtScopeX scope;
    if (!scope.ok)
    {
        if (errOut) *errOut = L"系统不支持 WinRT";
        return false;
    }

    WinRtHStrX clsApc(L"Windows.Media.Audio.AudioPlaybackConnection");
    IAudioPlaybackConnectionStaticsAbiX* statics = NULL;
    HRESULT hr = g_winrt.RoGetActivationFactory(clsApc.h, IID_APCStaticsX, (void**)&statics);
    if (FAILED(hr) || !statics)
    {
        if (errOut) *errOut = L"当前系统不支持手机音频（" + HrHex(hr) + L"）";
        return false;
    }

    WinRtHStrX hId(devId);
    IAudioPlaybackConnectionAbiX* conn = NULL;
    hr = statics->TryCreateFromId(hId.h, &conn);
    statics->Release();
    if (FAILED(hr) || !conn)
    {
        if (errOut) *errOut = L"无法创建设备连接（" + HrHex(hr) + L"）";
        return false;
    }

    hr = conn->Start();
    if (FAILED(hr))
    {
        if (errOut) *errOut = L"启动 A2DP Sink 失败（" + HrHex(hr) + L"）";
        WinRtClosePhoneConn(conn);
        return false;
    }

    IAudioPlaybackConnectionOpenResultAbiX* res = NULL;
    hr = conn->Open(&res);
    if (FAILED(hr) || !res)
    {
        if (errOut) *errOut = L"连接请求失败（" + HrHex(hr) + L"）";
        WinRtClosePhoneConn(conn);
        return false;
    }

    int status = 3;
    res->get_Status(&status);
    HRESULT ext = S_OK;
    res->get_ExtendedError(&ext);
    res->Release();

    if (status != 0)
    {
        if (status == 1) *errOut = L"请求超时（手机可能不在附近或蓝牙未开启）";
        else if (status == 2) *errOut = L"被系统拒绝（请检查蓝牙开关或手机是否已连接其它设备）";
        else *errOut = L"连接失败（" + HrHex(ext) + L"）";
        WinRtClosePhoneConn(conn);
        return false;
    }

    *outConn = conn;
    return true;
}

// ---- 手机音频后台状态机 ----
enum {
    PH_OFF = 0,
    PH_CONNECTING = 1,
    PH_CONNECTED = 2,
    PH_ERROR = 3,
    PH_UNSUPPORTED = 4,
    PH_PAUSED = 5
};

static volatile LONG g_phoneHeadsetReady = 0;
static volatile LONG g_phoneReqConnect = 0;
static volatile LONG g_phoneReqDisconnect = 0;
static volatile LONG g_phoneStop = 0;
static volatile LONG g_phoneState = PH_OFF;
static HANDLE g_phoneWake = NULL;
static HANDLE g_phoneThread = NULL;
static CRITICAL_SECTION g_phoneLock;
static std::wstring g_phoneDetail;
static std::wstring g_phoneStateDev;
static volatile LONG g_phoneSupportChecked = 0;
static volatile LONG g_phoneSupported = 0;

struct PhoneCfgT
{
    bool autoConnect;
    bool offlineDisconnect;
    bool reconnectOnce;
    bool paused;
    std::wstring devId;
    std::wstring devName;
    PhoneCfgT() : autoConnect(false), offlineDisconnect(true), reconnectOnce(false), paused(false) {}
};
static PhoneCfgT g_phoneCfg;
static volatile LONG g_phoneCfgVer = 0;

static bool PhoneSupported()
{
    return InterlockedCompareExchange(&g_phoneSupportChecked, 0, 0) != 0 &&
        InterlockedCompareExchange(&g_phoneSupported, 0, 0) != 0;
}

static bool PhoneSupportChecked()
{
    return InterlockedCompareExchange(&g_phoneSupportChecked, 0, 0) != 0;
}

static void PhoneRememberSupport(bool ok)
{
    InterlockedExchange(&g_phoneSupported, ok ? 1 : 0);
    InterlockedExchange(&g_phoneSupportChecked, 1);
}

static void PhonePublish(int state, const std::wstring& detail, const std::wstring& dev)
{
    EnterCriticalSection(&g_phoneLock);
    InterlockedExchange(&g_phoneState, state);
    g_phoneDetail = detail;
    g_phoneStateDev = dev;
    LeaveCriticalSection(&g_phoneLock);
    NotifyState();
}

static void PhoneGetUiState(int* state, std::wstring* detail, std::wstring* dev)
{
    EnterCriticalSection(&g_phoneLock);
    if (state) *state = InterlockedCompareExchange(&g_phoneState, 0, 0);
    if (detail) *detail = g_phoneDetail;
    if (dev) *dev = g_phoneStateDev;
    LeaveCriticalSection(&g_phoneLock);
}

static void PhoneWake()
{
    if (g_phoneWake) SetEvent(g_phoneWake);
}

static void PhoneWait(int ms)
{
    if (g_phoneWake) WaitForSingleObject(g_phoneWake, (DWORD)ms);
    else Sleep((DWORD)ms);
}

static void PhoneSyncConfig()
{
    PhoneCfgT n;
    n.autoConnect = g_pref.PhoneAudioAuto;
    n.offlineDisconnect = g_pref.PhoneAudioDisconnectOffline;
    n.reconnectOnce = g_pref.PhoneAudioReconnectOnce;
    n.paused = g_pref.Pause;
    n.devId = g_pref.PhoneAudioDeviceId;
    n.devName = g_pref.PhoneAudioDeviceName;

    EnterCriticalSection(&g_phoneLock);
    bool changed = (n.autoConnect != g_phoneCfg.autoConnect) ||
        (n.offlineDisconnect != g_phoneCfg.offlineDisconnect) ||
        (n.paused != g_phoneCfg.paused) ||
        (n.devId != g_phoneCfg.devId) ||
        (n.devName != g_phoneCfg.devName);
    g_phoneCfg = n;   // reconnectOnce 等非核心项也同步，但不触发断开重连
    if (changed) InterlockedIncrement(&g_phoneCfgVer);
    LeaveCriticalSection(&g_phoneLock);
    PhoneWake();
}

static void PhoneGetCfg(PhoneCfgT* out, LONG* verOut)
{
    EnterCriticalSection(&g_phoneLock);
    *out = g_phoneCfg;
    if (verOut) *verOut = InterlockedCompareExchange(&g_phoneCfgVer, 0, 0);
    LeaveCriticalSection(&g_phoneLock);
}

static void PhoneSetHeadsetReady(bool ready)
{
    InterlockedExchange(&g_phoneHeadsetReady, ready ? 1 : 0);
    PhoneWake();
}

static void PhoneRequestConnect()
{
    InterlockedExchange(&g_phoneReqConnect, 1);
    PhoneWake();
}

static void PhoneRequestDisconnect()
{
    InterlockedExchange(&g_phoneReqDisconnect, 1);
    PhoneWake();
}

// ---- 手机蓝牙连接状态检测（只读，不发起蓝牙查询/连接） ----
// 用来在“耳机保持连接、手机当时不在/蓝牙没开”时等待手机蓝牙重新连上，
// 检测到后由后台状态机自动连接手机音频。只枚举系统缓存的已记住设备，开销很小。
#pragma pack(push, 8)
struct PhoneBtSearchX
{
    DWORD dwSize;
    BOOL fReturnAuthenticated;
    BOOL fReturnRemembered;
    BOOL fReturnUnknown;
    BOOL fReturnConnected;
    BOOL fIssueInquiry;
    UCHAR cTimeoutMultiplier;
    HANDLE hRadio;
};
struct PhoneBtInfoX
{
    DWORD dwSize;
    ULONGLONG Address;
    ULONG ulClassofDevice;
    BOOL fConnected;
    BOOL fRemembered;
    BOOL fAuthenticated;
    SYSTEMTIME stLastSeen;
    SYSTEMTIME stLastUsed;
    WCHAR szName[248];
};
#pragma pack(pop)
#if defined(_WIN64)
static_assert(sizeof(PhoneBtSearchX) == 40, "PhoneBtSearchX layout mismatch");
static_assert(sizeof(PhoneBtInfoX) == 560, "PhoneBtInfoX layout mismatch");
#endif

struct PhoneBtApiX
{
    bool tried = false;
    bool ok = false;
    void* (WINAPI* FindFirst)(PhoneBtSearchX*, PhoneBtInfoX*) = nullptr;
    BOOL (WINAPI* FindNext)(void*, PhoneBtInfoX*) = nullptr;
    BOOL (WINAPI* CloseFind)(void*) = nullptr;
};
static PhoneBtApiX g_phoneBtApi;

static bool PhoneBtLoadApi()
{
    if (g_phoneBtApi.tried) return g_phoneBtApi.ok;
    g_phoneBtApi.tried = true;
    HMODULE mod = LoadLibraryW(L"bthprops.cpl");
    if (!mod) return false;
    g_phoneBtApi.FindFirst = (void* (WINAPI*)(PhoneBtSearchX*, PhoneBtInfoX*))GetProcAddress(mod, "BluetoothFindFirstDevice");
    g_phoneBtApi.FindNext = (BOOL (WINAPI*)(void*, PhoneBtInfoX*))GetProcAddress(mod, "BluetoothFindNextDevice");
    g_phoneBtApi.CloseFind = (BOOL (WINAPI*)(void*))GetProcAddress(mod, "BluetoothFindDeviceClose");
    g_phoneBtApi.ok = g_phoneBtApi.FindFirst && g_phoneBtApi.FindNext && g_phoneBtApi.CloseFind;
    return g_phoneBtApi.ok;
}

static int PhoneHexVal(wchar_t c)
{
    if (c >= L'0' && c <= L'9') return (int)(c - L'0');
    if (c >= L'a' && c <= L'f') return (int)(c - L'a') + 10;
    if (c >= L'A' && c <= L'F') return (int)(c - L'A') + 10;
    return -1;
}

static bool PhoneParseHex12At(const std::wstring& s, size_t start, ULONGLONG* out)
{
    if (start + 12 > s.size()) return false;
    if (start > 0 && PhoneHexVal(s[start - 1]) >= 0) return false;
    if (start + 12 < s.size() && PhoneHexVal(s[start + 12]) >= 0) return false;
    ULONGLONG v = 0;
    for (size_t i = 0; i < 12; i++)
    {
        int d = PhoneHexVal(s[start + i]);
        if (d < 0) return false;
        v = (v << 4) | (ULONGLONG)d;
    }
    *out = v;
    return true;
}

static bool PhoneBtAddressFromId(const std::wstring& id, ULONGLONG* out)
{
    *out = 0;
    size_t p = id.find(L"&0&");
    if (p != std::wstring::npos && PhoneParseHex12At(id, p + 3, out)) return true;
    for (size_t i = 0; i + 12 <= id.size(); i++)
    {
        if (PhoneHexVal(id[i]) < 0) continue;
        if (PhoneParseHex12At(id, i, out)) return true;
    }
    return false;
}

static bool PhoneBtConnected(const std::wstring& devId)
{
    ULONGLONG addr = 0;
    if (!PhoneBtAddressFromId(devId, &addr)) return false;
    if (!PhoneBtLoadApi()) return false;
    PhoneBtSearchX sp;
    ZeroMemory(&sp, sizeof(sp));
    sp.dwSize = sizeof(sp);
    sp.fReturnAuthenticated = TRUE;
    sp.fReturnRemembered = TRUE;
    sp.fReturnUnknown = FALSE;
    sp.fReturnConnected = TRUE;
    sp.fIssueInquiry = FALSE;
    PhoneBtInfoX info;
    ZeroMemory(&info, sizeof(info));
    info.dwSize = sizeof(info);
    void* h = g_phoneBtApi.FindFirst(&sp, &info);
    if (!h) return false;
    bool connected = false;
    do
    {
        if (info.Address == addr) { connected = (info.fConnected != 0); break; }
    } while (g_phoneBtApi.FindNext(h, &info));
    g_phoneBtApi.CloseFind(h);
    return connected;
}

static DWORD WINAPI PhoneAudioProc(LPVOID)
{
    WinRtScopeX workerScope;
    bool supported = WinRtPhoneSupportedNow();
    PhoneRememberSupport(supported);
    if (!supported) NotifyState();

    IAudioPlaybackConnectionAbiX* conn = NULL;
    LONG seenCfg = -1;
    bool seenHeadset = false;
    bool seenPaused = false;
    int attempts = 0;
    ULONGLONG nextAt = 0;
    bool exhausted = false;
    bool suppressed = false;
    bool manual = false;
    int reconnectStage = 0;   // 0=无 1=等待自动断开 2=等待自动重连
    ULONGLONG reconnectAt = 0;
    bool reconnectDone = false;
    bool btWait = false, btNeedDrop = false;

    while (InterlockedCompareExchange(&g_phoneStop, 0, 0) == 0)
    {
        PhoneCfgT cfg;
        LONG ver = 0;
        PhoneGetCfg(&cfg, &ver);

        // 1) 配置变更：断开旧连接，清空重试/手动状态
        if (ver != seenCfg)
        {
            bool first = (seenCfg < 0);
            seenCfg = ver;
            if (!first)
            {
                if (conn) { WinRtClosePhoneConn(conn); conn = NULL; Log(L"[手机音频] 设置已变更，已断开手机音频"); }
                attempts = 0; nextAt = 0; exhausted = false; suppressed = false; manual = false;
                reconnectStage = 0; reconnectDone = false; btWait = false; btNeedDrop = false;
            }
        }

        // 2) 手动请求
        if (InterlockedExchange(&g_phoneReqDisconnect, 0) != 0)
        {
            if (conn) { WinRtClosePhoneConn(conn); conn = NULL; }
            manual = false; suppressed = true; exhausted = false; attempts = 0; nextAt = 0;
            reconnectStage = 0; btWait = false; btNeedDrop = false; reconnectDone = true;
            PhonePublish(PH_OFF, L"已手动断开", cfg.devName);
            Log(L"[手机音频] 已手动断开");
        }
        if (InterlockedExchange(&g_phoneReqConnect, 0) != 0)
        {
            bool headsetNow = InterlockedCompareExchange(&g_phoneHeadsetReady, 0, 0) != 0;
            if (!supported) PhonePublish(PH_UNSUPPORTED, L"当前系统不支持（需要 Windows 10 2004 及以上）", cfg.devName);
            else if (cfg.devId.empty()) PhonePublish(PH_ERROR, L"请先选择手机设备", cfg.devName);
            else if (!headsetNow) PhonePublish(PH_ERROR, L"请先连接耳机", cfg.devName);
            else if (!conn)
            {
                manual = true; suppressed = false; exhausted = false; attempts = 0; nextAt = 0;
                reconnectStage = 0; btWait = false; btNeedDrop = false; reconnectDone = true;
                Log(L"[手机音频] 手动连接手机音频");
            }
        }

        // 3) 耳机状态 / 暂停变化
        bool headset = InterlockedCompareExchange(&g_phoneHeadsetReady, 0, 0) != 0;
        bool paused = cfg.paused;
        if (headset != seenHeadset)
        {
            seenHeadset = headset;
            attempts = 0; nextAt = 0; exhausted = false; suppressed = false; manual = false;
            reconnectStage = 0; reconnectDone = false; btWait = false; btNeedDrop = false;
            if (headset && !conn) Log(L"[手机音频] 耳机已就绪，准备连接手机音频");
        }
        if (paused != seenPaused)
        {
            seenPaused = paused;
            attempts = 0; nextAt = 0; exhausted = false;
            reconnectStage = 0; reconnectDone = false; btWait = false; btNeedDrop = false;
        }

        if (!supported)
        {
            if (conn) { WinRtClosePhoneConn(conn); conn = NULL; }
            reconnectStage = 0; btWait = false; btNeedDrop = false;
            PhonePublish(PH_UNSUPPORTED, L"当前系统不支持（需要 Windows 10 2004 及以上）", cfg.devName);
            PhoneWait(200);
            continue;
        }

        if (paused)
        {
            if (conn) { WinRtClosePhoneConn(conn); conn = NULL; Log(L"[手机音频] 监控已暂停，已断开手机音频"); }
            reconnectStage = 0; btWait = false; btNeedDrop = false;
            PhonePublish(PH_PAUSED, L"监控已暂停", cfg.devName);
            PhoneWait(150);
            continue;
        }

        std::wstring devName = cfg.devName.empty() ? L"已选手机" : cfg.devName;

        // 4) 耳机未就绪：默认断开；关闭“断开时同时断开”时只保留已有连接，不再新连
        if (!headset)
        {
            reconnectStage = 0; btWait = false; btNeedDrop = false;
            if (cfg.offlineDisconnect)
            {
                if (conn) { WinRtClosePhoneConn(conn); conn = NULL; Log(L"[手机音频] 耳机已断开，已断开手机音频"); }
                PhonePublish(PH_OFF, L"等待耳机连接", devName);
                attempts = 0; nextAt = 0; exhausted = false; suppressed = false; manual = false;
                reconnectDone = false;
            }
            else
            {
                if (conn)
                {
                    int st = WinRtPhoneConnState(conn);
                    if (st == 1) PhonePublish(PH_CONNECTED, L"已保留连接（耳机未连接）", devName);
                    else { WinRtClosePhoneConn(conn); conn = NULL; PhonePublish(PH_OFF, L"等待耳机连接", devName); }
                }
                else PhonePublish(PH_OFF, L"等待耳机连接", devName);
            }
            PhoneWait(200);
            continue;
        }

        bool autoWanted = cfg.autoConnect && !cfg.devId.empty() && !suppressed && !exhausted;
        bool manualWanted = manual && !cfg.devId.empty() && !exhausted;
        bool should = autoWanted || manualWanted;

        // 5) 不需要连接就断开
        if (!should)
        {
            reconnectStage = 0; btWait = false; btNeedDrop = false;
            if (conn) { WinRtClosePhoneConn(conn); conn = NULL; Log(L"[手机音频] 已断开手机音频"); }
            if (cfg.autoConnect && cfg.devId.empty()) PhonePublish(PH_OFF, L"未选择手机设备", devName);
            else if (suppressed) PhonePublish(PH_OFF, L"已手动断开", devName);
            else if (exhausted) { /* 保持上次错误状态 */ }
            else PhonePublish(PH_OFF, L"未启用（勾选自动连接或点“立即连接”）", devName);
            PhoneWait(150);
            continue;
        }

        // 5.1) 用户中途关闭“首次连接后自动重连”时，取消尚未执行的断开
        if (reconnectStage == 1 && !cfg.reconnectOnce) reconnectStage = 0;

        // 5.2) 首次连接成功后的自动断开重连（只对自动连接、每个耳机周期只做一次）
        if (reconnectStage == 1 && conn)
        {
            int cst = WinRtPhoneConnState(conn);
            if (cst != 1)
            {
                reconnectStage = 0; reconnectDone = false;   // 自然断开，交给后面常规断线重连
            }
            else if (GetTickCount64() < reconnectAt)
            {
                PhonePublish(PH_CONNECTED, L"准备自动重连（修复首次无声）…", devName);
                PhoneWait(100);
                continue;
            }
            else
            {
                WinRtClosePhoneConn(conn); conn = NULL;
                reconnectStage = 2; reconnectAt = GetTickCount64() + 1500;
                Log(L"[手机音频] 首次连接后自动重连：已断开，约 1.5 秒后重新连接");
                PhonePublish(PH_CONNECTING, L"正在自动重连（修复首次无声）…", devName);
                PhoneWait(100);
                continue;
            }
        }
        if (reconnectStage == 2)
        {
            if (GetTickCount64() < reconnectAt)
            {
                PhonePublish(PH_CONNECTING, L"正在自动重连（修复首次无声）…", devName);
                PhoneWait(100);
                continue;
            }
            reconnectStage = 0;
            attempts = 0; exhausted = false; nextAt = 0; manual = false;
            Log(L"[手机音频] 开始自动重连手机音频");
        }

        // 5.3) 等待检测到手机蓝牙连接（耳机保持连接、自动连接开启时）
        if (btWait && !conn)
        {
            bool btOn = PhoneBtConnected(cfg.devId);
            if (btOn && !btNeedDrop)
            {
                btWait = false; attempts = 0; exhausted = false; nextAt = 0; manual = false;
                Log(L"[手机音频] 检测到手机蓝牙已连接，自动连接手机音频");
            }
            else
            {
                if (!btOn)
                {
                    if (btNeedDrop) Log(L"[手机音频] 手机蓝牙已断开，等待重新连接后自动连接手机音频");
                    btNeedDrop = false;
                }
                PhonePublish(PH_OFF, btNeedDrop ? L"连接失败，等待手机蓝牙重新连接…" : L"等待手机蓝牙连接…", devName);
                PhoneWait(800);
                continue;
            }
        }

        // 6) 已有连接：检查是否仍处于打开状态
        if (conn)
        {
            int st = WinRtPhoneConnState(conn);
            if (st == 1)
            {
                reconnectStage = 0;
                PhonePublish(PH_CONNECTED, devName, devName);
                PhoneWait(120);
                continue;
            }
            WinRtClosePhoneConn(conn); conn = NULL;
            Log(L"[手机音频] 手机音频连接已断开");
            attempts = 0; exhausted = false; nextAt = GetTickCount64() + 2000;
            reconnectStage = 0;
            PhonePublish(PH_OFF, L"连接已断开，2 秒后重连", devName);
            PhoneWait(120);
            continue;
        }

        // 7) 到达重试时间再尝试
        ULONGLONG now = GetTickCount64();
        if (now < nextAt)
        {
            int remain = (int)((nextAt - now + 999) / 1000);
            PhonePublish(PH_ERROR, Fmt(L"连接失败，约 %d 秒后重试", remain), devName);
            PhoneWait(100);
            continue;
        }

        attempts++;
        PhonePublish(PH_CONNECTING, L"正在连接 " + devName, devName);
        if (attempts == 1) Log(L"[手机音频] 开始连接：" + devName);
        else Log(Fmt(L"[手机音频] 第 %d 次尝试连接：%s", attempts, devName.c_str()));

        IAudioPlaybackConnectionAbiX* c = NULL;
        std::wstring err;
        bool ok = WinRtOpenPhoneConn(cfg.devId, &c, &err);

        if (InterlockedCompareExchange(&g_phoneStop, 0, 0) != 0)
        {
            if (c) WinRtClosePhoneConn(c);
            break;
        }
        if (ok)
        {
            conn = c; attempts = 0; exhausted = false; nextAt = 0;
            PhonePublish(PH_CONNECTED, devName, devName);
            Log(L"[手机音频] 已连接：" + devName);
            if (cfg.reconnectOnce && !manual && !reconnectDone)
            {
                reconnectDone = true;
                reconnectStage = 1;
                reconnectAt = GetTickCount64() + 900;
                Log(L"[手机音频] 首次连接成功，约 1 秒后自动断开重连一次（修复首次无声）");
            }
        }
        else
        {
            if (c) WinRtClosePhoneConn(c);
            if (err.empty()) err = L"未知错误";
            Log(Fmt(L"[手机音频] 连接失败：%s（第 %d/3 次）", err.c_str(), attempts));
            if (attempts < 3)
            {
                nextAt = GetTickCount64() + 2000;
                PhonePublish(PH_ERROR, err + Fmt(L"，2 秒后重试 (%d/3)", attempts), devName);
            }
            else
            {
                bool wasManual = manual;
                manual = false;
                if (!wasManual && cfg.autoConnect && !cfg.devId.empty() && !suppressed)
                {
                    bool btOn = PhoneBtConnected(cfg.devId);
                    exhausted = false;
                    btWait = true; btNeedDrop = btOn; nextAt = 0; reconnectStage = 0;
                    if (btOn)
                    {
                        PhonePublish(PH_OFF, L"连接失败，等待手机蓝牙重新连接…", devName);
                        Log(L"[手机音频] 已重试 3 次仍未成功，等待手机蓝牙断开并重新连接后自动重试");
                    }
                    else
                    {
                        PhonePublish(PH_OFF, L"等待手机蓝牙连接…", devName);
                        Log(L"[手机音频] 已重试 3 次仍未成功，等待检测到手机蓝牙连接后自动重试");
                    }
                }
                else
                {
                    exhausted = true;
                    PhonePublish(PH_ERROR, err + L"（已重试 3 次，停止自动重试）", devName);
                    Log(L"[手机音频] 已重试 3 次仍未成功，停止自动重试；耳机关机重连或点“立即连接”可再次尝试");
                }
            }
        }
        PhoneWait(120);
    }

    if (conn) { WinRtClosePhoneConn(conn); conn = NULL; }
    PhonePublish(PH_OFF, L"", L"");
    return 0;
}

static void PhoneStart()
{
    InterlockedExchange(&g_phoneStop, 0);
    if (!g_phoneThread)
        g_phoneThread = CreateThread(NULL, 0, PhoneAudioProc, NULL, 0, NULL);
}

static void PhoneStop()
{
    InterlockedExchange(&g_phoneStop, 1);
    PhoneWake();
    if (g_phoneThread)
    {
        WaitForSingleObject(g_phoneThread, 2200);
        CloseHandle(g_phoneThread);
        g_phoneThread = NULL;
    }
}

// ---------------- 监控引擎 ----------------
enum OnlineState { ST_UNKNOWN = -1, ST_OFFLINE = 0, ST_ONLINE = 1 };

static volatile LONG g_online = ST_UNKNOWN;
static volatile LONG g_receiver = ST_UNKNOWN;
static volatile LONG g_pause = 0;
static volatile LONG g_stop = 0;
// 另一个版本（C# 版）是否正在运行：1 = 在跑，本程序不会生效
static volatile LONG g_conflict = 0;
static HANDLE g_engineThread = NULL;
static std::wstring g_lastSwitchTo;

// ---- 电量辅助状态（跨线程只读写这些 LONG，避免 std::wstring 竞争）----
enum {
    BERR_NONE = 0,
    BERR_NO_REPLY = 1,
    BERR_PAUSED = 2,
    BERR_OFFLINE = 3,
    BERR_UNSUPPORTED = 4
};
static volatile LONG g_batteryPct = -1;
static volatile LONG g_batteryStatus = -1;
static volatile LONG g_batteryQuerying = 0;
static volatile LONG g_batteryErr = BERR_NONE;
static volatile LONG g_batteryUpdatedClock = 0;   // 本地时间 00:00 起的秒数，仅用于显示 HH:mm:ss
static volatile LONG g_batteryUpdatedTick = 0;    // GetTickCount64()/1000，用于判断过期
static volatile LONG g_batteryReq = 0;

static const wchar_t* BatteryStatusName(int st)
{
    if (st == 2) return L"使用中";
    if (st == 3) return L"充电中";
    if (st == 4) return L"已充满";
    if (st == 26) return L"休眠";
    return L"";
}

// 两个版本抢同一个接收器通道和同一个默认播放设备，所以只允许一个生效。
// 判断方式只是试探对方那个命名互斥量，不做进程枚举，开销可以忽略。
#define MUTEX_COMMON L"Global\\MCHOSE-AutoSwitch-Common-v1"
#define MUTEX_CSHARP L"Global\\MCHOSE-AutoSwitch-Exe-v1"
#define MUTEX_CPP    L"Global\\MCHOSE-AutoSwitch-Cpp-v1"

static bool OtherVersionRunning()
{
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, MUTEX_CSHARP);
    if (!h) return false;
    CloseHandle(h);
    return true;
}

static void SetRunningMark(const wchar_t* who)
{
    HKEY k = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\MCHOSE-AutoSwitch", 0, NULL,
        0, KEY_SET_VALUE, NULL, &k, NULL) != ERROR_SUCCESS) return;
    RegSetValueExW(k, L"RunningVersion", 0, REG_SZ, (const BYTE*)who,
        (DWORD)((wcslen(who) + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
}

#define WM_APP_STATE   (WM_APP + 1)
#define WM_APP_LOG     (WM_APP + 2)
#define WM_APP_SWITCH  (WM_APP + 3)
#define WM_APP_UPDATE  (WM_APP + 4)
#define WM_APP_PHONE_DEVS (WM_APP + 5)
#define WM_APP_UPDATE_DL  (WM_APP + 6)
#define WM_APP_IPC        (WM_APP + 7)

static void LogAndNotify(const std::wstring& msg)
{
    // Log() 内部已经把带时间戳的这一行推到界面日志框了，这里再推一次会重复两行
    Log(msg);
}

static bool SwitchTo(const std::wstring& target, const wchar_t* reason, bool quiet = false)
{
    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    std::wstring res = AudioSetDefault(target);
    QueryPerformanceCounter(&t1);
    int callMs = (int)((t1.QuadPart - t0.QuadPart) * 1000 / f.QuadPart);

    Sleep(60);
    std::wstring now = AudioGetDefaultId();
    std::wstring nm = NameOf(target);
    bool ok = (now == target);
    if (!quiet || ok)
        LogAndNotify(Fmt(L"切换(%s) -> %s : %s; 生效=%s ; 调用 %d ms",
            reason, nm.c_str(), res.c_str(), ok ? L"是" : L"否", callMs));
    if (ok)
    {
        WakeAudio();
        g_lastSwitchTo = nm;
        if (g_hWnd)
        {
            std::wstring* p = new std::wstring(nm);
            if (!PostMessageW(g_hWnd, WM_APP_SWITCH, (WPARAM)p, 0)) delete p;
        }
    }
    return ok;
}

static void ApplyOfflinePlayback(const wchar_t* reason);
static void ApplyOfflineMic();

static void ApplyOffline(const wchar_t* reason)
{
    PhoneSetHeadsetReady(false);
    ApplyOfflinePlayback(reason);
    ApplyOfflineMic();
}

static std::wstring PickOfflineSpeakerTarget(bool* hadRestoreOut)
{
    bool hadRestore = !g_pref.SpeakerRestoreId.empty();
    if (hadRestoreOut) *hadRestoreOut = hadRestore;
    if (hadRestore && IsActiveRender(g_pref.SpeakerRestoreId)) return g_pref.SpeakerRestoreId;
    if (!g_pref.OfflineId.empty() && IsActiveRender(g_pref.OfflineId)) return g_pref.OfflineId;
    std::vector<Endpoint> holder;
    Endpoint* autoEp = PickDefaultOffline(holder);
    if (autoEp) return autoEp->Id;
    if (!g_pref.OfflineId.empty()) return g_pref.OfflineId;
    return L"";
}

static void ApplyOfflinePlayback(const wchar_t* reason)
{
    bool hadRestore = false;
    std::wstring target = PickOfflineSpeakerTarget(&hadRestore);
    if (target.empty()) { LogAndNotify(L"未设置「兜底输出设备」且找不到可用扬声器，跳过"); return; }
    std::wstring cur = AudioGetDefaultId();
    if (cur == target) { LogAndNotify(L"当前已是目标设备，无需切换"); return; }
    if (!IsHeadset(cur)) { LogAndNotify(L"当前默认不是耳机（" + NameOf(cur) + L"），不抢"); return; }
    if (hadRestore && target != g_pref.SpeakerRestoreId)
        LogAndNotify(L"原扬声器不可用，改用兜底设备：" + NameOf(target));
    SwitchTo(target, reason);
}

// 从当前默认麦克风恢复：优先恢复连上耳机前的麦克风，否则回退内置麦克风。
// 只在当前默认确实是耳机麦克风时才恢复，用户手选的其它麦克风不抢。
static void ApplyOfflineMic()
{
    std::wstring cur = AudioGetDefaultCaptureId();
    if (!IsAnyMchoseCapture(cur)) return;
    std::wstring target;
    bool hadRestore = !g_pref.MicRestoreId.empty();
    if (hadRestore && IsActiveCapture(g_pref.MicRestoreId) && !IsAnyMchoseCapture(g_pref.MicRestoreId))
        target = g_pref.MicRestoreId;
    if (target.empty())
    {
        std::vector<Endpoint> holder;
        Endpoint* fb = PickDefaultMic(holder);
        if (fb) target = fb->Id;
    }
    if (target.empty()) { LogAndNotify(L"[麦克风] 找不到可恢复的默认麦克风，跳过"); return; }
    if (hadRestore && target != g_pref.MicRestoreId)
        LogAndNotify(L"[麦克风] 原默认麦克风不可用，回退到：" + NameOfCapture(target));
    std::wstring res = AudioSetDefault(target);
    Sleep(60);
    std::wstring now = AudioGetDefaultCaptureId();
    bool ok = (now == target);
    std::wstring eff = ok ? L"是" : (L"否(" + NameOfCapture(now) + L")");
    LogAndNotify(L"[麦克风] 恢复默认麦克风 -> " + NameOfCapture(target) + L" : " + res + L" ; 生效=" + eff);
}

static bool ApplyOnlinePlayback(const wchar_t* reason, bool quiet)
{
    std::wstring target = g_pref.OnlineId;
    if (target.empty()) target = FindHeadsetId();
    if (target.empty())
    {
        if (!quiet) LogAndNotify(L"没找到耳机的输出端点，稍后重试");
        return false;
    }
    std::wstring cur = AudioGetDefaultId();
    if (cur == target)
    {
        if (!quiet) LogAndNotify(L"当前已是耳机，无需切换");
        return true;
    }
    bool okToTake = false;
    if (cur.empty()) okToTake = true;
    else if (!IsHeadset(cur) && (cur == g_pref.SpeakerRestoreId || cur == g_pref.OfflineId)) okToTake = true;
    if (!okToTake)
    {
        if (!quiet) LogAndNotify(L"当前默认是别的设备（" + NameOf(cur) + L"），不抢");
        return true;
    }
    if (!cur.empty() && !IsHeadset(cur))
    {
        if (g_pref.SpeakerRestoreId != cur)
        {
            g_pref.SpeakerRestoreId = cur;
            g_pref.SpeakerRestoreName = NameOf(cur);
            PrefsSave();
            LogAndNotify(L"已记住原扬声器：" + g_pref.SpeakerRestoreName);
        }
    }
    return SwitchTo(target, reason, quiet);
}

static bool ApplyOnlineMic(bool quiet)
{
    if (!g_pref.MicAutoSwitch) return true;
    std::wstring target = FindHeadsetMicId();
    if (target.empty())
    {
        if (!quiet) LogAndNotify(L"[麦克风] 没找到耳机的麦克风端点，稍后重试");
        return false;
    }
    std::wstring cur = AudioGetDefaultCaptureId();
    if (cur != target)
    {
        if (!cur.empty() && !IsAnyMchoseCapture(cur))
        {
            if (g_pref.MicRestoreId != cur)
            {
                g_pref.MicRestoreId = cur;
                g_pref.MicRestoreName = NameOfCapture(cur);
                PrefsSave();
                LogAndNotify(L"[麦克风] 已记住原默认麦克风：" + g_pref.MicRestoreName);
            }
        }
        DWORD t0 = GetTickCount();
        std::wstring res = AudioSetDefault(target);
        int callMs = (int)(GetTickCount() - t0);
        Sleep(60);
        std::wstring now = AudioGetDefaultCaptureId();
        bool ok = (now == target);
        if (!quiet || ok)
        {
            std::wstring eff = ok ? L"是" : (L"否(" + NameOfCapture(now) + L")");
            LogAndNotify(Fmt(L"[麦克风] 切换 -> %s : %s ; 生效=%s ; 调用 %d ms",
                NameOfCapture(target).c_str(), res.c_str(), eff.c_str(), callMs));
        }
        if (!ok) return false;
    }
    else
    {
        if (!quiet) LogAndNotify(L"[麦克风] 当前已是耳机麦克风，无需切换");
    }
    std::wstring mr = AudioEnsureMicUnmuted(target);
    if (mr == L"unmuted") LogAndNotify(L"[麦克风] 已取消静音（原为静音）");
    else if (mr == L"already") { if (!quiet) LogAndNotify(L"[麦克风] 麦克风已处于开启状态"); }
    else LogAndNotify(L"[麦克风] " + mr);
    return true;
}

// 返回 true 表示已处理完（已切换 / 已是耳机 / 用户选了别的设备不抢）；
// false 表示需要重试（音频端点还没注册出来，或切换调用暂时没生效）。
static bool ApplyOnline(const wchar_t* reason, bool quiet = false)
{
    bool playDone = ApplyOnlinePlayback(reason, quiet);
    if (playDone) PhoneSetHeadsetReady(true);
    bool micDone = ApplyOnlineMic(quiet);
    return playDone && micDone;
}

// 刚插上接收器时，Windows 的音频端点可能还要过一会儿才注册进注册表。
// 这期间切换到耳机会因为「找不到端点」失败，需要自动重试几秒。
static const DWORD ONLINE_RETRY_MS = 10000;
static const DWORD ONLINE_RETRY_STEP_MS = 300;
static bool g_onlinePending = false;
static DWORD g_onlineRetryAt = 0, g_onlineRetryUntil = 0;
static volatile LONG g_onlineRecheck = 0;

static void ScheduleOnlineRetry()
{
    g_onlinePending = true;
    DWORD now = GetTickCount();
    g_onlineRetryAt = now + ONLINE_RETRY_STEP_MS;
    g_onlineRetryUntil = now + ONLINE_RETRY_MS;
}

static void TickOnlineRetry()
{
    if (!g_onlinePending) return;
    if (InterlockedCompareExchange(&g_online, 0, 0) != ST_ONLINE) { g_onlinePending = false; return; }
    DWORD now = GetTickCount();
    if ((LONG)(now - g_onlineRetryAt) < 0) return;
    if (ApplyOnline(L"重连重试", true))
    {
        g_onlinePending = false;
        return;
    }
    if ((LONG)(now - g_onlineRetryUntil) >= 0)
    {
        g_onlinePending = false;
        std::wstring t = g_pref.OnlineId;
        if (t.empty()) t = FindHeadsetId();
        bool micMissing = g_pref.MicAutoSwitch && FindHeadsetMicId().empty();
        if (t.empty()) LogAndNotify(L"重试超时，仍未找到耳机的输出端点，放弃切换");
        else if (micMissing) LogAndNotify(L"重试超时，仍未找到耳机的麦克风端点，放弃麦克风切换");
        else LogAndNotify(L"重试超时，切换到耳机未生效，放弃");
    }
    else
    {
        g_onlineRetryAt = now + ONLINE_RETRY_STEP_MS;
    }
}

static void NotifyState()
{
    if (g_hWnd) PostMessageW(g_hWnd, WM_APP_STATE, 0, 0);
}

static void ApplyBatteryReading(int pct, int status)
{
    InterlockedExchange(&g_batteryPct, status == 26 ? -1 : pct);
    InterlockedExchange(&g_batteryStatus, status);
    InterlockedExchange(&g_batteryErr, BERR_NONE);
    InterlockedExchange(&g_batteryQuerying, 0);
    SYSTEMTIME st;
    GetLocalTime(&st);
    InterlockedExchange(&g_batteryUpdatedClock, (LONG)(st.wHour * 3600 + st.wMinute * 60 + st.wSecond));
    InterlockedExchange(&g_batteryUpdatedTick, (LONG)(GetTickCount64() / 1000));
    NotifyState();
}

static void DoBatteryQuery(Probe& probe, int& failStreak)
{
    if (probe.h == INVALID_HANDLE_VALUE) return;
    if (!probe.batteryOk)
    {
        InterlockedExchange(&g_batteryQuerying, 0);
        InterlockedExchange(&g_batteryErr, BERR_UNSUPPORTED);
        NotifyState();
        return;
    }
    if (InterlockedCompareExchange(&g_online, 0, 0) != ST_ONLINE)
    {
        InterlockedExchange(&g_batteryQuerying, 0);
        InterlockedExchange(&g_batteryErr, BERR_OFFLINE);
        NotifyState();
        return;
    }
    InterlockedExchange(&g_batteryQuerying, 1);
    InterlockedExchange(&g_batteryErr, BERR_NONE);
    NotifyState();

    int pct = -1, st = -1;
    int r = probe.AskBattery(300, &pct, &st);
    if (r == 1)
    {
        if (failStreak > 0) LogAndNotify(L"电量查询已恢复");
        failStreak = 0;
        ApplyBatteryReading(pct, st);
        return;
    }
    failStreak++;
    InterlockedExchange(&g_batteryQuerying, 0);
    InterlockedExchange(&g_batteryErr, BERR_NO_REPLY);
    if (failStreak == 1) LogAndNotify(L"电量查询无应答（可能固件不支持或耳机休眠）");
    if (r < 0)
    {
        LogAndNotify(L"电量查询通道异常，将重开探针");
        probe.Close();
    }
    NotifyState();
}

static DWORD WINAPI EngineProc(LPVOID)
{
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    Log(L"监控线程启动");

    Probe probe;
    int ok = 0, fail = 0, beat = 0;
    int openFail = 0;
    int battFail = 0;
    ULONGLONG lastBattTry = 0;
    int lastBattMin = -1;
    bool forceBatt = false;
    bool lastAnswered = false;

    while (InterlockedCompareExchange(&g_stop, 0, 0) == 0)
    {
        int sleepMs = g_pref.PollMs;

        if (InterlockedCompareExchange(&g_pause, 0, 0) != 0)
        {
            if (InterlockedExchange(&g_batteryReq, 0) != 0)
            {
                InterlockedExchange(&g_batteryQuerying, 0);
                InterlockedExchange(&g_batteryErr, BERR_PAUSED);
                NotifyState();
            }
            Sleep(300);
            continue;
        }

        if (probe.h == INVALID_HANDLE_VALUE)
        {
            if (!probe.Open())
            {
                if (InterlockedExchange(&g_batteryReq, 0) != 0)
                {
                    InterlockedExchange(&g_batteryQuerying, 0);
                    InterlockedExchange(&g_batteryErr, BERR_NO_REPLY);
                    NotifyState();
                }
                if (++openFail >= 5 && InterlockedCompareExchange(&g_receiver, 0, 0) != ST_OFFLINE)
                {
                    InterlockedExchange(&g_receiver, ST_OFFLINE);
                    InterlockedExchange(&g_online, ST_OFFLINE);
                    InterlockedExchange(&g_batteryQuerying, 0);
                    g_onlinePending = false;
                    LogAndNotify(L"接收器通道不可用（可能已拔出）");
                    NotifyState();
                    ApplyOffline(L"接收器不在");
                }
                Sleep(500);
                continue;
            }
            openFail = 0;
            LONG prevRecv = InterlockedExchange(&g_receiver, ST_ONLINE);
            if (prevRecv != ST_ONLINE)
            {
                LogAndNotify(L"探针通道已打开（接收器已连接）");
                NotifyState();
            }
            else LogAndNotify(L"探针通道已打开");
        }

        LONG online = InterlockedCompareExchange(&g_online, 0, 0);
        bool wasOnline = (online == ST_ONLINE);
        int readTo = (fail > 0) ? 100 : 50;
        int bp = -1, bs = -1;
        int ar = probe.Ask(readTo, &bp, &bs);
        if (bp >= 0) { battFail = 0; ApplyBatteryReading(bp, bs); }
        bool answered = (ar == 1);
        if (ar < 0)
        {
            // 写/读直接报错（不是超时）：多半是接收器被拔掉了。
            // 关掉探针通道，下一轮走 Open 失败分支（那里有 500ms 退避），否则会变成忙等刷屏心跳。
            probe.Close();
            InterlockedExchange(&g_batteryQuerying, 0);
            LogAndNotify(L"探针通道异常，将尝试重开");
            Sleep(200);   // 防止「打开成功但立刻报错」时高速循环刷日志
        }

        if (answered) { ok++; fail = 0; }
        else { fail++; ok = 0; }

        if (online == ST_UNKNOWN)
        {
            if (ok >= 2)
            {
                InterlockedExchange(&g_online, ST_ONLINE);
                forceBatt = true;
                LogAndNotify(L"初始状态：耳机已连接");
                NotifyState();
                if (!ApplyOnline(L"启动时已连接")) ScheduleOnlineRetry();
            }
            else if (fail >= 2)
            {
                InterlockedExchange(&g_online, ST_OFFLINE);
                g_onlinePending = false;
                LogAndNotify(L"初始状态：耳机未连接");
                NotifyState();
                ApplyOffline(L"启动时未连接");
            }
        }
        else if (online == ST_ONLINE && fail >= 2)
        {
            InterlockedExchange(&g_online, ST_OFFLINE);
            InterlockedExchange(&g_batteryQuerying, 0);
            g_onlinePending = false;
            LogAndNotify(L"检测到耳机断开");
            NotifyState();
            ApplyOffline(L"断连");
        }
        else if (online == ST_OFFLINE && ok >= 2)
        {
            InterlockedExchange(&g_online, ST_ONLINE);
            forceBatt = true;
            LogAndNotify(L"检测到耳机已连上");
            NotifyState();
            if (!ApplyOnline(L"重连")) ScheduleOnlineRetry();
        }

        TickOnlineRetry();

        // 设置变更（例如刚打开麦克风联动）后立即按当前在线状态重新应用一次
        if (InterlockedExchange(&g_onlineRecheck, 0) != 0 &&
            InterlockedCompareExchange(&g_online, 0, 0) == ST_ONLINE && !g_pause)
        {
            if (!ApplyOnline(L"设置变更")) ScheduleOnlineRetry();
        }

        // ---- 电量轮询：串行复用探针句柄，只在在线时查；失败不影响断连判定 ----
        int bmin = g_pref.BatteryPollMin;
        if (bmin != lastBattMin) { lastBattMin = bmin; lastBattTry = 0; }
        bool manualBatt = InterlockedExchange(&g_batteryReq, 0) != 0;
        if (manualBatt)
        {
            if (probe.h == INVALID_HANDLE_VALUE) { InterlockedExchange(&g_batteryQuerying, 0); InterlockedExchange(&g_batteryErr, BERR_NO_REPLY); NotifyState(); }
            else if (!probe.batteryOk) { InterlockedExchange(&g_batteryQuerying, 0); InterlockedExchange(&g_batteryErr, BERR_UNSUPPORTED); NotifyState(); }
            else if (InterlockedCompareExchange(&g_online, 0, 0) != ST_ONLINE) { InterlockedExchange(&g_batteryQuerying, 0); InterlockedExchange(&g_batteryErr, BERR_OFFLINE); NotifyState(); }
            else
            {
                lastBattTry = GetTickCount64();
                forceBatt = false;
                DoBatteryQuery(probe, battFail);
            }
        }
        else if (bmin > 0 && answered && InterlockedCompareExchange(&g_online, 0, 0) == ST_ONLINE && probe.h != INVALID_HANDLE_VALUE)
        {
            ULONGLONG now = GetTickCount64();
            ULONGLONG intervalMs = (ULONGLONG)bmin * 60000ULL;
            bool due = forceBatt || lastBattTry == 0 || (now - lastBattTry >= intervalMs);
            if (due)
            {
                forceBatt = false;
                lastBattTry = now;
                if (!probe.batteryOk)
                {
                    InterlockedExchange(&g_batteryQuerying, 0);
                    InterlockedExchange(&g_batteryErr, BERR_UNSUPPORTED);
                    NotifyState();
                }
                else DoBatteryQuery(probe, battFail);
            }
        }

        if (!answered) sleepMs = 0;
        else if (answered != lastAnswered) sleepMs = 40;
        lastAnswered = answered;

        if (++beat >= 400)
        {
            beat = 0;
            LONG st = InterlockedCompareExchange(&g_online, 0, 0);
            LogAndNotify(Fmt(L"[心跳] %s，本次应答=%s",
                st == ST_ONLINE ? L"判定在线" : L"判定离线", answered ? L"有" : L"无"));
        }

        Sleep(sleepMs);
    }

    probe.Close();
    Log(L"监控线程结束");
    CoUninitialize();
    return 0;
}

static void EngineStart()
{
    InterlockedExchange(&g_stop, 0);
    PhoneSyncConfig();
    PhoneStart();
    g_engineThread = CreateThread(NULL, 0, EngineProc, NULL, 0, NULL);
}

static bool g_exitRestored = false;

static void EngineStop()
{
    InterlockedExchange(&g_stop, 1);
    PhoneStop();
    if (g_engineThread) { WaitForSingleObject(g_engineThread, 2000); CloseHandle(g_engineThread); g_engineThread = NULL; }
    if (!g_exitRestored)
    {
        g_exitRestored = true;
        ApplyOffline(L"退出程序");
    }
}

// ---------------- 界面 ----------------
static HFONT g_fBody = NULL;      // 9pt
static HFONT g_fCaption = NULL;   // 8.5pt bold
static HFONT g_fStatus = NULL;    // 13.5pt bold
static HFONT g_fBadge = NULL;     // 10pt bold
static HFONT g_fSmall = NULL;     // 8.5pt
static HFONT g_fMono = NULL;      // Consolas 8.5pt
static HFONT g_fBtn = NULL;       // 9pt
static HFONT g_fBtnPrimary = NULL;// 9.5pt bold

static HWND g_cmbOffline = NULL, g_cmbOnline = NULL;
static HWND g_chkAutoStart = NULL, g_chkPause = NULL;
static HWND g_chkTrayBattery = NULL, g_chkLowBattery = NULL;
static HWND g_chkMicAuto = NULL;
static HWND g_chkAutoUpdate = NULL;
static HWND g_stepPoll = NULL, g_stepBattery = NULL;
static HWND g_editLog = NULL;
static HICON g_icon = NULL;

// 让日志框的原生滚动条跟随浅色/深色主题（Win10 1903+ 的 uxtheme 暗色接口，失败则保持系统默认）
static void ApplyEditDarkScrollbar(bool dark)
{
    HMODULE ux = GetModuleHandleW(L"uxtheme.dll");
    if (!ux) ux = LoadLibraryW(L"uxtheme.dll");
    if (!ux) return;
    typedef int (WINAPI *PFN_SetPreferredAppMode)(int);
    typedef BOOL (WINAPI *PFN_AllowDarkModeForWindow)(HWND, BOOL);
    typedef HRESULT (WINAPI *PFN_SetWindowTheme)(HWND, LPCWSTR, LPCWSTR);
    static PFN_SetPreferredAppMode pMode = (PFN_SetPreferredAppMode)GetProcAddress(ux, MAKEINTRESOURCEA(135));
    static PFN_AllowDarkModeForWindow pAllow = (PFN_AllowDarkModeForWindow)GetProcAddress(ux, MAKEINTRESOURCEA(133));
    static PFN_SetWindowTheme pTheme = (PFN_SetWindowTheme)GetProcAddress(ux, "SetWindowTheme");
    if (pMode) pMode(dark ? 2 : 3);
    if (!g_editLog) return;
    if (pAllow) pAllow(g_editLog, dark ? TRUE : FALSE);
    if (pTheme) pTheme(g_editLog, dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
    SetWindowPos(g_editLog, NULL, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    InvalidateRect(g_editLog, NULL, TRUE);
}

// 自绘按钮
struct Btn
{
    RECT rc;
    std::wstring text;
    bool primary;
    bool hover;
    bool down;
    int id;
};
enum { BTN_SAVE = 1, BTN_TEST, BTN_LOGDIR, BTN_REFRESH, BTN_BATTERY, BTN_COPYLOG, BTN_PHONE_REFRESH, BTN_PHONE_CONNECT, BTN_DIAG, BTN_THEME };

static Btn g_btns[12];
static int g_btnCount = 0;

static std::vector<Endpoint> g_eps;
static HWND g_cmbPhone = NULL;
static HWND g_chkPhoneAuto = NULL, g_chkPhoneOffline = NULL, g_chkPhoneReconnect = NULL;
static bool g_uiPhoneAuto = false, g_uiPhoneOffline = true, g_uiPhoneReconnect = false;
static std::vector<PhoneDeviceX> g_phoneUiDevs;
static volatile LONG g_phoneUiBusy = 0;
static volatile LONG g_phoneUiNotify = 0;
static bool BtnDisabled(const Btn& b);
static std::wstring g_curDefaultName;
static std::wstring g_targetText = L"…";

static HFONT MakeFont(int pt10, bool bold, const wchar_t* face)
{
    LOGFONTW lf;
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = -(int)((pt10 / 10.0f) * g_dpi / 72.0f + 0.5f);
    lf.lfWeight = bold ? FW_BOLD : FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy(lf.lfFaceName, face, 31);
    return CreateFontIndirectW(&lf);
}

static void BuildFonts()
{
    if (g_fBody) DeleteObject(g_fBody);
    if (g_fCaption) DeleteObject(g_fCaption);
    if (g_fStatus) DeleteObject(g_fStatus);
    if (g_fBadge) DeleteObject(g_fBadge);
    if (g_fSmall) DeleteObject(g_fSmall);
    if (g_fMono) DeleteObject(g_fMono);
    if (g_fBtn) DeleteObject(g_fBtn);
    if (g_fBtnPrimary) DeleteObject(g_fBtnPrimary);
    g_fBody = MakeFont(90, false, L"Microsoft YaHei UI");
    g_fCaption = MakeFont(85, true, L"Microsoft YaHei UI");
    g_fStatus = MakeFont(135, true, L"Microsoft YaHei UI");
    g_fBadge = MakeFont(100, true, L"Microsoft YaHei UI");
    g_fSmall = MakeFont(85, false, L"Microsoft YaHei UI");
    g_fMono = MakeFont(85, false, L"Consolas");
    g_fBtn = MakeFont(90, false, L"Microsoft YaHei UI");
    g_fBtnPrimary = MakeFont(95, true, L"Microsoft YaHei UI");
}

static void DrawRoundRect(Graphics& g, RECT r, int radius, COLORREF fill, COLORREF border)
{
    GraphicsPath path;
    float d = (float)(radius * 2);
    RectF rf((REAL)r.left, (REAL)r.top, (REAL)(r.right - r.left - 1), (REAL)(r.bottom - r.top - 1));
    if (d <= 0 || d > rf.Width || d > rf.Height) path.AddRectangle(rf);
    else
    {
        path.AddArc(rf.X, rf.Y, d, d, 180, 90);
        path.AddArc(rf.X + rf.Width - d, rf.Y, d, d, 270, 90);
        path.AddArc(rf.X + rf.Width - d, rf.Y + rf.Height - d, d, d, 0, 90);
        path.AddArc(rf.X, rf.Y + rf.Height - d, d, d, 90, 90);
        path.CloseFigure();
    }
    SolidBrush b(Color(255, GetRValue(fill), GetGValue(fill), GetBValue(fill)));
    g.FillPath(&b, &path);
    Pen pen(Color(255, GetRValue(border), GetGValue(border), GetBValue(border)), 1.0f);
    g.DrawPath(&pen, &path);
}

static bool g_uiAutoStart = false, g_uiPause = false;
static bool g_uiTrayBattery = true, g_uiLowBattery = true;
static bool g_uiMicAuto = true;
static bool g_uiAutoUpdate = true;
static void DrawTextGdi(HDC dc, HFONT f, COLORREF c, RECT r, const std::wstring& s, UINT flags);

static void DrawCheckOwner(const DRAWITEMSTRUCT* di, bool checked, const wchar_t* text)
{
    HDC dc = di->hDC;
    RECT rc = di->rcItem;
    HBRUSH bg = CreateSolidBrush(C_CARD);
    FillRect(dc, &rc, bg);
    DeleteObject(bg);

    int box = S(16);
    int by = rc.top + ((rc.bottom - rc.top) - box) / 2;
    int bx = rc.left + S(1);
    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        GraphicsPath p;
        float d = (float)S(8);
        RectF rf((REAL)bx, (REAL)by, (REAL)(box - 1), (REAL)(box - 1));
        if (d > rf.Width) d = rf.Width;
        if (d > rf.Height) d = rf.Height;
        p.AddArc(rf.X, rf.Y, d, d, 180, 90);
        p.AddArc(rf.X + rf.Width - d, rf.Y, d, d, 270, 90);
        p.AddArc(rf.X + rf.Width - d, rf.Y + rf.Height - d, d, d, 0, 90);
        p.AddArc(rf.X, rf.Y + rf.Height - d, d, d, 90, 90);
        p.CloseFigure();

        if (checked)
        {
            SolidBrush fill(Color(255, GetRValue(C_PRIMARY), GetGValue(C_PRIMARY), GetBValue(C_PRIMARY)));
            g.FillPath(&fill, &p);
            Pen tick(Color(255, GetRValue(C_ON_PRIMARY), GetGValue(C_ON_PRIMARY), GetBValue(C_ON_PRIMARY)), (REAL)S(2));
            tick.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
            g.DrawLine(&tick, (REAL)(bx + S(4)), (REAL)(by + S(8)), (REAL)(bx + S(7)), (REAL)(by + S(11)));
            g.DrawLine(&tick, (REAL)(bx + S(7)), (REAL)(by + S(11)), (REAL)(bx + S(12)), (REAL)(by + S(5)));
        }
        else
        {
            SolidBrush fill(Color(255, GetRValue(C_INPUT_BG), GetGValue(C_INPUT_BG), GetBValue(C_INPUT_BG)));
            g.FillPath(&fill, &p);
            Pen edge(Color(255, GetRValue(C_CHK_BORDER), GetGValue(C_CHK_BORDER), GetBValue(C_CHK_BORDER)), (REAL)S(1));
            g.DrawPath(&edge, &p);
        }
    }

    RECT tr = rc;
    tr.left = bx + box + S(7);
    DrawTextGdi(dc, g_fBody, C_TEXT_MAIN, tr, text, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
}

static void DrawTextGdi(HDC dc, HFONT f, COLORREF c, RECT r, const std::wstring& s, UINT flags)
{
    HFONT old = (HFONT)SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, c);
    DrawTextW(dc, s.c_str(), (int)s.size(), &r, flags | DT_NOPREFIX);
    SelectObject(dc, old);
}

// ---------------- 耳机麦克风卡片（实时电平 + 音量滑条 + 静音按钮） ----------------
static bool g_micMuteHover = false, g_micMuteDown = false;
static bool g_micLogOk = false;

static RECT MicCardRect()   { RECT r = { S(16), S(340), S(504), S(440) }; return r; }
static RECT MicLevelRect()  { RECT r = { S(74), S(380), S(364), S(394) }; return r; }
static RECT MicSliderRect() { RECT r = { S(74), S(406), S(348), S(430) }; return r; }
static RECT MicMuteRect()   { RECT r = { S(400), S(404), S(486), S(432) }; return r; }

static bool MicRefreshState(bool force)
{
    std::wstring cur = AudioGetDefaultCaptureId();
    bool ok = IsHeadsetMic(cur);
    bool oldOk = g_micTargetOk;
    bool oldMuted = g_micMuted;
    int oldVol = g_micVol;
    bool changed = force || cur != g_micId || ok != oldOk;
    g_micTargetOk = ok;
    if (cur != g_micId)
    {
        g_micId = cur;
        g_micName = cur.empty() ? L"" : NameOfCapture(cur);
        MicWaveStop();
        g_micSmooth = 0.0f;
        g_micLevel = 0;
        g_micMonFailed = false;
        g_micNextOpenTry = 0;
        g_micLogFail = false;
        g_micLogOk = false;
    }
    if (ok)
    {
        bool mu = false;
        float vol = 1.0f;
        if (AudioGetMicState(cur, &mu, &vol))
        {
            g_micMuted = mu;
            if (!g_micVolDragging)
            {
                int v = (int)lround(vol * 100.0);
                if (v < 0) v = 0;
                if (v > 100) v = 100;
                g_micVol = v;
            }
        }
    }
    else
    {
        g_micMuted = false;
        MicWaveStop();
        g_micSmooth = 0.0f;
    }
    if (ok != oldOk)
    {
        g_micSmooth = 0.0f;
        g_micLevel = 0;
        g_micMonFailed = false;
        g_micNextOpenTry = 0;
        g_micLogFail = false;
        g_micLogOk = false;
        changed = true;
    }
    if (g_micMuted != oldMuted || g_micVol != oldVol) changed = true;
    return changed;
}

static void MicDrawCard(HDC dc)
{
    RECT card = MicCardRect();
    std::wstring cur = g_micId;
    if (cur.empty()) cur = AudioGetDefaultCaptureId();
    bool ok = g_micTargetOk;

    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        DrawRoundRect(g, card, S(10), C_CARD, C_BORDER);
    }

    RECT r;
    r.left = S(34); r.top = S(352); r.right = S(144); r.bottom = S(368);
    DrawTextGdi(dc, g_fCaption, C_TEXT_MUTED, r, L"耳机麦克风", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    std::wstring status;
    COLORREF scol = C_TEXT_MUTED;
    if (ok)
    {
        status = L"当前：" + NameOfCapture(cur);
        scol = C_SUCCESS;
    }
    else if (cur.empty())
    {
        status = L"未找到默认麦克风";
    }
    else
    {
        status = L"当前默认不是耳机麦克风：" + NameOfCapture(cur);
        scol = C_WARN;
    }
    r.left = S(144); r.top = S(351); r.right = S(486); r.bottom = S(369);
    DrawTextGdi(dc, g_fSmall, scol, r, status, DT_RIGHT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

    r.left = S(34); r.top = S(378); r.right = S(70); r.bottom = S(396);
    DrawTextGdi(dc, g_fBody, ok ? C_TEXT_SUB : C_TEXT_MUTED, r, L"电平", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // 电平条
    RECT lb = MicLevelRect();
    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        DrawRoundRect(g, lb, S(7), C_TRACK, C_TRACK);
        if (ok && g_micLevel > 0)
        {
            int lw = lb.right - lb.left;
            int fw = (int)lround(lw * (g_micLevel / 100.0));
            int minW = lb.bottom - lb.top;
            if (fw < minW) fw = minW;
            if (fw > lw) fw = lw;
            RECT fr = lb;
            fr.right = lb.left + fw;
            COLORREF fc = (g_micLevel >= 85) ? C_WARN : C_PRIMARY;
            DrawRoundRect(g, fr, S(7), fc, fc);
        }
    }
    std::wstring lpct = L"—";
    COLORREF lpc = C_TEXT_MUTED;
    bool levelOk = ok && g_micWave != NULL && g_micLevel >= 0;
    if (levelOk)
    {
        int lv = g_micMuted ? 0 : g_micLevel;
        lpct = Fmt(L"%d%%", lv);
        lpc = C_TEXT_MUTED;
    }
    r.left = S(370); r.top = S(378); r.right = S(410); r.bottom = S(396);
    DrawTextGdi(dc, g_fSmall, lpc, r, lpct, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    r.left = S(34); r.top = S(408); r.right = S(70); r.bottom = S(428);
    DrawTextGdi(dc, g_fBody, ok ? C_TEXT_SUB : C_TEXT_MUTED, r, L"音量", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // 音量滑条
    RECT sr = MicSliderRect();
    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        int cy = (sr.top + sr.bottom) / 2;
        int th = S(6);
        int pad = S(8);
        RECT track = { sr.left + pad, cy - th / 2, sr.right - pad, cy + th / 2 };
        int tw = track.right - track.left;
        DrawRoundRect(g, track, th / 2, C_TRACK, C_TRACK_BORDER);
        if (ok && g_micVol > 0 && tw > 0)
        {
            int fw = (int)lround(tw * (g_micVol / 100.0));
            if (fw < th) fw = th;
            if (fw > tw) fw = tw;
            RECT fr = track;
            fr.right = track.left + fw;
            DrawRoundRect(g, fr, th / 2, C_PRIMARY, C_PRIMARY);
        }
        // 圆形滑块
        float tx = (float)(track.left + lround(tw * (g_micVol / 100.0)));
        float rad = (float)S(8);
        SolidBrush sh(Color(26, 0, 0, 0));
        g.FillEllipse(&sh, tx - rad + 1.0f, (float)cy - rad + 1.5f, rad * 2, rad * 2);
        SolidBrush tb(Color(255, GetRValue(C_CARD), GetGValue(C_CARD), GetBValue(C_CARD)));
        g.FillEllipse(&tb, tx - rad, (float)cy - rad, rad * 2, rad * 2);
        COLORREF ec = !ok ? C_STEP_DISABLED : (g_micVolDragging ? C_PRIMARY_DOWN : C_PRIMARY);
        Pen pen(Color(255, GetRValue(ec), GetGValue(ec), GetBValue(ec)), (REAL)S(2));
        g.DrawEllipse(&pen, tx - rad, (float)cy - rad, rad * 2, rad * 2);
    }
    r.left = S(352); r.top = S(408); r.right = S(390); r.bottom = S(428);
    DrawTextGdi(dc, g_fBody, ok ? C_TEXT_SUB : C_TEXT_MUTED, r, ok ? Fmt(L"%d%%", g_micVol) : L"—",
        DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    // 静音按钮
    RECT mr = MicMuteRect();
    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        COLORREF fill = C_CARD, border = C_BTN_BORDER, tc = C_BTN_TEXT;
        if (!ok)
        {
            fill = C_BTN_DISABLED_BG;
            border = C_BTN_DISABLED_BORDER;
            tc = C_BTN_DISABLED_TEXT;
        }
        else if (g_micMuted)
        {
            fill = g_micMuteDown ? C_DANGER_BG_DOWN : (g_micMuteHover ? C_DANGER_BG_HOVER : C_DANGER_BG);
            border = C_DANGER_BORDER;
            tc = C_DANGER_TEXT;
        }
        else
        {
            fill = g_micMuteDown ? C_BTN_DOWN : (g_micMuteHover ? C_BTN_HOVER : C_CARD);
            border = C_BTN_BORDER;
        }
        DrawRoundRect(g, mr, S(8), fill, border);
        DrawTextGdi(dc, g_fBtn, tc, mr, g_micMuted ? L"取消静音" : L"静音", DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    }
}

static void MicRepaintCard(HWND hwnd)
{
    if (!hwnd || !IsWindowVisible(hwnd)) return;
    // 不要直接往窗口 DC 上画（会先清空再逐元素绘制，电平刷新时整块闪）。
    // 交给 WM_PAINT 的整窗内存位图统一 BitBlt，只刷这一块区域。
    RECT card = MicCardRect();
    InvalidateRect(hwnd, &card, FALSE);
}

// 电平变化时只重画电平条和百分比文字：画进很小的内存位图后一次 BitBlt，
// 不动卡片里的其它控件，既无闪烁也几乎不占 CPU。
static void MicRepaintLevel(HWND hwnd)
{
    if (!hwnd || !IsWindowVisible(hwnd)) return;
    RECT lb = MicLevelRect();
    RECT pct = { S(370), S(378), S(410), S(396) };
    RECT dirty = { lb.left, (lb.top < pct.top ? lb.top : pct.top),
        (lb.right > pct.right ? lb.right : pct.right), (lb.bottom > pct.bottom ? lb.bottom : pct.bottom) };
    InflateRect(&dirty, S(2), S(0));
    RECT card = MicCardRect();
    if (dirty.left < card.left) dirty.left = card.left;
    if (dirty.right > card.right) dirty.right = card.right;
    if (dirty.top < card.top) dirty.top = card.top;
    if (dirty.bottom > card.bottom) dirty.bottom = card.bottom;
    int w = dirty.right - dirty.left, h = dirty.bottom - dirty.top;
    if (w <= 0 || h <= 0) return;

    HDC dc = GetDC(hwnd);
    if (!dc) return;
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);
    RECT bg = { 0, 0, w, h };
    HBRUSH br = CreateSolidBrush(C_CARD);
    FillRect(mem, &bg, br);
    DeleteObject(br);

    int ox = dirty.left, oy = dirty.top;
    bool ok = g_micTargetOk;
    RECT lbr = MicLevelRect();
    OffsetRect(&lbr, -ox, -oy);
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        DrawRoundRect(g, lbr, S(7), C_TRACK, C_TRACK);
        if (ok && g_micLevel > 0)
        {
            int lw = lbr.right - lbr.left;
            int fw = (int)lround(lw * (g_micLevel / 100.0));
            int minW = lbr.bottom - lbr.top;
            if (fw < minW) fw = minW;
            if (fw > lw) fw = lw;
            RECT fr = lbr;
            fr.right = lbr.left + fw;
            COLORREF fc = (g_micLevel >= 85) ? C_WARN : C_PRIMARY;
            DrawRoundRect(g, fr, S(7), fc, fc);
        }
    }
    std::wstring lpct = L"—";
    COLORREF lpc = C_TEXT_MUTED;
    bool levelOk = ok && g_micWave != NULL && g_micLevel >= 0;
    if (levelOk)
    {
        int lv = g_micMuted ? 0 : g_micLevel;
        lpct = Fmt(L"%d%%", lv);
        lpc = C_TEXT_MUTED;
    }
    RECT r = { S(370) - ox, S(378) - oy, S(410) - ox, S(396) - oy };
    DrawTextGdi(mem, g_fSmall, lpc, r, lpct, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    BitBlt(dc, dirty.left, dirty.top, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(hwnd, dc);
}

static void MicSetVolFromX(HWND hwnd, int x)
{
    if (!g_micTargetOk) return;
    RECT sr = MicSliderRect();
    int pad = S(8);
    int left = sr.left + pad;
    int tw = (sr.right - pad) - left;
    if (tw <= 0) return;
    int v = (int)lround((double)(x - left) * 100.0 / (double)tw);
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    if (v == g_micVol) return;
    g_micVol = v;
    if (!g_micId.empty()) AudioSetMicVolume(g_micId, g_micVol / 100.0f);
    MicRepaintCard(hwnd);
}

static void MicTimerTick(HWND hwnd)
{
    if (!IsWindowVisible(hwnd) || IsIconic(hwnd))
    {
        MicWaveStop();
        return;
    }
    g_micTick++;
    if (g_micTick % 6 == 0)
    {
        if (MicRefreshState(false)) MicRepaintCard(hwnd);
    }
    if (!g_micTargetOk)
    {
        if (g_micLevel != 0) { g_micLevel = 0; MicRepaintCard(hwnd); }
        MicWaveStop();
        return;
    }
    if (!g_micWave)
    {
        DWORD now = GetTickCount();
        if (!g_micMonFailed || (int)(now - g_micNextOpenTry) >= 0)
        {
            if (MicWaveStart())
            {
                g_micMonFailed = false;
                g_micLevel = 0;
                if (!g_micLogOk) { g_micLogOk = true; Log(L"[麦克风] 实时电平采集已启动"); }
                MicRepaintCard(hwnd);
            }
            else
            {
                g_micMonFailed = true;
                g_micNextOpenTry = now + 3000;
                if (g_micLevel != -1) { g_micLevel = -1; MicRepaintCard(hwnd); }
                if (!g_micLogFail) { g_micLogFail = true; Log(L"[麦克风] 实时电平采集启动失败，3 秒后重试"); }
            }
        }
    }
    if (g_micWave)
    {
        float norm = 0.0f;
        bool got = MicWavePoll(norm);
        if (got)
        {
            if (!g_micMuted)
            {
                if (norm > g_micSmooth) g_micSmooth += (norm - g_micSmooth) * 0.55f;
                else g_micSmooth += (norm - g_micSmooth) * 0.18f;
                if (g_micSmooth < 0.001f) g_micSmooth = 0.0f;
            }
            else g_micSmooth *= 0.5f;
        }
        int nv = g_micMuted ? 0 : (int)lround(g_micSmooth * 100.0f);
        if (nv < 0) nv = 0;
        if (nv > 100) nv = 100;
        if (nv != g_micLevel)
        {
            g_micLevel = nv;
            MicRepaintLevel(hwnd);
        }
    }
}

// 新版界面（引擎主窗隐藏）订阅电平时的采集节拍：逻辑与 MicTimerTick 相同，但不操作旧界面绘制
static void MicBridgeTick(HWND hwnd)
{
    if (InterlockedCompareExchange(&g_bridgeMicOn, 0, 0) == 0 ||
        InterlockedCompareExchange(&g_uiPipeConnected, 0, 0) == 0)
    {
        MicWaveStop();
        return;
    }
    // 旧界面恰好在显示时由旧 timer3 接管，不去抢 waveIn
    if (IsWindowVisible(hwnd) && !IsIconic(hwnd)) return;

    g_micTick++;
    if (g_micTick % 6 == 0) MicRefreshState(false);
    if (!g_micTargetOk)
    {
        if (g_micLevel != 0) g_micLevel = 0;
        MicWaveStop();
        return;
    }
    if (!g_micWave)
    {
        DWORD now = GetTickCount();
        if (!g_micMonFailed || (int)(now - g_micNextOpenTry) >= 0)
        {
            if (MicWaveStart())
            {
                g_micMonFailed = false;
                g_micLevel = 0;
                if (!g_micLogOk) { g_micLogOk = true; Log(L"[麦克风] 实时电平采集已启动"); }
            }
            else
            {
                g_micMonFailed = true;
                g_micNextOpenTry = now + 3000;
                if (g_micLevel != -1) g_micLevel = -1;
                if (!g_micLogFail) { g_micLogFail = true; Log(L"[麦克风] 实时电平采集启动失败，3 秒后重试"); }
            }
        }
    }
    if (g_micWave)
    {
        float norm = 0.0f;
        bool got = MicWavePoll(norm);
        if (got)
        {
            if (!g_micMuted)
            {
                if (norm > g_micSmooth) g_micSmooth += (norm - g_micSmooth) * 0.55f;
                else g_micSmooth += (norm - g_micSmooth) * 0.18f;
                if (g_micSmooth < 0.001f) g_micSmooth = 0.0f;
            }
            else g_micSmooth *= 0.5f;
        }
        int nv = g_micMuted ? 0 : (int)lround(g_micSmooth * 100.0f);
        if (nv < 0) nv = 0;
        if (nv > 100) nv = 100;
        g_micLevel = nv;
    }
}

static void MicBridgeOff(HWND hwnd, bool stopWave)
{
    InterlockedExchange(&g_bridgeMicOn, 0);
    if (hwnd) KillTimer(hwnd, 5);
    if (stopWave && !(hwnd && IsWindowVisible(hwnd) && !IsIconic(hwnd)))
    {
        MicWaveStop();
        g_micLevel = 0;
        g_micSmooth = 0.0f;
    }
}

// ---------------- 自绘下拉列表（丝滑滚动） ----------------
// 原生 ComboBox 的下拉列表是系统 ListBox：滚一格跳一行，没有过渡。
// 这里把下拉列表换成自绘弹窗：像素级滚动 + 缓动动画。
// 弹窗只在展开期间存在（关闭即 DestroyWindow），不展开时资源占用为 0。
static const wchar_t* DD_CLASS = L"MCHOSEDropdown";

struct DropdownState
{
    HWND hwnd;
    HWND combo;
    std::vector<std::wstring> items;
    int count;
    int sel;          // 当前高亮项
    int itemH;
    int padTop, padBottom, sbW;
    double scroll;    // 当前滚动偏移（像素，可为小数，所以能平滑过渡）
    double target;    // 目标偏移
    bool animating;
    int downMode;     // 0 无 / 1 按在列表项上 / 2 拖滑块
    int dragOffset;
};
static DropdownState g_dd = {};

static void DD_Close();
static LRESULT CALLBACK DDProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

static int DD_MaxScroll()
{
    RECT rc; GetClientRect(g_dd.hwnd, &rc);
    int viewH = (rc.bottom - rc.top) - g_dd.padTop - g_dd.padBottom;
    int m = g_dd.count * g_dd.itemH - viewH;
    return m > 0 ? m : 0;
}

static void DD_ThumbMetrics(RECT* thumb, int* trackTop, int* trackH)
{
    RECT rc; GetClientRect(g_dd.hwnd, &rc);
    int listTop = g_dd.padTop, listBot = rc.bottom - g_dd.padBottom;
    int viewH = listBot - listTop;
    int contentH = g_dd.count * g_dd.itemH;
    *trackTop = listTop + S(4);
    *trackH = (listBot - S(4)) - *trackTop;
    thumb->left = thumb->right = thumb->top = thumb->bottom = 0;
    if (contentH <= viewH || *trackH <= 0) return;
    int th = (int)((LONGLONG)*trackH * viewH / contentH);
    if (th < S(26)) th = S(26);
    if (th > *trackH) th = *trackH;
    int maxScroll = contentH - viewH;
    int ty = *trackTop + (int)((double)(*trackH - th) * (g_dd.scroll / maxScroll) + 0.5);
    int sbX = rc.right - S(10);
    thumb->left = sbX; thumb->right = sbX + S(5);
    thumb->top = ty; thumb->bottom = ty + th;
}

static int DD_ItemAt(int x, int y)
{
    if (!g_dd.hwnd) return -1;
    RECT rc; GetClientRect(g_dd.hwnd, &rc);
    int listTop = g_dd.padTop, listBot = rc.bottom - g_dd.padBottom;
    if (y < listTop || y >= listBot) return -1;
    if (x < 0 || x >= rc.right - g_dd.sbW) return -1;
    int idx = (int)floor((g_dd.scroll + (double)(y - listTop)) / (double)g_dd.itemH);
    if (idx < 0 || idx >= g_dd.count) return -1;
    return idx;
}

static void DD_SetTarget(double t)
{
    if (!g_dd.hwnd) return;
    int mx = DD_MaxScroll();
    if (t < 0) t = 0;
    if (t > mx) t = mx;
    g_dd.target = t;
    if (g_dd.scroll == t)
    {
        if (g_dd.animating) { g_dd.animating = false; KillTimer(g_dd.hwnd, 1); }
        return;
    }
    if (!g_dd.animating)
    {
        g_dd.animating = true;
        SetTimer(g_dd.hwnd, 1, 15, NULL);
    }
}

static void DD_OnWheel(int delta)
{
    if (!g_dd.hwnd) return;
    // 滚轮每格（120）= 3 行；触控板/高精度滚轮的小增量按比例走
    double px = -(double)delta / 120.0 * g_dd.itemH * 3.0;
    DD_SetTarget(g_dd.target + px);
}

static void DD_EnsureVisible(int idx)
{
    if (!g_dd.hwnd) return;
    RECT rc; GetClientRect(g_dd.hwnd, &rc);
    double viewH = (double)((rc.bottom - rc.top) - g_dd.padTop - g_dd.padBottom);
    double top = idx * (double)g_dd.itemH;
    double bot = top + g_dd.itemH;
    if (top < g_dd.target) DD_SetTarget(top);
    else if (bot > g_dd.target + viewH) DD_SetTarget(bot - viewH);
}

static void DD_Pick(int idx)
{
    HWND combo = g_dd.combo;
    int n = g_dd.count;
    if (idx >= 0 && idx < n && combo) SendMessageW(combo, CB_SETCURSEL, (WPARAM)idx, 0);
    DD_Close();
}

static void DD_Close()
{
    HWND hwnd = g_dd.hwnd;
    if (!hwnd) return;
    HWND combo = g_dd.combo;
    g_dd.hwnd = NULL;
    g_dd.combo = NULL;
    g_dd.animating = false;
    g_dd.downMode = 0;
    if (GetCapture() == hwnd) ReleaseCapture();
    DestroyWindow(hwnd);
    g_dd.items.clear();
    if (combo) InvalidateRect(combo, NULL, FALSE);
}

static void DD_Paint(HWND hwnd, HDC hdcTarget)
{
    RECT rc; GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    HDC mem = CreateCompatibleDC(hdcTarget);
    HBITMAP bmp = CreateCompatibleBitmap(hdcTarget, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);

    // 圆角底板 + 细边框（随主题）
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        DrawRoundRect(g, rc, S(8), C_CARD, C_DD_BORDER);
    }

    int listTop = g_dd.padTop;
    int listBot = h - g_dd.padBottom;
    int listH = listBot - listTop;
    int contentH = g_dd.count * g_dd.itemH;
    int maxScroll = contentH - listH;
    if (maxScroll < 0) maxScroll = 0;

    // 高亮底色（GDI+ 圆角）
    {
        int saved = SaveDC(mem);
        IntersectClipRect(mem, 0, listTop, w, listBot);
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        for (int i = 0; i < g_dd.count; i++)
        {
            int y = listTop + (int)floor(i * (double)g_dd.itemH - g_dd.scroll + 0.5);
            if (y >= listBot) break;
            if (y + g_dd.itemH <= listTop) continue;
            if (i == g_dd.sel)
            {
                RECT ir = { S(5), y, w - g_dd.sbW, y + g_dd.itemH };
                DrawRoundRect(g, ir, S(6), C_PRIMARY, C_PRIMARY);
            }
        }
        RestoreDC(mem, saved);
    }

    // 文字（GDI ClearType）
    {
        int saved = SaveDC(mem);
        IntersectClipRect(mem, 0, listTop, w, listBot);
        for (int i = 0; i < g_dd.count; i++)
        {
            int y = listTop + (int)floor(i * (double)g_dd.itemH - g_dd.scroll + 0.5);
            if (y >= listBot) break;
            if (y + g_dd.itemH <= listTop) continue;
            COLORREF tc = (i == g_dd.sel) ? C_ON_PRIMARY : C_TEXT_MAIN;
            RECT tr = { S(14), y, w - g_dd.sbW - S(6), y + g_dd.itemH };
            DrawTextGdi(mem, g_fBody, tc, tr, g_dd.items[i], DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
        }
        RestoreDC(mem, saved);
    }

    // 滚动条（细胶囊，可拖）
    if (maxScroll > 0)
    {
        RECT thumb; int tt, th;
        DD_ThumbMetrics(&thumb, &tt, &th);
        if (thumb.bottom > thumb.top)
        {
            Graphics g(mem);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            COLORREF sc = (g_dd.downMode == 2) ? C_SCROLL_ACTIVE : C_SCROLL;
            DrawRoundRect(g, thumb, S(2), sc, sc);
        }
    }

    BitBlt(hdcTarget, 0, 0, w, h, mem, 0, 0, SRCCOPY);

    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static LRESULT CALLBACK DDProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        DD_Paint(hwnd, dc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_TIMER:
        if (wp == 1)
        {
            double diff = g_dd.target - g_dd.scroll;
            if (diff > -0.35 && diff < 0.35)
            {
                g_dd.scroll = g_dd.target;
                g_dd.animating = false;
                KillTimer(hwnd, 1);
            }
            else
            {
                g_dd.scroll += diff * 0.30;   // 缓出：越接近目标越慢
            }
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_MOUSEWHEEL:
        DD_OnWheel(GET_WHEEL_DELTA_WPARAM(wp));
        return 0;

    case WM_MOUSEMOVE:
    {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (g_dd.downMode == 2)
        {
            // 拖滑块
            RECT thumb; int tt, th;
            DD_ThumbMetrics(&thumb, &tt, &th);
            int maxScroll = DD_MaxScroll();
            int span = th - (thumb.bottom - thumb.top);
            if (maxScroll > 0 && span > 0)
            {
                double frac = (double)(y - g_dd.dragOffset - tt) / (double)span;
                if (frac < 0) frac = 0;
                if (frac > 1) frac = 1;
                g_dd.scroll = g_dd.target = frac * maxScroll;
                if (g_dd.animating) { g_dd.animating = false; KillTimer(hwnd, 1); }
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        int idx = DD_ItemAt(x, y);
        if (idx >= 0 && idx != g_dd.sel)
        {
            g_dd.sel = idx;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_LBUTTONDOWN:
    {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        RECT rc; GetClientRect(hwnd, &rc);
        if (x < 0 || y < 0 || x >= rc.right || y >= rc.bottom)
        {
            DD_Close();   // 点在下拉框外面（捕获状态下也会送到这里）
            return 0;
        }
        RECT thumb; int tt, th;
        DD_ThumbMetrics(&thumb, &tt, &th);
        if (thumb.bottom > thumb.top && x >= rc.right - g_dd.sbW)
        {
            if (y >= thumb.top && y < thumb.bottom)
            {
                g_dd.downMode = 2;
                g_dd.dragOffset = y - thumb.top;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            // 点轨道：向上/下翻一屏（带动画）
            int dir = (y < thumb.top) ? -1 : 1;
            int viewH = (rc.bottom - rc.top) - g_dd.padTop - g_dd.padBottom;
            DD_SetTarget(g_dd.target + dir * viewH * 0.9);
            return 0;
        }
        int idx = DD_ItemAt(x, y);
        if (idx >= 0)
        {
            g_dd.downMode = 1;
            g_dd.sel = idx;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_LBUTTONUP:
    {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        int mode = g_dd.downMode;
        g_dd.downMode = 0;
        if (mode == 1)
        {
            int idx = DD_ItemAt(x, y);
            if (idx >= 0) DD_Pick(idx);
        }
        else if (mode == 2)
        {
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_CAPTURECHANGED:
        if (g_dd.hwnd == hwnd && (HWND)lp != hwnd) DD_Close();
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void DD_Open(HWND combo)
{
    if (g_dd.hwnd)
    {
        HWND old = g_dd.combo;
        DD_Close();
        if (old == combo) return;   // 再点一次同一个 = 收起
    }
    int n = (int)SendMessageW(combo, CB_GETCOUNT, 0, 0);
    if (n <= 0) return;

    g_dd.items.clear();
    g_dd.items.reserve(n);
    for (int i = 0; i < n; i++)
    {
        int len = (int)SendMessageW(combo, CB_GETLBTEXTLEN, i, 0);
        std::wstring s;
        if (len > 0)
        {
            std::vector<wchar_t> buf((size_t)len + 1, 0);
            SendMessageW(combo, CB_GETLBTEXT, i, (LPARAM)&buf[0]);
            s = &buf[0];
        }
        g_dd.items.push_back(s);
    }
    g_dd.count = n;
    g_dd.combo = combo;
    int cur = (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
    g_dd.sel = (cur >= 0 && cur < n) ? cur : 0;
    g_dd.itemH = S(30);
    g_dd.padTop = S(4);
    g_dd.padBottom = S(4);
    g_dd.sbW = S(16);
    g_dd.downMode = 0;

    RECT cr; GetWindowRect(combo, &cr);
    int w = cr.right - cr.left;
    int rows = n < 10 ? n : 10;
    int h = g_dd.padTop + g_dd.padBottom + rows * g_dd.itemH;

    // 下方放不下就往上翻，别超出屏幕工作区
    POINT pt = { cr.left, cr.bottom };
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    int x = cr.left, y = cr.bottom;
    if (GetMonitorInfoW(mon, &mi))
    {
        if (y + h > mi.rcWork.bottom)
        {
            if (cr.top - h >= mi.rcWork.top) y = cr.top - h;
            else y = mi.rcWork.bottom - h;
        }
        if (x + w > mi.rcWork.right) x = mi.rcWork.right - w;
        if (x < mi.rcWork.left) x = mi.rcWork.left;
    }

    g_dd.scroll = g_dd.target = 0;
    g_dd.animating = false;

    g_dd.hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, DD_CLASS, L"", WS_POPUP,
        x, y, w, h, g_hWnd, NULL, g_hInst, NULL);
    if (!g_dd.hwnd) { g_dd.combo = NULL; g_dd.items.clear(); return; }
    InvalidateRect(combo, NULL, FALSE);

    HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, S(16), S(16));
    if (rgn)
    {
        if (!SetWindowRgn(g_dd.hwnd, rgn, TRUE)) DeleteObject(rgn);
    }

    // 初始位置：让当前选中项大致居中
    int viewH = h - g_dd.padTop - g_dd.padBottom;
    int maxScroll = n * g_dd.itemH - viewH;
    if (maxScroll < 0) maxScroll = 0;
    double init = g_dd.sel * (double)g_dd.itemH - (viewH - g_dd.itemH) / 2.0;
    if (init < 0) init = 0;
    if (init > maxScroll) init = maxScroll;
    g_dd.scroll = g_dd.target = init;

    ShowWindow(g_dd.hwnd, SW_SHOWNOACTIVATE);
    SetCapture(g_dd.hwnd);
    InvalidateRect(g_dd.hwnd, NULL, FALSE);
}

// 关闭态 ComboBox 完全自绘：原生控件在深色模式下仍会画出浅色底/箭头，无法跟随主题。
static void ComboPaintClosed(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc; GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    if (w <= 0 || h <= 0) { EndPaint(hwnd, &ps); return; }

    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);
    HBRUSH cardBr = CreateSolidBrush(C_CARD);
    FillRect(mem, &rc, cardBr);
    DeleteObject(cardBr);

    bool focused = (GetFocus() == hwnd);
    bool opened = (g_dd.hwnd != NULL && g_dd.combo == hwnd);
    bool enabled = IsWindowEnabled(hwnd) != FALSE;
    COLORREF border = (focused || opened) ? C_PRIMARY : C_INPUT_BORDER;

    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        DrawRoundRect(g, rc, S(8), C_INPUT_BG, border);
    }

    // 当前选中项文字
    std::wstring text;
    int sel = (int)SendMessageW(hwnd, CB_GETCURSEL, 0, 0);
    if (sel >= 0)
    {
        int len = (int)SendMessageW(hwnd, CB_GETLBTEXTLEN, sel, 0);
        if (len > 0)
        {
            std::vector<wchar_t> buf((size_t)len + 1, 0);
            SendMessageW(hwnd, CB_GETLBTEXT, sel, (LPARAM)&buf[0]);
            text = &buf[0];
        }
    }
    RECT tr = { S(12), 0, w - S(30), h };
    DrawTextGdi(mem, g_fBody, enabled ? C_TEXT_MAIN : C_TEXT_MUTED, tr, text,
        DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

    // 右侧下拉箭头
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        REAL cx = (REAL)(w - S(16));
        REAL cy = (REAL)h / 2.0f;
        REAL cw = (REAL)S(4);
        REAL ch = (REAL)S(2.2);
        COLORREF ac = (focused || opened) ? C_PRIMARY : (enabled ? C_TEXT_SUB : C_TEXT_MUTED);
        Pen pen(Color(255, GetRValue(ac), GetGValue(ac), GetBValue(ac)), (REAL)(1.5f * g_scale));
        pen.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
        g.DrawLine(&pen, cx - cw, cy - ch, cx, cy + ch);
        g.DrawLine(&pen, cx, cy + ch, cx + cw, cy - ch);
    }

    BitBlt(dc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

// ComboBox 子类化：点击/按键不再弹系统下拉列表，换成自绘弹窗
static LRESULT CALLBACK ComboSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR)
{
    bool mine = (g_dd.hwnd != NULL && g_dd.combo == hwnd);

    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT:
        ComboPaintClosed(hwnd);
        return 0;

    case WM_SETFOCUS:
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case WM_ENABLE:
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case WM_LBUTTONDOWN:
        SetFocus(hwnd);
        DD_Open(hwnd);
        return 0;

    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
        return 0;

    case WM_CHAR:
        if (wp == L' ') { DD_Open(hwnd); return 0; }
        break;

    case WM_SYSKEYDOWN:
        if (wp == VK_DOWN) { DD_Open(hwnd); return 0; }
        break;

    case WM_KEYDOWN:
        if (mine)
        {
            RECT rc; GetClientRect(g_dd.hwnd, &rc);
            int viewRows = (rc.bottom - rc.top - g_dd.padTop - g_dd.padBottom) / g_dd.itemH;
            if (viewRows < 1) viewRows = 1;
            switch (wp)
            {
            case VK_UP:    if (g_dd.sel > 0) g_dd.sel--; DD_EnsureVisible(g_dd.sel); InvalidateRect(g_dd.hwnd, NULL, FALSE); return 0;
            case VK_DOWN:  if (g_dd.sel < g_dd.count - 1) g_dd.sel++; DD_EnsureVisible(g_dd.sel); InvalidateRect(g_dd.hwnd, NULL, FALSE); return 0;
            case VK_PRIOR: g_dd.sel -= viewRows; if (g_dd.sel < 0) g_dd.sel = 0; DD_EnsureVisible(g_dd.sel); InvalidateRect(g_dd.hwnd, NULL, FALSE); return 0;
            case VK_NEXT:  g_dd.sel += viewRows; if (g_dd.sel > g_dd.count - 1) g_dd.sel = g_dd.count - 1; DD_EnsureVisible(g_dd.sel); InvalidateRect(g_dd.hwnd, NULL, FALSE); return 0;
            case VK_HOME:  g_dd.sel = 0; DD_EnsureVisible(0); InvalidateRect(g_dd.hwnd, NULL, FALSE); return 0;
            case VK_END:   g_dd.sel = g_dd.count - 1; DD_EnsureVisible(g_dd.sel); InvalidateRect(g_dd.hwnd, NULL, FALSE); return 0;
            case VK_RETURN: DD_Pick(g_dd.sel); return 0;
            case VK_ESCAPE: DD_Close(); return 0;
            case VK_TAB:   DD_Close(); break;   // Tab 交还给系统移动焦点
            default: break;
            }
            break;
        }
        if (wp == VK_DOWN) { DD_Open(hwnd); return 0; }
        if (wp == VK_F4 && !(GetKeyState(VK_MENU) & 0x8000)) { DD_Open(hwnd); return 0; }
        break;

    case WM_MOUSEWHEEL:
        if (mine) { DD_OnWheel(GET_WHEEL_DELTA_WPARAM(wp)); return 0; }
        break;

    case WM_KILLFOCUS:
        if (mine) DD_Close();
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case WM_NCDESTROY:
        RemoveWindowSubclass(hwnd, ComboSubclassProc, id);
        break;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static void RefreshEndpointList(HWND hwnd, bool keepSel)
{
    if (g_dd.hwnd) DD_Close();
    std::wstring keep;
    if (keepSel)
    {
        int sel = (int)SendMessageW(g_cmbOffline, CB_GETCURSEL, 0, 0);
        if (sel >= 0 && sel < (int)g_eps.size()) keep = g_eps[sel].Id;
    }

    g_eps = ListRender();
    SendMessageW(g_cmbOffline, CB_RESETCONTENT, 0, 0);
    SendMessageW(g_cmbOnline, CB_RESETCONTENT, 0, 0);

    int selOff = -1, selOn = 0;
    for (size_t i = 0; i < g_eps.size(); i++)
    {
        const wchar_t* nm = g_eps[i].Name.c_str();
        SendMessageW(g_cmbOffline, CB_ADDSTRING, 0, (LPARAM)nm);
        SendMessageW(g_cmbOnline, CB_ADDSTRING, 0, (LPARAM)nm);
        if (!keep.empty() && g_eps[i].Id == keep) selOff = (int)i;
        else if (keep.empty() && !g_pref.OfflineId.empty() && g_eps[i].Id == g_pref.OfflineId) selOff = (int)i;
    }
    SendMessageW(g_cmbOnline, CB_INSERTSTRING, 0, (LPARAM)L"自动识别 MCHOSE 耳机");
    // 自动识别项：把 selOn 默认指到 0
    if (!g_pref.OnlineId.empty())
    {
        for (size_t i = 0; i < g_eps.size(); i++)
            if (g_eps[i].Id == g_pref.OnlineId) selOn = (int)i + 1;
    }
    SendMessageW(g_cmbOffline, CB_SETCURSEL, selOff >= 0 ? selOff : 0, 0);
    SendMessageW(g_cmbOnline, CB_SETCURSEL, selOn, 0);

    InvalidateRect(hwnd, NULL, FALSE);
}

// 监控目标：手动指定的重连端点优先，否则显示自动识别到的 MCHOSE 耳机端点
static std::wstring ComputeTargetText()
{
    if (!g_pref.OnlineId.empty())
    {
        std::wstring n = NameOf(g_pref.OnlineId);
        if (!n.empty() && n != L"(无)") return n;
    }
    std::wstring h = FindHeadsetId();
    if (!h.empty()) return NameOf(h);
    return L"自动识别（未找到耳机端点）";
}

static void RefreshTargetText()
{
    std::wstring t = ComputeTargetText();
    if (t != g_targetText)
    {
        g_targetText = t;
        if (g_hWnd) InvalidateRect(g_hWnd, NULL, FALSE);
    }
}

static void UpdateLabels(HWND hwnd)
{
    RefreshTargetText();
    InvalidateRect(hwnd, NULL, FALSE);
}

static void AppendLogLine(const std::wstring& line)
{
    if (!g_editLog) return;
    // 只读 Edit 会拒绝 EM_REPLACESEL，临时解除再恢复
    SendMessageW(g_editLog, EM_SETREADONLY, FALSE, 0);
    int len = GetWindowTextLengthW(g_editLog);
    SendMessageW(g_editLog, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    std::wstring t = line + L"\r\n";
    SendMessageW(g_editLog, EM_REPLACESEL, FALSE, (LPARAM)t.c_str());
    // 超过 400 行就砍掉最前面的 200 行，避免常驻运行时日志框无限增长
    int lines = (int)SendMessageW(g_editLog, EM_GETLINECOUNT, 0, 0);
    if (lines > 400)
    {
        int cut = (int)SendMessageW(g_editLog, EM_LINEINDEX, 200, 0);
        if (cut > 0)
        {
            SendMessageW(g_editLog, EM_SETSEL, 0, (LPARAM)cut);
            SendMessageW(g_editLog, EM_REPLACESEL, FALSE, (LPARAM)L"");
        }
    }
    SendMessageW(g_editLog, EM_SCROLLCARET, 0, 0);
    SendMessageW(g_editLog, EM_SETREADONLY, TRUE, 0);
}

static void LoadRecentLog()
{
    if (!g_editLog) return;
    HANDLE h = CreateFileW(g_pref.LogPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD size = GetFileSize(h, NULL);
    if (size > 4096)
    {
        LARGE_INTEGER li;
        li.QuadPart = -(LONGLONG)4096;
        SetFilePointerEx(h, li, NULL, FILE_END);
    }
    std::string buf(size > 4096 ? 4096 : size, 0);
    DWORD got = 0;
    ReadFile(h, &buf[0], (DWORD)buf.size(), &got, NULL);
    CloseHandle(h);
    int wlen = MultiByteToWideChar(CP_UTF8, 0, buf.data(), (int)got, NULL, 0);
    if (wlen <= 0) return;
    std::wstring w(wlen, 0);
    MultiByteToWideChar(CP_UTF8, 0, buf.data(), (int)got, &w[0], wlen);
    // 从文件中部截取时第一行可能是半行，丢掉
    if (size > 4096)
    {
        size_t p = w.find(L'\n');
        if (p != std::wstring::npos) w = w.substr(p + 1);
    }
    SetWindowTextW(g_editLog, w.c_str());
    // 同步预填新版界面的日志环形缓冲（只取最近 500 行）
    {
        EnterCriticalSection(&g_logLock);
        g_logRing.clear();
        size_t start = 0;
        while (start <= w.size())
        {
            size_t nl = w.find(L'\n', start);
            std::wstring ln = (nl == std::wstring::npos) ? w.substr(start) : w.substr(start, nl - start);
            if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
            if (!ln.empty()) g_logRing.push_back(ln);
            if (nl == std::wstring::npos) break;
            start = nl + 1;
        }
        while (g_logRing.size() > 500) g_logRing.pop_front();
        g_logSeq++;
        LeaveCriticalSection(&g_logLock);
    }
    // 滚到最后一行（否则打开时停在最早的一行）
    int len = GetWindowTextLengthW(g_editLog);
    SendMessageW(g_editLog, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    SendMessageW(g_editLog, EM_SCROLLCARET, 0, 0);
}

// ---------------- 手机音频 UI 辅助 ----------------
static void TrayUpdateTip();
struct PhoneEnumJobX
{
    bool notify;
};
struct PhoneEnumResultX
{
    std::vector<PhoneDeviceX> devs;
    std::wstring err;
    bool notify;
};

static DWORD WINAPI PhoneEnumThreadX(LPVOID arg)
{
    PhoneEnumJobX* job = (PhoneEnumJobX*)arg;
    bool notify = job ? job->notify : false;
    delete job;
    PhoneEnumResultX* r = new PhoneEnumResultX();
    r->notify = notify;
    bool sup = WinRtPhoneSupportedNow();
    PhoneRememberSupport(sup);
    if (!sup) r->err = L"当前系统不支持";
    else r->devs = WinRtListPhoneDevices(&r->err);
    InterlockedExchange(&g_phoneUiBusy, 0);
    if (!PostMessageW(g_hWnd, WM_APP_PHONE_DEVS, 0, (LPARAM)r)) delete r;
    return 0;
}

static void PhoneRequestEnumX(HWND hwnd, bool notify)
{
    (void)hwnd;
    if (notify) InterlockedExchange(&g_phoneUiNotify, 1);
    if (InterlockedExchange(&g_phoneUiBusy, 1) != 0) return;
    PhoneEnumJobX* job = new PhoneEnumJobX();
    job->notify = false;
    HANDLE th = CreateThread(NULL, 0, PhoneEnumThreadX, job, 0, NULL);
    if (th) CloseHandle(th);
    else { delete job; InterlockedExchange(&g_phoneUiBusy, 0); }
}

static bool PhoneComboHasDevice()
{
    if (!g_cmbPhone) return false;
    int sel = (int)SendMessageW(g_cmbPhone, CB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= (int)g_phoneUiDevs.size()) return false;
    const PhoneDeviceX& pd = g_phoneUiDevs[sel];
    if (pd.Id.empty()) return false;
    if (pd.Name.find(L"不可用") != std::wstring::npos) return false;
    if (pd.Name.find(L"正在") != std::wstring::npos) return false;
    return true;
}

static bool PhoneConnectEnabled()
{
    if (!PhoneSupported()) return false;
    if (!PhoneComboHasDevice()) return false;
    int pst = PH_OFF;
    PhoneGetUiState(&pst, NULL, NULL);
    bool pconn = (pst == PH_CONNECTED || pst == PH_CONNECTING);
    bool online = (InterlockedCompareExchange(&g_online, 0, 0) == ST_ONLINE) && !g_pause;
    return pconn || online;
}

static bool BtnDisabled(const Btn& b)
{
    if (b.id == BTN_PHONE_REFRESH) return InterlockedCompareExchange(&g_phoneUiBusy, 0, 0) != 0;
    if (b.id == BTN_PHONE_CONNECT) return !PhoneConnectEnabled();
    return false;
}

static void UpdateLabels(HWND hwnd);

static void ApplyPhoneEnumResultX(HWND hwnd, PhoneEnumResultX* r)
{
    if (!r) return;
    std::vector<PhoneDeviceX> devs = r->devs;
    std::wstring err = r->err;
    bool notify = (InterlockedExchange(&g_phoneUiNotify, 0) != 0) || r->notify;
    delete r;
    if (!g_cmbPhone) return;
    if (g_dd.hwnd) DD_Close();

    std::wstring savedId = g_pref.PhoneAudioDeviceId;
    std::wstring savedName = g_pref.PhoneAudioDeviceName;
    SendMessageW(g_cmbPhone, CB_RESETCONTENT, 0, 0);
    g_phoneUiDevs.clear();
    EnableWindow(g_cmbPhone, TRUE);

    int sel = -1;
    for (size_t i = 0; i < devs.size(); i++)
    {
        g_phoneUiDevs.push_back(devs[i]);
        SendMessageW(g_cmbPhone, CB_ADDSTRING, 0, (LPARAM)devs[i].Name.c_str());
        if (!savedId.empty() && devs[i].Id == savedId) sel = (int)i;
    }

    if (devs.size() > 0)
    {
        if (sel < 0 && !savedId.empty())
        {
            std::wstring nm = (savedName.empty() ? L"上次选择的手机" : savedName) + L"（当前不可用）";
            PhoneDeviceX pd; pd.Id = savedId; pd.Name = nm;
            g_phoneUiDevs.push_back(pd);
            SendMessageW(g_cmbPhone, CB_ADDSTRING, 0, (LPARAM)nm.c_str());
            sel = (int)g_phoneUiDevs.size() - 1;
        }
        if (sel < 0) sel = 0;
        SendMessageW(g_cmbPhone, CB_SETCURSEL, (WPARAM)sel, 0);
    }
    else
    {
        if (!savedId.empty())
        {
            std::wstring nm = (savedName.empty() ? L"上次选择的手机" : savedName) + L"（不可用）";
            PhoneDeviceX pd; pd.Id = savedId; pd.Name = nm;
            g_phoneUiDevs.push_back(pd);
            SendMessageW(g_cmbPhone, CB_ADDSTRING, 0, (LPARAM)nm.c_str());
            SendMessageW(g_cmbPhone, CB_SETCURSEL, 0, 0);
        }
        else
        {
            std::wstring ph = err.empty() ? L"未找到已配对手机" : (L"查找失败：" + err);
            PhoneDeviceX pd; pd.Name = ph;
            g_phoneUiDevs.push_back(pd);
            SendMessageW(g_cmbPhone, CB_ADDSTRING, 0, (LPARAM)ph.c_str());
            SendMessageW(g_cmbPhone, CB_SETCURSEL, 0, 0);
            EnableWindow(g_cmbPhone, FALSE);
        }
    }

    if (sel >= 0 && sel < (int)g_phoneUiDevs.size())
    {
        const PhoneDeviceX& chosen = g_phoneUiDevs[sel];
        if (!chosen.Id.empty() && chosen.Name.find(L"不可用") == std::wstring::npos &&
            (chosen.Id != g_pref.PhoneAudioDeviceId || chosen.Name != g_pref.PhoneAudioDeviceName))
        {
            g_pref.PhoneAudioDeviceId = chosen.Id;
            g_pref.PhoneAudioDeviceName = chosen.Name;
            PrefsSave();
            if (notify) Log(L"选择手机音频设备：" + chosen.Name);
        }
    }
    PhoneSyncConfig();

    if (notify)
    {
        if (devs.size() > 0) Log(Fmt(L"已找到 %d 台已配对手机", (int)devs.size()));
        else Log(std::wstring(L"未找到已配对手机") + (err.empty() ? L"" : (L"：" + err)));
    }
    UpdateLabels(hwnd);
    TrayUpdateTip();
}

// ---------------- 自绘数值步进器（替代老式 EDIT + UpDown） ----------------
// 原生 EDIT + msctls_updown32 是老式凹陷输入框 + 上下小箭头。
// 这里换成圆角胶囊：左右 −/+ 按钮（悬停/按下反馈）+ 居中数值，
// 聚焦时青色描边；支持点击、按住连发、滚轮、↑↓/PgUp/PgDn/Home/End，也可直接输入数字后回车。
static const wchar_t* STEP_CLASS = L"MCHOSEStepper";
struct StepperState
{
    int value;
    int minV, maxV, step;
    int hover;      // 0 无 / 1 减 / 2 加
    int down;       // 0 无 / 1 减 / 2 加
    bool focused;
    bool editing;
    std::wstring buf;
    bool caretOn;
    int repeatCount;

    StepperState() : value(0), minV(0), maxV(100), step(1), hover(0), down(0), focused(false), editing(false), caretOn(false), repeatCount(0) {}
};

// 每个步进器控件各自一份状态，挂在 GWLP_USERDATA 上（原来全局 g_step 导致两个步进器共用同一个值）
static StepperState* StepOf(HWND hwnd)
{
    return (StepperState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
}

static void Step_Init(HWND hwnd, int minV, int maxV, int step, int value)
{
    StepperState* sp = new StepperState();
    sp->minV = minV;
    sp->maxV = maxV;
    sp->step = step;
    if (value < minV) value = minV;
    if (value > maxV) value = maxV;
    sp->value = value;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)sp);
}

static int Step_BtnW() { return S(24); }

static int Step_Hit(HWND hwnd, int x, int y)
{
    StepperState& st = *StepOf(hwnd);
    RECT rc; GetClientRect(hwnd, &rc);
    if (y < 0 || y >= rc.bottom) return 0;
    int bw = Step_BtnW();
    if (x >= 0 && x < bw) return 1;
    if (x >= rc.right - bw && x < rc.right) return 2;
    return 0;
}

static void Step_SetValue(HWND hwnd, int v)
{
    StepperState& st = *StepOf(hwnd);
    if (v < st.minV) v = st.minV;
    if (v > st.maxV) v = st.maxV;
    if (v != st.value)
    {
        st.value = v;
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static void Step_Commit(HWND hwnd)
{
    StepperState& st = *StepOf(hwnd);
    if (!st.editing) return;
    st.editing = false;
    KillTimer(hwnd, 2);
    st.caretOn = false;
    bool hasDigit = false;
    for (size_t i = 0; i < st.buf.size(); i++)
        if (st.buf[i] >= L'0' && st.buf[i] <= L'9') { hasDigit = true; break; }
    int v = _wtoi(st.buf.c_str());
    st.buf.clear();
    if (hasDigit) Step_SetValue(hwnd, v);
    else InvalidateRect(hwnd, NULL, FALSE);
}

static void Step_Cancel(HWND hwnd)
{
    StepperState& st = *StepOf(hwnd);
    if (!st.editing) return;
    st.editing = false;
    st.buf.clear();
    st.caretOn = false;
    KillTimer(hwnd, 2);
    InvalidateRect(hwnd, NULL, FALSE);
}

static void Step_Add(HWND hwnd, int delta)
{
    StepperState& st = *StepOf(hwnd);
    Step_Commit(hwnd);
    Step_SetValue(hwnd, st.value + delta);
}

static void Step_RestartCaret(HWND hwnd)
{
    StepperState& st = *StepOf(hwnd);
    st.caretOn = true;
    KillTimer(hwnd, 2);
    SetTimer(hwnd, 2, 530, NULL);
    InvalidateRect(hwnd, NULL, FALSE);
}

static void Step_Paint(HWND hwnd, HDC target)
{
    StepperState& st = *StepOf(hwnd);
    RECT rc; GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    if (w <= 0 || h <= 0) return;

    HDC mem = CreateCompatibleDC(target);
    HBITMAP bmp = CreateCompatibleBitmap(target, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);

    HBRUSH bg = CreateSolidBrush(C_CARD);
    FillRect(mem, &rc, bg);
    DeleteObject(bg);

    int bw = Step_BtnW();
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);

        GraphicsPath path;
        float d = (float)(S(8) * 2);
        RectF rf(0, 0, (REAL)(w - 1), (REAL)(h - 1));
        if (d > rf.Width) d = rf.Width;
        if (d > rf.Height) d = rf.Height;
        path.AddArc(rf.X, rf.Y, d, d, 180, 90);
        path.AddArc(rf.X + rf.Width - d, rf.Y, d, d, 270, 90);
        path.AddArc(rf.X + rf.Width - d, rf.Y + rf.Height - d, d, d, 0, 90);
        path.AddArc(rf.X, rf.Y + rf.Height - d, d, d, 90, 90);
        path.CloseFigure();

        SolidBrush fill(Color(255, GetRValue(C_INPUT_BG), GetGValue(C_INPUT_BG), GetBValue(C_INPUT_BG)));
        g.FillPath(&fill, &path);

        // 左右按钮的悬停/按下底色（裁剪在圆角内）
        bool minusHi = (st.down == 1) || (st.down == 0 && st.hover == 1);
        bool plusHi = (st.down == 2) || (st.down == 0 && st.hover == 2);
        if (minusHi || plusHi)
        {
            Region oldRgn;
            g.GetClip(&oldRgn);
            g.SetClip(&path, CombineModeReplace);
            if (minusHi)
            {
                COLORREF c = (st.down == 1) ? C_STEP_DOWN : C_STEP_HOVER;
                SolidBrush b(Color(255, GetRValue(c), GetGValue(c), GetBValue(c)));
                g.FillRectangle(&b, 0, 0, bw, h);
            }
            if (plusHi)
            {
                COLORREF c = (st.down == 2) ? C_STEP_DOWN : C_STEP_HOVER;
                SolidBrush b(Color(255, GetRValue(c), GetGValue(c), GetBValue(c)));
                g.FillRectangle(&b, w - bw, 0, bw, h);
            }
            g.SetClip(&oldRgn);
        }

        COLORREF bc = st.focused ? C_PRIMARY : C_BTN_BORDER;
        REAL pw = st.focused ? (REAL)(1.4f * g_scale) : 1.0f;
        Pen border(Color(255, GetRValue(bc), GetGValue(bc), GetBValue(bc)), pw);
        g.DrawPath(&border, &path);

        float gs = g_scale;
        float half = (float)S(4);
        float cy = h / 2.0f;
        float cx1 = bw / 2.0f;
        float cx2 = w - bw / 2.0f;
        bool atMin = (!st.editing && st.value <= st.minV);
        bool atMax = (!st.editing && st.value >= st.maxV);
        COLORREF cm = (st.down == 1) ? C_PRIMARY_DOWN
                     : (st.hover == 1 && !atMin) ? C_PRIMARY
                     : (atMin ? C_STEP_DISABLED : C_STEP_ARROW);
        COLORREF cp = (st.down == 2) ? C_PRIMARY_DOWN
                     : (st.hover == 2 && !atMax) ? C_PRIMARY
                     : (atMax ? C_STEP_DISABLED : C_STEP_ARROW);
        {
            Pen p(Color(255, GetRValue(cm), GetGValue(cm), GetBValue(cm)), 1.6f * gs);
            p.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
            g.DrawLine(&p, cx1 - half, cy, cx1 + half, cy);
        }
        {
            Pen p(Color(255, GetRValue(cp), GetGValue(cp), GetBValue(cp)), 1.6f * gs);
            p.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
            g.DrawLine(&p, cx2 - half, cy, cx2 + half, cy);
            g.DrawLine(&p, cx2, cy - half, cx2, cy + half);
        }
    }

    std::wstring s = st.editing ? st.buf : Fmt(L"%d", st.value);
    RECT tr = { bw, 0, w - bw, h };
    DrawTextGdi(mem, g_fBody, C_TEXT_MAIN, tr, s, DT_CENTER | DT_SINGLELINE | DT_VCENTER);

    if (st.editing && st.focused && st.caretOn)
    {
        SIZE sz = { 0, 0 };
        HFONT oldf = (HFONT)SelectObject(mem, g_fBody);
        GetTextExtentPoint32W(mem, s.c_str(), (int)s.size(), &sz);
        SelectObject(mem, oldf);
        int cx = w / 2 + sz.cx / 2 + S(2);
        int ch = S(14);
        HPEN pk = CreatePen(PS_SOLID, 1, C_PRIMARY);
        HPEN oldp = (HPEN)SelectObject(mem, pk);
        MoveToEx(mem, cx, h / 2 - ch / 2, NULL);
        LineTo(mem, cx, h / 2 + ch / 2);
        SelectObject(mem, oldp);
        DeleteObject(pk);
    }

    BitBlt(target, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static int Step_GetValue(HWND hwnd)
{
    StepperState* sp = StepOf(hwnd);
    return sp ? sp->value : 0;
}

static LRESULT CALLBACK StepProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCDESTROY)
    {
        delete StepOf(hwnd);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    StepperState* sp = StepOf(hwnd);
    if (!sp) return DefWindowProcW(hwnd, msg, wp, lp);
    StepperState& st = *sp;
    switch (msg)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        Step_Paint(hwnd, dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;

    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTCHARS;

    case WM_SETFOCUS:
        st.focused = true;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_KILLFOCUS:
        Step_Commit(hwnd);
        st.focused = false;
        st.down = 0;
        st.hover = 0;
        KillTimer(hwnd, 1);
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;

    case WM_MOUSEMOVE:
    case WM_MOUSELEAVE:
    {
        if (msg == WM_MOUSELEAVE)
        {
            if (st.down == 0 && st.hover != 0)
            {
                st.hover = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        int hv = (st.down != 0) ? st.hover : Step_Hit(hwnd, x, y);
        if (hv != st.hover)
        {
            st.hover = hv;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        TRACKMOUSEEVENT tme;
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd;
        TrackMouseEvent(&tme);
        return 0;
    }

    case WM_LBUTTONDOWN:
    {
        SetFocus(hwnd);
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        Step_Commit(hwnd);
        int hit = Step_Hit(hwnd, x, y);
        if (hit == 0) return 0;
        if (hit == 1 && st.value <= st.minV) return 0;
        if (hit == 2 && st.value >= st.maxV) return 0;
        st.down = hit;
        st.hover = hit;
        Step_Add(hwnd, hit == 1 ? -st.step : st.step);
        st.repeatCount = 0;
        SetTimer(hwnd, 1, 420, NULL);
        SetCapture(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_LBUTTONUP:
    {
        if (st.down != 0)
        {
            KillTimer(hwnd, 1);
            st.down = 0;
            st.hover = Step_Hit(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if (GetCapture() == hwnd) ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_CAPTURECHANGED:
        if ((HWND)lp != hwnd && st.down != 0)
        {
            KillTimer(hwnd, 1);
            st.down = 0;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_TIMER:
        if (wp == 1)
        {
            if (st.down == 0) { KillTimer(hwnd, 1); return 0; }
            st.repeatCount++;
            if (st.repeatCount == 1) SetTimer(hwnd, 1, 45, NULL);
            Step_Add(hwnd, st.down == 1 ? -st.step : st.step);
        }
        else if (wp == 2)
        {
            if (st.editing && st.focused)
            {
                st.caretOn = !st.caretOn;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            else KillTimer(hwnd, 2);
        }
        return 0;

    case WM_KEYDOWN:
        switch (wp)
        {
        case VK_UP:    Step_Add(hwnd, st.step); return 0;
        case VK_DOWN:  Step_Add(hwnd, -st.step); return 0;
        case VK_PRIOR: Step_Add(hwnd, st.step * 10); return 0;
        case VK_NEXT:  Step_Add(hwnd, -st.step * 10); return 0;
        case VK_HOME:  Step_Commit(hwnd); Step_SetValue(hwnd, st.minV); return 0;
        case VK_END:   Step_Commit(hwnd); Step_SetValue(hwnd, st.maxV); return 0;
        case VK_RETURN: Step_Commit(hwnd); return 0;
        case VK_ESCAPE: Step_Cancel(hwnd); return 0;
        case VK_BACK:
            if (st.editing)
            {
                if (!st.buf.empty()) st.buf.erase(st.buf.size() - 1);
                Step_RestartCaret(hwnd);
            }
            return 0;
        }
        break;

    case WM_CHAR:
    {
        wchar_t ch = (wchar_t)wp;
        if (ch >= L'0' && ch <= L'9')
        {
            if (!st.editing)
            {
                st.editing = true;
                st.buf.clear();
            }
            if (st.buf.size() < 4) st.buf.push_back(ch);
            Step_RestartCaret(hwnd);
            return 0;
        }
        if (ch < 32) return 0;
        break;
    }

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 2);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void LayoutControls(HWND hwnd)
{
    (void)hwnd;

    // 下拉框只按「显示高度」放置；高度给大会把下面控件的点击挡住，
    // 下拉列表的可见项数用 CB_SETMINVISIBLE 撑开。
    MoveWindow(g_cmbOffline, S(34), S(212), S(452), S(28), TRUE);
    MoveWindow(g_cmbOnline, S(34), S(268), S(452), S(28), TRUE);
    SendMessageW(g_cmbOffline, CB_SETMINVISIBLE, 10, 0);
    SendMessageW(g_cmbOnline, CB_SETMINVISIBLE, 10, 0);
    MoveWindow(g_chkMicAuto, S(206), S(162), S(288), S(24), TRUE);

    MoveWindow(g_chkAutoStart, S(34), S(488), S(340), S(24), TRUE);
    MoveWindow(g_chkPause, S(34), S(514), S(116), S(24), TRUE);
    MoveWindow(g_stepPoll, S(220), S(512), S(96), S(26), TRUE);
    MoveWindow(g_chkTrayBattery, S(34), S(576), S(170), S(24), TRUE);
    MoveWindow(g_chkLowBattery, S(212), S(576), S(270), S(24), TRUE);
    MoveWindow(g_stepBattery, S(94), S(544), S(76), S(26), TRUE);
    if (g_chkAutoUpdate) MoveWindow(g_chkAutoUpdate, S(34), S(604), S(396), S(24), TRUE);

    // 卡片 4：手机蓝牙音频
    MoveWindow(g_chkPhoneAuto, S(34), S(704), S(260), S(24), TRUE);
    MoveWindow(g_chkPhoneOffline, S(282), S(704), S(210), S(24), TRUE);
    MoveWindow(g_cmbPhone, S(94), S(732), S(306), S(28), TRUE);
    SendMessageW(g_cmbPhone, CB_SETMINVISIBLE, 10, 0);
    MoveWindow(g_chkPhoneReconnect, S(34), S(770), S(452), S(24), TRUE);

    MoveWindow(g_editLog, S(16), S(898), S(488), S(90), TRUE);

    g_btnCount = 0;
    Btn b;
    memset(&b, 0, sizeof(b));

    b.rc.left = S(380); b.rc.top = S(298); b.rc.right = S(470); b.rc.bottom = S(328);
    b.text = L"刷新列表"; b.primary = false; b.id = BTN_REFRESH; g_btns[g_btnCount++] = b;

    b.rc.left = S(288); b.rc.top = S(542); b.rc.right = S(378); b.rc.bottom = S(570);
    b.text = L"导出诊断包"; b.primary = false; b.id = BTN_DIAG; g_btns[g_btnCount++] = b;

    b.rc.left = S(386); b.rc.top = S(542); b.rc.right = S(486); b.rc.bottom = S(570);
    b.text = L"立即获取"; b.primary = false; b.id = BTN_BATTERY; g_btns[g_btnCount++] = b;

    b.rc.left = S(408); b.rc.top = S(730); b.rc.right = S(488); b.rc.bottom = S(760);
    b.text = L"刷新"; b.primary = false; b.id = BTN_PHONE_REFRESH; g_btns[g_btnCount++] = b;

    b.rc.left = S(382); b.rc.top = S(800); b.rc.right = S(486); b.rc.bottom = S(830);
    b.text = L"立即连接"; b.primary = false; b.id = BTN_PHONE_CONNECT; g_btns[g_btnCount++] = b;

    b.rc.left = S(16); b.rc.top = S(850); b.rc.right = S(142); b.rc.bottom = S(888);
    b.text = L"保存并应用"; b.primary = true; b.id = BTN_SAVE; g_btns[g_btnCount++] = b;

    b.rc.left = S(150); b.rc.top = S(850); b.rc.right = S(308); b.rc.bottom = S(888);
    b.text = L"立即切到所选设备"; b.primary = false; b.id = BTN_TEST; g_btns[g_btnCount++] = b;

    b.rc.left = S(316); b.rc.top = S(850); b.rc.right = S(402); b.rc.bottom = S(888);
    b.text = L"复制日志"; b.primary = false; b.id = BTN_COPYLOG; g_btns[g_btnCount++] = b;

    b.rc.left = S(410); b.rc.top = S(850); b.rc.right = S(504); b.rc.bottom = S(888);
    b.text = L"打开数据目录"; b.primary = false; b.id = BTN_LOGDIR; g_btns[g_btnCount++] = b;

    // 旧版界面深色/浅色主题切换（放在「启动与运行」卡片标题右侧）
    b.rc.left = S(386); b.rc.top = S(456); b.rc.right = S(486); b.rc.bottom = S(480);
    b.text = g_uiDark ? L"浅色模式" : L"深色模式"; b.primary = false; b.id = BTN_THEME; g_btns[g_btnCount++] = b;
}

static void PaintWindow(HWND hwnd, HDC hdcTarget)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;

    HDC mem = CreateCompatibleDC(hdcTarget);
    HBITMAP bmp = CreateCompatibleBitmap(hdcTarget, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);

    // 背景
    HBRUSH bg = CreateSolidBrush(C_BG);
    FillRect(mem, &rc, bg);
    DeleteObject(bg);

    RECT rCard1 = { S(16), S(16), S(504), S(144) };
    RECT rCard2 = { S(16), S(154), S(504), S(330) };
    RECT rCard3 = { S(16), S(450), S(504), S(634) };
    RECT rCard4 = { S(16), S(644), S(504), S(840) };
    RECT rLogFrame = { S(15), S(897), S(505), S(989) };
    RECT rVerPill = { S(88), S(27), S(150), S(45) };

    int phoneState = PH_OFF;
    std::wstring phoneDetail, phoneDev;
    PhoneGetUiState(&phoneState, &phoneDetail, &phoneDev);
    bool phoneConn = (phoneState == PH_CONNECTED || phoneState == PH_CONNECTING);

    // GDI+ 画卡片与按钮底板
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        DrawRoundRect(g, rCard1, S(10), C_CARD, C_BORDER);
        DrawRoundRect(g, rCard2, S(10), C_CARD, C_BORDER);
        DrawRoundRect(g, rCard3, S(10), C_CARD, C_BORDER);
        DrawRoundRect(g, rCard4, S(10), C_CARD, C_BORDER);
        DrawRoundRect(g, rVerPill, S(8), C_TRACK, C_TRACK);
        DrawRoundRect(g, rLogFrame, S(8), C_LOG_BG, C_INPUT_BORDER);
        for (int i = 0; i < g_btnCount; i++)
        {
            Btn& b = g_btns[i];
            bool dis = BtnDisabled(b);
            COLORREF fill, border;
            if (b.primary)
            {
                fill = b.down ? C_PRIMARY_DOWN : (b.hover ? C_PRIMARY_HOVER : C_PRIMARY);
                border = fill;
            }
            else
            {
                if (dis) { fill = C_CARD; border = C_BORDER; }
                else
                {
                    fill = b.down ? C_BTN_DOWN : (b.hover ? C_BTN_HOVER : C_CARD);
                    border = C_BTN_BORDER;
                }
            }
            DrawRoundRect(g, b.rc, S(8), fill, border);
        }
    }

    // 运行状态 + 版本号徽标
    RECT r;
    r.left = S(34); r.top = S(28); r.right = S(84); r.bottom = S(44);
    DrawTextGdi(mem, g_fCaption, C_TEXT_MUTED, r, L"运行状态", DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    DrawTextGdi(mem, g_fSmall, C_TEXT_SUB, rVerPill, APP_VERSION, DT_CENTER | DT_SINGLELINE | DT_VCENTER);

    // 状态卡片右上角显示监控目标（确认没选错/自动识别到了哪个耳机端点）
    r.left = S(158); r.top = S(28); r.right = S(486); r.bottom = S(44);
    DrawTextGdi(mem, g_fSmall, C_TEXT_MUTED, r, L"监控目标：" + g_targetText,
        DT_RIGHT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

    LONG st = InterlockedCompareExchange(&g_online, 0, 0);
    std::wstring statusText;
    COLORREF statusColor;
    if (g_pause) { statusText = L"耳机：已暂停监控"; statusColor = C_TEXT_MUTED; }
    else if (st == ST_ONLINE) { statusText = L"耳机：已连接"; statusColor = C_SUCCESS; }
    else if (st == ST_OFFLINE) { statusText = L"耳机：已断开"; statusColor = C_DANGER; }
    else { statusText = L"耳机：检测中…"; statusColor = C_TEXT_MUTED; }

    r.left = S(34); r.top = S(46); r.right = S(300); r.bottom = S(74);
    DrawTextGdi(mem, g_fStatus, statusColor, r, statusText, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

    LONG rv = InterlockedCompareExchange(&g_receiver, 0, 0);
    std::wstring recvText;
    COLORREF recvColor;
    if (rv == ST_ONLINE) { recvText = L"接收器：已连接"; recvColor = C_SUCCESS; }
    else if (rv == ST_OFFLINE) { recvText = L"接收器：未检测到"; recvColor = C_DANGER; }
    else { recvText = L"接收器：检测中…"; recvColor = C_TEXT_MUTED; }

    r.left = S(300); r.top = S(49); r.right = S(486); r.bottom = S(69);
    DrawTextGdi(mem, g_fBadge, recvColor, r, recvText, DT_RIGHT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

    // 当前默认播放：带语义着色（MCHOSE 耳机端点高亮）
    {
        std::wstring dl = L"当前默认播放：";
        RECT rl = { S(34), S(76), S(220), S(94) };
        DrawTextGdi(mem, g_fBody, C_TEXT_SUB, rl, dl, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        HFONT oldf = (HFONT)SelectObject(mem, g_fBody);
        SIZE dlsz = { 0, 0 };
        GetTextExtentPoint32W(mem, dl.c_str(), (int)dl.size(), &dlsz);
        SelectObject(mem, oldf);
        std::wstring defName = g_curDefaultName.empty() ? L"…" : g_curDefaultName;
        COLORREF dcol = Contains(Upper(defName), L"MCHOSE") ? C_PRIMARY : C_TEXT_MAIN;
        RECT rv2 = { S(34) + dlsz.cx, S(76), S(490), S(94) };
        DrawTextGdi(mem, g_fBody, dcol, rv2, defName, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    }

    r.left = S(34); r.top = S(94); r.right = S(490); r.bottom = S(110);
    std::wstring mon = g_pause ? L"监控：已暂停" : Fmt(L"监控：运行中 · 每 %d ms 检测一次", g_pref.PollMs);
    DrawTextGdi(mem, g_fSmall, C_TEXT_MUTED, r, mon, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // 电量行（辅助信息）：状态 + 百分比，右侧更新时间
    {
        LONG pct = InterlockedCompareExchange(&g_batteryPct, 0, 0);
        LONG bst = InterlockedCompareExchange(&g_batteryStatus, 0, 0);
        LONG berr = InterlockedCompareExchange(&g_batteryErr, 0, 0);
        LONG bq = InterlockedCompareExchange(&g_batteryQuerying, 0, 0);
        LONG updClock = InterlockedCompareExchange(&g_batteryUpdatedClock, 0, 0);
        LONG updTick = InterlockedCompareExchange(&g_batteryUpdatedTick, 0, 0);
        std::wstring btxt;
        COLORREF bcol = C_TEXT_MUTED;
        if (g_pause) btxt = L"电量：已暂停";
        else if (rv == ST_OFFLINE) btxt = L"电量：接收器未检测";
        else if (st != ST_ONLINE) btxt = L"电量：等待耳机连接";
        else if (bq) { btxt = L"电量：查询中…"; bcol = C_INFO; }
        else if (berr == BERR_UNSUPPORTED) btxt = L"电量：当前固件不支持";
        else if (pct < 0 && bst == 26) btxt = L"电量：耳机休眠";
        else if (berr == BERR_NO_REPLY && updClock == 0) btxt = L"电量：暂无数据";
        else if (pct < 0) btxt = L"电量：暂无数据";
        else
        {
            btxt = Fmt(L"电量：%d%%", (int)pct);
            const wchar_t* sn = BatteryStatusName((int)bst);
            if (sn[0]) btxt += std::wstring(L" · ") + sn;
            if (bst == 3) bcol = C_INFO;
            else if (bst == 4) bcol = C_SUCCESS;
            else if (pct <= 20) bcol = C_DANGER;
            else if (pct <= 40) bcol = C_WARN;
            else bcol = C_SUCCESS;
        }
        if (berr == BERR_UNSUPPORTED) bcol = C_TEXT_MUTED;
        r.left = S(34); r.top = S(116); r.right = S(328); r.bottom = S(138);
        DrawTextGdi(mem, g_fBadge, bcol, r, btxt, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

        std::wstring ut = L"尚未获取";
        int expireMin = g_pref.BatteryPollMin * 2;
        if (expireMin < 30) expireMin = 30;
        if (updClock > 0)
        {
            int hh = (int)(updClock / 3600), mm = (int)((updClock / 60) % 60), ss = (int)(updClock % 60);
            LONG nowTick = (LONG)(GetTickCount64() / 1000);
            bool stale = (nowTick - updTick) > expireMin * 60;
            ut = Fmt(stale ? L"上次 %02d:%02d:%02d" : L"更新 %02d:%02d:%02d", hh, mm, ss);
        }
        r.left = S(300); r.top = S(119); r.right = S(486); r.bottom = S(137);
        DrawTextGdi(mem, g_fSmall, C_TEXT_MUTED, r, ut, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
    }

    // 卡片 2
    r.left = S(34); r.top = S(166); r.right = S(480); r.bottom = S(182);
    DrawTextGdi(mem, g_fCaption, C_TEXT_MUTED, r, L"切换规则", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    r.left = S(34); r.top = S(192); r.right = S(400); r.bottom = S(208);
    DrawTextGdi(mem, g_fBody, C_TEXT_SUB, r, L"兜底输出设备（原扬声器不可用时）", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    r.left = S(34); r.top = S(248); r.right = S(400); r.bottom = S(266);
    DrawTextGdi(mem, g_fBody, C_TEXT_SUB, r, L"耳机重新连上后，切换到", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    r.left = S(34); r.top = S(298); r.right = S(374); r.bottom = S(328);
    DrawTextGdi(mem, g_fSmall, C_TEXT_MUTED, r, L"连上时记住当前扬声器，断开恢复；不可用才切兜底设备。\r\n只在默认播放仍是耳机时切换，手动选的设备不会被抢。",
        DT_LEFT | DT_WORDBREAK);

    // 卡片 3
    r.left = S(34); r.top = S(462); r.right = S(480); r.bottom = S(478);
    DrawTextGdi(mem, g_fCaption, C_TEXT_MUTED, r, L"启动与运行", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    r.left = S(160); r.top = S(516); r.right = S(220); r.bottom = S(534);
    DrawTextGdi(mem, g_fBody, C_TEXT_SUB, r, L"检测间隔", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    r.left = S(322); r.top = S(516); r.right = S(362); r.bottom = S(534);
    DrawTextGdi(mem, g_fSmall, C_TEXT_MUTED, r, L"毫秒", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // 电量行：间隔标签 + 提示（步进器和按钮是子控件/自绘按钮）
    r.left = S(34); r.top = S(548); r.right = S(94); r.bottom = S(566);
    DrawTextGdi(mem, g_fBody, C_TEXT_SUB, r, L"电量间隔", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    r.left = S(176); r.top = S(548); r.right = S(284); r.bottom = S(566);
    DrawTextGdi(mem, g_fSmall, C_TEXT_MUTED, r, L"分钟（0=关闭）", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // 卡片 4：手机蓝牙音频（A2DP Sink）
    r.left = S(34); r.top = S(656); r.right = S(480); r.bottom = S(672);
    DrawTextGdi(mem, g_fCaption, C_TEXT_MUTED, r, L"手机蓝牙音频（A2DP Sink）", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    {
        std::wstring ptext = L"手机音频：未启用";
        COLORREF pcol = C_TEXT_MUTED;
        if (!PhoneSupportChecked())
        {
            ptext = L"手机音频：检测中…";
        }
        else if (!PhoneSupported())
        {
            ptext = L"手机音频：当前系统不支持（需 Windows 10 2004 及以上）";
        }
        else if (phoneState == PH_CONNECTED)
        {
            ptext = L"手机音频：已连接";
            if (!phoneDev.empty()) ptext += L" · " + phoneDev;
            if (phoneDetail.find(L"保留") != std::wstring::npos || phoneDetail.find(L"重连") != std::wstring::npos)
                ptext += L"（" + phoneDetail + L"）";
            pcol = C_SUCCESS;
        }
        else if (phoneState == PH_CONNECTING)
        {
            if (phoneDetail.find(L"自动重连") != std::wstring::npos) ptext = L"手机音频：" + phoneDetail;
            else
            {
                ptext = L"手机音频：正在连接";
                if (!phoneDev.empty()) ptext += L" · " + phoneDev;
                ptext += L"…";
            }
            pcol = C_INFO;
        }
        else if (phoneState == PH_ERROR)
        {
            ptext = L"手机音频：" + (phoneDetail.empty() ? std::wstring(L"连接失败") : phoneDetail);
            pcol = C_DANGER;
        }
        else if (phoneState == PH_PAUSED)
        {
            ptext = L"手机音频：监控已暂停";
        }
        else if (phoneState == PH_UNSUPPORTED)
        {
            ptext = L"手机音频：" + (phoneDetail.empty() ? std::wstring(L"当前系统不支持") : phoneDetail);
        }
        else if (!phoneDetail.empty())
        {
            ptext = L"手机音频：" + phoneDetail;
            if (phoneDetail.find(L"未选择") != std::wstring::npos || phoneDetail.find(L"未启用") != std::wstring::npos ||
                phoneDetail.find(L"等待手机蓝牙") != std::wstring::npos)
                pcol = C_WARN;
        }
        r.left = S(34); r.top = S(677); r.right = S(486); r.bottom = S(699);
        DrawTextGdi(mem, g_fBadge, pcol, r, ptext, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    }

    r.left = S(34); r.top = S(738); r.right = S(94); r.bottom = S(758);
    DrawTextGdi(mem, g_fBody, C_TEXT_SUB, r, L"手机设备", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    r.left = S(34); r.top = S(804); r.right = S(370); r.bottom = S(824);
    DrawTextGdi(mem, g_fSmall, C_TEXT_MUTED, r, L"需先在系统设置里把手机和电脑蓝牙配对", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // 耳机麦克风卡片
    MicDrawCard(mem);

    // 按钮文字
    for (int i = 0; i < g_btnCount; i++)
    {
        Btn& b = g_btns[i];
        bool dis = BtnDisabled(b);
        std::wstring label = b.text;
        if (b.id == BTN_PHONE_CONNECT) label = phoneConn ? L"立即断开" : L"立即连接";
        if (b.id == BTN_THEME) label = g_uiDark ? L"浅色模式" : L"深色模式";
        COLORREF tc = dis ? C_TEXT_MUTED : (b.primary ? C_ON_PRIMARY : C_BTN_TEXT);
        DrawTextGdi(mem, b.primary ? g_fBtnPrimary : g_fBtn, tc, b.rc, label,
            DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    }

    // 双版本冲突：整块盖住「运行状态」卡片，红底红字，一眼能看到
    if (InterlockedCompareExchange(&g_conflict, 0, 0) != 0)
    {
        Graphics gc(mem);
        gc.SetSmoothingMode(SmoothingModeAntiAlias);
        DrawRoundRect(gc, rCard1, S(10), C_DANGER_BG, C_DANGER_BORDER);

        RECT rcT = { S(34), S(28), S(492), S(56) };
        DrawTextGdi(mem, g_fStatus, C_DANGER_TEXT, rcT,
            L"⚠ 检测到 C# 版同时在运行", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        RECT rcB = { S(34), S(58), S(492), S(76) };
        DrawTextGdi(mem, g_fBody, C_DANGER_TEXT, rcB,
            L"本程序（C++ 版）的自动切换不会生效。", DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        RECT rcC = { S(34), S(76), S(492), S(94) };
        DrawTextGdi(mem, g_fBody, C_DANGER_TEXT, rcC,
            L"请到托盘退出其中一个版本，只保留一个在运行。", DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    }

    BitBlt(hdcTarget, 0, 0, w, h, mem, 0, 0, SRCCOPY);

    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

// 托盘
#define WM_TRAYICON (WM_APP + 10)
static NOTIFYICONDATAW g_nid;
static UINT g_taskbarCreated = 0;
static HICON g_trayIcon = NULL;
static int g_trayDotState = -1;

// 第二个托盘图标：耳机电量（辅助功能，可在界面/托盘菜单关闭）
static NOTIFYICONDATAW g_nidBatt;
static HICON g_battIcon = NULL;
static std::wstring g_battIconKey;
static bool g_battAdded = false;
static int g_lowNotified = 0;   // 0 未提醒 / 1 已提醒 20% / 2 已提醒 10%

static void TrayBalloon(const std::wstring& title, const std::wstring& text);

// 托盘图标右下角加状态小圆点：绿=在线 / 红=断开 / 橙=暂停 / 灰=检测中
static HICON MakeTrayIcon(int state)
{
    int sz = GetSystemMetrics(SM_CXSMICON);
    if (sz < 16) sz = 16;
    HICON out = NULL;
    Bitmap bmp(sz, sz, PixelFormat32bppARGB);
    {
        Graphics g(&bmp);
        g.Clear(Color(0, 0, 0, 0));
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        HDC dc = g.GetHDC();
        DrawIconEx(dc, 0, 0, g_icon, sz, sz, 0, NULL, DI_NORMAL);
        g.ReleaseHDC(dc);
        COLORREF c = RGB(0x8A, 0x94, 0xA6);
        if (state == 0) c = RGB(0x10, 0x98, 0x6A);
        else if (state == 1) c = RGB(0xE0, 0x53, 0x3C);
        else if (state == 2) c = RGB(0xD9, 0x9A, 0x2B);
        REAL bs = (REAL)sz;
        REAL cx = bs - bs * 0.24f, cy = bs - bs * 0.24f;
        REAL rDot = bs * 0.21f, rRing = bs * 0.30f;
        SolidBrush ring(Color(255, 255, 255, 255));
        g.FillEllipse(&ring, cx - rRing, cy - rRing, rRing * 2, rRing * 2);
        SolidBrush dot(Color(255, GetRValue(c), GetGValue(c), GetBValue(c)));
        g.FillEllipse(&dot, cx - rDot, cy - rDot, rDot * 2, rDot * 2);
    }
    bmp.GetHICON(&out);
    return out;
}

static HICON MakeBatteryTrayIcon(const std::wstring& text, COLORREF bg)
{
    int sz = GetSystemMetrics(SM_CXSMICON);
    if (sz < 16) sz = 16;
    HICON out = NULL;
    Bitmap bmp(sz, sz, PixelFormat32bppARGB);
    {
        Graphics g(&bmp);
        g.Clear(Color(0, 0, 0, 0));
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        REAL s = (REAL)sz;
        REAL d = s * 0.44f;
        RectF rf(0, 0, s - 1, s - 1);
        GraphicsPath path;
        path.AddArc(rf.X, rf.Y, d, d, 180, 90);
        path.AddArc(rf.X + rf.Width - d, rf.Y, d, d, 270, 90);
        path.AddArc(rf.X + rf.Width - d, rf.Y + rf.Height - d, d, d, 0, 90);
        path.AddArc(rf.X, rf.Y + rf.Height - d, d, d, 90, 90);
        path.CloseFigure();
        SolidBrush fill(Color(255, GetRValue(bg), GetGValue(bg), GetBValue(bg)));
        g.FillPath(&fill, &path);

        FontFamily ffBahn(L"Bahnschrift");
        FontFamily ffSegoe(L"Segoe UI");
        const FontFamily* ff = (ffBahn.GetLastStatus() == Ok) ? &ffBahn : &ffSegoe;
        REAL fs = text.size() >= 3 ? s * 0.53f : (text.size() == 2 ? s * 0.66f : s * 0.76f);
        Font font(ff, fs, FontStyleBold, UnitPixel);
        SolidBrush tb(Color(255, 255, 255, 255));
        StringFormat* fmt = StringFormat::GenericTypographic()->Clone();
        if (fmt)
        {
            fmt->SetAlignment(StringAlignmentCenter);
            fmt->SetLineAlignment(StringAlignmentCenter);
            fmt->SetFormatFlags(fmt->GetFormatFlags() | StringFormatFlagsNoWrap);
            g.DrawString(text.c_str(), -1, &font, PointF(s * 0.5f, s * 0.5f - s * 0.01f), fmt, &tb);
            delete fmt;
        }
    }
    bmp.GetHICON(&out);
    return out;
}

static void TrayUpdateBattery()
{
    if (!g_pref.ShowBatteryTray)
    {
        if (g_battAdded)
        {
            Shell_NotifyIconW(NIM_DELETE, &g_nidBatt);
            g_battAdded = false;
        }
        return;
    }

    LONG st = InterlockedCompareExchange(&g_online, 0, 0);
    LONG rv = InterlockedCompareExchange(&g_receiver, 0, 0);
    LONG pct = InterlockedCompareExchange(&g_batteryPct, 0, 0);
    LONG bst = InterlockedCompareExchange(&g_batteryStatus, 0, 0);
    LONG bq = InterlockedCompareExchange(&g_batteryQuerying, 0, 0);

    std::wstring text = L"--";
    COLORREF bg = RGB(0x6E, 0x77, 0x85);
    std::wstring tip = L"MCHOSE V9 PRO 电量：暂无数据";
    if (rv == ST_OFFLINE)
    {
        text = L"?";
        tip = L"MCHOSE 接收器未检测到";
    }
    else if (g_pause)
    {
        tip = L"MCHOSE 自动切换已暂停 · 电量 --";
    }
    else if (bq)
    {
        tip = L"MCHOSE V9 PRO 电量：查询中…";
    }
    else if (st == ST_ONLINE && pct >= 0)
    {
        text = Fmt(L"%d", (int)pct);
        if (pct <= 20) bg = RGB(0xD1, 0x34, 0x38);
        else if (pct <= 40) bg = RGB(0xC9, 0x7A, 0x16);
        else bg = RGB(0x10, 0x80, 0x5A);
        const wchar_t* sn = BatteryStatusName((int)bst);
        tip = Fmt(L"MCHOSE V9 PRO 电量：%d%%", (int)pct);
        if (sn[0]) tip += std::wstring(L" · ") + sn;
    }
    else if (st == ST_OFFLINE)
    {
        tip = L"MCHOSE 耳机未连接 · 电量 --";
    }

    if (!g_battAdded)
    {
        memset(&g_nidBatt, 0, sizeof(g_nidBatt));
        g_nidBatt.cbSize = sizeof(g_nidBatt);
        g_nidBatt.hWnd = g_hWnd;
        g_nidBatt.uID = 2;
        g_nidBatt.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        g_nidBatt.uCallbackMessage = WM_TRAYICON;
        wcsncpy(g_nidBatt.szTip, tip.c_str(), 127);
        g_nidBatt.szTip[127] = 0;
    }

    std::wstring key = text + Fmt(L"|%06X", (unsigned)bg);
    if (key != g_battIconKey || !g_battIcon)
    {
        HICON ni = MakeBatteryTrayIcon(text, bg);
        if (ni)
        {
            HICON old = g_battIcon;
            g_battIcon = ni;
            g_battIconKey = key;
            if (old) DestroyIcon(old);
        }
    }
    g_nidBatt.hIcon = g_battIcon ? g_battIcon : g_icon;
    wcsncpy(g_nidBatt.szTip, tip.c_str(), 127);
    g_nidBatt.szTip[127] = 0;
    g_nidBatt.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    if (!g_battAdded)
    {
        Shell_NotifyIconW(NIM_ADD, &g_nidBatt);
        g_battAdded = true;
    }
    else Shell_NotifyIconW(NIM_MODIFY, &g_nidBatt);
}

static void MaybeLowBatteryNotify()
{
    LONG st = InterlockedCompareExchange(&g_online, 0, 0);
    LONG pct = InterlockedCompareExchange(&g_batteryPct, 0, 0);
    LONG bst = InterlockedCompareExchange(&g_batteryStatus, 0, 0);
    if (!g_pref.LowBatteryNotify || g_pause || st != ST_ONLINE || pct < 0 || bst == 3 || bst == 4 || bst == 26)
    {
        if (bst == 3 || bst == 4 || pct > 25) g_lowNotified = 0;
        return;
    }
    if (pct > 25) { g_lowNotified = 0; return; }
    if (pct <= 10 && g_lowNotified < 2)
    {
        g_lowNotified = 2;
        TrayBalloon(L"耳机电量低", Fmt(L"MCHOSE V9 PRO 电量仅剩 %d%%，请尽快充电。", (int)pct));
    }
    else if (pct <= 20 && g_lowNotified < 1)
    {
        g_lowNotified = 1;
        TrayBalloon(L"耳机电量偏低", Fmt(L"MCHOSE V9 PRO 电量剩余 %d%%，注意及时充电。", (int)pct));
    }
}

static void TrayAdd(HWND hwnd)
{
    memset(&g_nid, 0, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = g_trayIcon ? g_trayIcon : g_icon;
    wcscpy(g_nid.szTip, L"MCHOSE 耳机自动切换");
    Shell_NotifyIconW(NIM_ADD, &g_nid);
    g_battAdded = false;   // 任务栏重建后第二个电量图标也要重新加
}

static void TrayUpdateTip()
{
    LONG st = InterlockedCompareExchange(&g_online, 0, 0);
    LONG rv = InterlockedCompareExchange(&g_receiver, 0, 0);
    std::wstring s;
    int state = 3;
    if (g_pause) { s = L"MCHOSE 自动切换 · 已暂停"; state = 2; }
    else if (rv == ST_OFFLINE) { s = L"MCHOSE 接收器：未检测到"; state = 3; }
    else if (rv == ST_UNKNOWN) { s = L"MCHOSE 接收器：检测中"; state = 3; }
    else if (st == ST_ONLINE) { s = L"MCHOSE 耳机：已连接"; state = 0; }
    else if (st == ST_OFFLINE) { s = L"MCHOSE 耳机：已断开"; state = 1; }
    else { s = L"MCHOSE 耳机：检测中"; state = 3; }
    LONG bpct = InterlockedCompareExchange(&g_batteryPct, 0, 0);
    if (!g_pause && st == ST_ONLINE && bpct >= 0)
    {
        s += Fmt(L" · 电量 %d%%", (int)bpct);
        const wchar_t* sn = BatteryStatusName((int)InterlockedCompareExchange(&g_batteryStatus, 0, 0));
        if (sn[0]) s += std::wstring(L" · ") + sn;
    }
    wcsncpy(g_nid.szTip, s.c_str(), 127);
    g_nid.szTip[127] = 0;
    g_nid.uFlags = NIF_TIP;
    if (state != g_trayDotState && g_icon)
    {
        HICON ni = MakeTrayIcon(state);
        if (ni)
        {
            HICON old = g_trayIcon;
            g_trayIcon = ni;
            g_nid.hIcon = ni;
            g_nid.uFlags |= NIF_ICON;
            if (old) DestroyIcon(old);
            g_trayDotState = state;
        }
    }
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    TrayUpdateBattery();
    MaybeLowBatteryNotify();
}

// ---------------- 诊断包导出（日志 + 脱敏配置 + 系统/音频诊断） ----------------
static std::string DiagUtf8(const std::wstring& s)
{
    if (s.empty()) return std::string();
    int len = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0, NULL, NULL);
    if (len <= 0) return std::string();
    std::string out(len, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], len, NULL, NULL);
    return out;
}

static void DiagWriteFile(const std::wstring& path, const std::wstring& text, bool bom)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD w = 0;
    if (bom)
    {
        BYTE b[3] = { 0xEF, 0xBB, 0xBF };
        WriteFile(h, b, 3, &w, NULL);
    }
    std::string u8 = DiagUtf8(text);
    if (!u8.empty()) WriteFile(h, u8.data(), (DWORD)u8.size(), &w, NULL);
    CloseHandle(h);
}

static void DiagCopyFile(const std::wstring& src, const std::wstring& dst)
{
    if (GetFileAttributesW(src.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    CopyFileW(src.c_str(), dst.c_str(), FALSE);
}

static void DiagReplaceAll(std::wstring& s, const std::wstring& from, const std::wstring& to)
{
    if (from.empty()) return;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::wstring::npos)
    {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
}

static std::wstring DiagRedact(const std::wstring& s)
{
    if (s.empty()) return s;
    std::wstring out = s;
    if (!g_pref.PhoneAudioDeviceName.empty()) DiagReplaceAll(out, g_pref.PhoneAudioDeviceName, L"<已脱敏>");
    if (!g_pref.PhoneAudioDeviceId.empty()) DiagReplaceAll(out, g_pref.PhoneAudioDeviceId, L"<已脱敏>");
    return out;
}

static void DiagCopyLogRedacted(const std::wstring& src, const std::wstring& dst)
{
    if (GetFileAttributesW(src.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    HANDLE h = CreateFileW(src.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string data;
    char buf[8192];
    DWORD got = 0;
    while (ReadFile(h, buf, sizeof(buf), &got, NULL) && got > 0)
    {
        data.append(buf, got);
        if (data.size() > 2 * 1024 * 1024) break;
    }
    CloseHandle(h);
    if (data.size() >= 3 && (BYTE)data[0] == 0xEF && (BYTE)data[1] == 0xBB && (BYTE)data[2] == 0xBF)
        data.erase(0, 3);
    std::wstring w;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, data.data(), (int)data.size(), NULL, 0);
    if (wlen > 0)
    {
        w.resize((size_t)wlen);
        MultiByteToWideChar(CP_UTF8, 0, data.data(), (int)data.size(), &w[0], wlen);
    }
    w = DiagRedact(w);
    DiagWriteFile(dst, w, false);
}

static std::wstring RegReadStr(HKEY root, const wchar_t* sub, const wchar_t* name)
{
    wchar_t buf[512];
    DWORD sz = sizeof(buf);
    if (RegGetValueW(root, sub, name, RRF_RT_REG_SZ, NULL, buf, &sz) != ERROR_SUCCESS) return L"";
    return std::wstring(buf);
}

static void DiagDeleteDir(const std::wstring& dir)
{
    std::wstring pat = dir + L"\\*";
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            std::wstring p = dir + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                DiagDeleteDir(p);
                RemoveDirectoryW(p.c_str());
            }
            else
            {
                SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(p.c_str());
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir.c_str());
}

static std::wstring ExportDiagnostics(HWND hwnd)
{
    (void)hwnd;
    SYSTEMTIME st;
    GetLocalTime(&st);
    std::wstring stamp = Fmt(L"%04d%02d%02d-%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    wchar_t tmpBase[MAX_PATH];
    DWORD tn = GetTempPathW(MAX_PATH, tmpBase);
    std::wstring tmpBaseS = (tn > 0 && tn < MAX_PATH) ? tmpBase : L".";
    if (tmpBaseS.empty() || tmpBaseS[tmpBaseS.size() - 1] != L'\\') tmpBaseS += L"\\";
    std::wstring dir = tmpBaseS + L"MCHOSE-Diag-" + stamp;
    if (!CreateDirectoryW(dir.c_str(), NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
    {
        MessageBoxW(hwnd, L"创建临时目录失败，无法导出诊断包。", L"导出诊断包", MB_OK | MB_ICONWARNING);
        return L"";
    }

    DiagCopyLogRedacted(g_pref.LogPath, dir + L"\\app.log");
    DiagCopyLogRedacted(g_pref.LogPath + L".1", dir + L"\\app.log.1");

    // 脱敏配置：手机设备 ID / 名称不导出
    {
        std::wstring cfg =
            L"# MCHOSE-AutoSwitch 配置（敏感字段已脱敏）\r\n[cfg]\r\n"
            + std::wstring(L"OfflineId=") + g_pref.OfflineId + L"\r\n"
            + L"OfflineName=" + g_pref.OfflineName + L"\r\n"
            + L"OnlineId=" + g_pref.OnlineId + L"\r\n"
            + Fmt(L"PollMs=%d\r\n", g_pref.PollMs)
            + Fmt(L"PauseMonitor=%d\r\n", g_pref.Pause ? 1 : 0)
            + Fmt(L"BatteryPollMin=%d\r\n", g_pref.BatteryPollMin)
            + Fmt(L"ShowBatteryTray=%d\r\n", g_pref.ShowBatteryTray ? 1 : 0)
            + Fmt(L"LowBatteryNotify=%d\r\n", g_pref.LowBatteryNotify ? 1 : 0)
            + Fmt(L"PhoneAudioAuto=%d\r\n", g_pref.PhoneAudioAuto ? 1 : 0)
            + L"PhoneAudioDeviceId=<已脱敏>\r\n"
            + L"PhoneAudioDeviceName=<已脱敏>\r\n"
            + Fmt(L"PhoneAudioDisconnectOffline=%d\r\n", g_pref.PhoneAudioDisconnectOffline ? 1 : 0)
            + Fmt(L"PhoneAudioReconnectOnce=%d\r\n", g_pref.PhoneAudioReconnectOnce ? 1 : 0)
            + L"SpeakerRestoreId=" + g_pref.SpeakerRestoreId + L"\r\n"
            + L"SpeakerRestoreName=" + g_pref.SpeakerRestoreName + L"\r\n"
            + L"MicRestoreId=" + g_pref.MicRestoreId + L"\r\n"
            + L"MicRestoreName=" + g_pref.MicRestoreName + L"\r\n"
            + Fmt(L"MicAutoSwitch=%d\r\n", g_pref.MicAutoSwitch ? 1 : 0)
            + Fmt(L"AutoUpdateCheck=%d\r\n", g_pref.AutoUpdateCheck ? 1 : 0)
            + L"LastUpdateCheck=" + g_pref.LastUpdateCheck + L"\r\n"
            + Fmt(L"UiDark=%d\r\n", g_pref.UiDark ? 1 : 0);
        DiagWriteFile(dir + L"\\settings-redacted.ini", cfg, true);
    }

    // 系统信息
    {
        const wchar_t* k = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
        std::wstring os = RegReadStr(HKEY_LOCAL_MACHINE, k, L"ProductName");
        std::wstring dv = RegReadStr(HKEY_LOCAL_MACHINE, k, L"DisplayVersion");
        std::wstring bld = RegReadStr(HKEY_LOCAL_MACHINE, k, L"CurrentBuildNumber");
        std::wstring ubr = RegReadStr(HKEY_LOCAL_MACHINE, k, L"UBR");
        if (os.empty()) os = L"Windows";
        std::wstring sys = L"MCHOSE-AutoSwitch 诊断信息\r\n"
            + Fmt(L"导出时间: %04d-%02d-%02d %02d:%02d:%02d\r\n", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond)
            + L"程序版本: " + APP_VERSION + L" (C++ Win32 版)\r\n"
            + L"系统: " + os + (dv.empty() ? L"" : L" " + dv) + (bld.empty() ? L"" : L" (Build " + bld + (ubr.empty() ? L"" : L"." + ubr) + L")") + L"\r\n"
            + Fmt(L"64位系统: %s / 64位进程: %s\r\n", sizeof(void*) == 8 ? L"是" : L"否", sizeof(void*) == 8 ? L"是" : L"否");
        DiagWriteFile(dir + L"\\system.txt", sys, true);
    }

    // 音频与运行状态
    {
        std::wstring defOut = AudioGetDefaultId();
        std::wstring defCap = AudioGetDefaultCaptureId();
        std::wstring s;
        s += L"== 默认设备 ==\r\n";
        s += L"默认播放: " + DiagRedact(NameOf(defOut)) + L"\r\n  端点ID: " + defOut + L"\r\n";
        s += L"默认录音: " + DiagRedact(NameOfCapture(defCap)) + L"\r\n  端点ID: " + defCap + L"\r\n";
        s += Fmt(L"默认播放是 MCHOSE 耳机: %s\r\n", IsHeadset(defOut) ? L"是" : L"否");
        s += Fmt(L"默认录音是 MCHOSE 2.4G 麦克风: %s\r\n", IsHeadsetMic(defCap) ? L"是" : L"否");
        s += Fmt(L"默认录音是任一 MCHOSE 录音端点: %s\r\n", IsAnyMchoseCapture(defCap) ? L"是" : L"否");
        std::wstring hsOut = FindHeadsetId();
        std::wstring hsMic = FindHeadsetMicId();
        s += L"自动识别耳机输出端点: " + (hsOut.empty() ? std::wstring(L"(未找到)") : DiagRedact(NameOf(hsOut)) + L"  " + hsOut) + L"\r\n";
        s += L"自动识别耳机麦克风端点: " + (hsMic.empty() ? std::wstring(L"(未找到)") : DiagRedact(NameOfCapture(hsMic)) + L"  " + hsMic) + L"\r\n";
        if (!defCap.empty())
        {
            bool mu = false;
            float vol = 1.0f;
            if (AudioGetMicState(defCap, &mu, &vol))
            {
                s += Fmt(L"默认录音静音状态: %s\r\n", mu ? L"已静音" : L"已开启");
                s += Fmt(L"默认录音音量: %d%%\r\n", (int)lround(vol * 100.0));
            }
            else s += L"默认录音静音/音量: 读取失败\r\n";
        }
        s += L"\r\n== 枚举到的播放端点 ==\r\n";
        std::vector<Endpoint> eps = ListRender();
        for (size_t i = 0; i < eps.size(); i++)
            s += (eps[i].Active ? L"[活动] " : L"[停用] ") + DiagRedact(eps[i].Name) + L"  " + eps[i].Id + L"\r\n";
        s += L"\r\n== 枚举到的录音端点 ==\r\n";
        eps = ListCapture();
        for (size_t i = 0; i < eps.size(); i++)
            s += (eps[i].Active ? L"[活动] " : L"[停用] ") + DiagRedact(eps[i].Name) + L"  " + eps[i].Id + L"\r\n";
        s += L"\r\n== 运行状态 ==\r\n";
        LONG on = InterlockedCompareExchange(&g_online, 0, 0);
        LONG rv = InterlockedCompareExchange(&g_receiver, 0, 0);
        LONG pct = InterlockedCompareExchange(&g_batteryPct, 0, 0);
        LONG bst = InterlockedCompareExchange(&g_batteryStatus, 0, 0);
        LONG berr = InterlockedCompareExchange(&g_batteryErr, 0, 0);
        s += L"耳机: " + std::wstring(on == ST_ONLINE ? L"已连接" : (on == ST_OFFLINE ? L"已断开" : L"检测中")) + L"\r\n";
        s += L"接收器: " + std::wstring(rv == ST_ONLINE ? L"已连接" : (rv == ST_OFFLINE ? L"未检测到" : L"检测中")) + L"\r\n";
        s += Fmt(L"监控暂停: %s\r\n", g_pref.Pause ? L"是" : L"否");
        if (pct >= 0) s += Fmt(L"电量: %d%% 状态=%d %s\r\n", (int)pct, (int)bst, BatteryStatusName((int)bst));
        else s += L"电量: 暂无数据\r\n";
        if (berr == BERR_UNSUPPORTED) s += L"电量错误: 当前固件不支持\r\n";
        int pst = PH_OFF;
        std::wstring pdet;
        PhoneGetUiState(&pst, &pdet, NULL);
        s += Fmt(L"手机音频状态: %d %s（设备名称已省略）\r\n", pst, DiagRedact(pdet).c_str());
        s += Fmt(L"麦克风联动: %s / 手机音频自动连接: %s / 耳机关机断开手机音频: %s / 手机首次连接后自动重连: %s / 手机蓝牙检测自动连接: 随自动连接启用 / 自动更新检查: %s\r\n",
            g_pref.MicAutoSwitch ? L"开" : L"关", g_pref.PhoneAudioAuto ? L"开" : L"关",
            g_pref.PhoneAudioDisconnectOffline ? L"开" : L"关", g_pref.PhoneAudioReconnectOnce ? L"开" : L"关",
            g_pref.AutoUpdateCheck ? L"开" : L"关");
        s += Fmt(L"检测间隔: %d ms / 电量间隔: %d 分钟\r\n", g_pref.PollMs, g_pref.BatteryPollMin);
        DiagWriteFile(dir + L"\\audio.txt", s, true);
    }

    // 输出到桌面（不可用则数据目录）
    std::wstring desktop;
    wchar_t desk[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, SHGFP_TYPE_CURRENT, desk)))
        desktop = desk;
    if (desktop.empty() || GetFileAttributesW(desktop.c_str()) == INVALID_FILE_ATTRIBUTES) desktop = g_pref.Dir;
    if (desktop.empty() || desktop[desktop.size() - 1] != L'\\') desktop += L"\\";
    std::wstring zip = desktop + L"MCHOSE-Diag-" + stamp + L".zip";
    for (int n = 2; GetFileAttributesW(zip.c_str()) != INVALID_FILE_ATTRIBUTES && n < 100; n++)
        zip = desktop + L"MCHOSE-Diag-" + stamp + Fmt(L"-%d", n) + L".zip";

    // 用系统自带 tar.exe（bsdtar）打包，失败则保留文件夹
    std::wstring tarCmd = L"tar.exe -a -c -f \"" + zip + L"\" -C \"" + dir + L"\"";
    const wchar_t* names[] = { L"app.log", L"app.log.1", L"settings-redacted.ini", L"system.txt", L"audio.txt" };
    for (int i = 0; i < 5; i++)
    {
        std::wstring fp = dir + L"\\" + names[i];
        if (GetFileAttributesW(fp.c_str()) != INVALID_FILE_ATTRIBUTES)
            tarCmd += std::wstring(L" \"") + names[i] + L"\"";
    }
    bool zipped = false;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    std::vector<wchar_t> cmdBuf(tarCmd.begin(), tarCmd.end());
    cmdBuf.push_back(0);
    if (CreateProcessW(NULL, &cmdBuf[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
    {
        DWORD wr = WaitForSingleObject(pi.hProcess, 30000);
        DWORD code = 1;
        if (wr == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
        else TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        if (wr == WAIT_OBJECT_0 && code == 0 && GetFileAttributesW(zip.c_str()) != INVALID_FILE_ATTRIBUTES)
            zipped = true;
    }
    if (zipped)
    {
        DiagDeleteDir(dir);
        Log(L"诊断包已导出：" + zip);
        return zip;
    }
    Log(L"诊断包已导出为文件夹（tar 打包失败）：" + dir);
    return dir;
}

// ---------------- 检查更新（GitHub Release + SHA-256 校验 + 下载替换） ----------------
struct UpdateResult
{
    int kind;              // 0 已是最新 / 1 有新版 / 2 失败
    bool silent;
    std::wstring tag;
    std::wstring err;
    std::wstring exeUrl;
    std::wstring shaUrl;
    std::wstring uiExeUrl;
    std::wstring uiShaUrl;
};

static volatile LONG g_updateChecking = 0;
static volatile LONG g_updateDownloading = 0;

struct UpdateDownloadJob
{
    std::wstring tag;
    std::wstring exeUrl;
    std::wstring shaUrl;
    std::wstring uiExeUrl;
    std::wstring uiShaUrl;
    bool restartUi;
};

struct UpdateDownloadResult
{
    bool ok;
    std::wstring err;
    std::wstring tempDir;
    std::wstring newFile;
    std::wstring newFileUi;
    bool restartUi;
};

static std::wstring Utf8ToWide(const std::string& s)
{
    if (s.empty()) return std::wstring();
    int wlen = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
    if (wlen <= 0) return std::wstring();
    std::wstring w((size_t)wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], wlen);
    return w;
}

static bool JsonParseString(const std::string& s, size_t quoteIdx, std::string& out)
{
    if (quoteIdx >= s.size() || s[quoteIdx] != '"') return false;
    out.clear();
    for (size_t i = quoteIdx + 1; i < s.size(); i++)
    {
        char c = s[i];
        if (c == '"') return true;
        if (c == '\\' && i + 1 < s.size())
        {
            char n = s[++i];
            if (n == 'n') out.push_back('\n');
            else if (n == 'r') out.push_back('\r');
            else if (n == 't') out.push_back('\t');
            else if (n == 'u') i += 4;   // 资产名/URL 均为 ASCII，跳过 \uXXXX
            else out.push_back(n);       // \" \\ \/
        }
        else out.push_back(c);
    }
    return false;
}

static bool JsonValueAfterKey(const std::string& s, size_t keyPos, const char* key, std::string& out)
{
    size_t c = s.find(':', keyPos + strlen(key));
    if (c == std::string::npos) return false;
    size_t q = s.find('"', c + 1);
    if (q == std::string::npos) return false;
    return JsonParseString(s, q, out);
}

// 解析 GitHub Release JSON：tag 与 assets 里各文件的 browser_download_url
static void ParseReleaseJson(const std::string& body, std::wstring& tag,
    std::wstring& cppExeUrl, std::wstring& cppShaUrl,
    std::wstring& uiExeUrl, std::wstring& uiShaUrl)
{
    size_t p = body.find("\"tag_name\"");
    if (p != std::string::npos)
    {
        std::string tg;
        if (JsonValueAfterKey(body, p, "\"tag_name\"", tg)) tag = Utf8ToWide(tg);
    }
    size_t pos = 0;
    while (true)
    {
        size_t pu = body.find("\"browser_download_url\"", pos);
        if (pu == std::string::npos) break;
        pos = pu + 22;
        size_t pn = body.rfind("\"name\"", pu);
        if (pn == std::string::npos) continue;
        std::string nm, url;
        if (!JsonValueAfterKey(body, pn, "\"name\"", nm)) continue;
        if (!JsonValueAfterKey(body, pu, "\"browser_download_url\"", url)) continue;
        if (nm == "MCHOSE-AutoSwitch-Cpp.exe") cppExeUrl = Utf8ToWide(url);
        else if (nm == "MCHOSE-AutoSwitch-Cpp.exe.sha256") cppShaUrl = Utf8ToWide(url);
        else if (nm == "MCHOSE-AutoSwitch-UI.exe") uiExeUrl = Utf8ToWide(url);
        else if (nm == "MCHOSE-AutoSwitch-UI.exe.sha256") uiShaUrl = Utf8ToWide(url);
    }
}

static bool HttpGetUrl(const std::wstring& url, size_t maxBytes, std::string& out, std::wstring& err)
{
    std::wstring cur = url;
    std::wstring ua = std::wstring(L"MCHOSE-AutoSwitch/") + APP_VERSION;
    for (int hop = 0; hop < 6; hop++)
    {
        URL_COMPONENTS uc;
        memset(&uc, 0, sizeof(uc));
        uc.dwStructSize = sizeof(uc);
        wchar_t hostBuf[256] = { 0 }, pathBuf[4096] = { 0 }, extraBuf[2048] = { 0 };
        uc.lpszHostName = hostBuf; uc.dwHostNameLength = 255;
        uc.lpszUrlPath = pathBuf; uc.dwUrlPathLength = 4095;
        uc.lpszExtraInfo = extraBuf; uc.dwExtraInfoLength = 2047;
        if (!WinHttpCrackUrl(cur.c_str(), (DWORD)cur.size(), 0, &uc))
        {
            err = Fmt(L"更新地址无效 (%lu)", GetLastError());
            return false;
        }
        bool secure = (uc.nScheme == INTERNET_SCHEME_HTTPS);
        std::wstring host(hostBuf, uc.dwHostNameLength);
        std::wstring reqPath(pathBuf, uc.dwUrlPathLength);
        reqPath.append(extraBuf, uc.dwExtraInfoLength);
        if (reqPath.empty()) reqPath = L"/";

        HINTERNET hs = WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!hs) { err = Fmt(L"WinHttpOpen 失败 (%lu)", GetLastError()); return false; }
        WinHttpSetTimeouts(hs, 8000, 8000, 8000, 15000);
        HINTERNET hc = WinHttpConnect(hs, host.c_str(), uc.nPort, 0);
        if (!hc) { err = Fmt(L"连接失败 (%lu)", GetLastError()); WinHttpCloseHandle(hs); return false; }
        HINTERNET hr = WinHttpOpenRequest(hc, L"GET", reqPath.c_str(), NULL, WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0);
        if (!hr) { err = Fmt(L"创建请求失败 (%lu)", GetLastError()); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs); return false; }
        std::wstring hdr = L"User-Agent: " + ua + L"\r\n";
        WinHttpAddRequestHeaders(hr, hdr.c_str(), (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
        BOOL ok = WinHttpSendRequest(hr, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
            && WinHttpReceiveResponse(hr, NULL);
        if (!ok)
        {
            err = Fmt(L"网络请求失败 (%lu)", GetLastError());
            WinHttpCloseHandle(hr); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs);
            return false;
        }
        DWORD status = 0, sl = sizeof(status);
        WinHttpQueryHeaders(hr, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &sl, WINHTTP_NO_HEADER_INDEX);
        if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308)
        {
            wchar_t loc[2048] = { 0 };
            DWORD ll = sizeof(loc);
            BOOL lok = WinHttpQueryHeaders(hr, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                loc, &ll, WINHTTP_NO_HEADER_INDEX);
            WinHttpCloseHandle(hr); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs);
            if (!lok) { err = L"重定向缺少 Location"; return false; }
            size_t lsz = ll / sizeof(wchar_t);
            if (lsz > 0 && loc[lsz - 1] == 0) lsz--;
            std::wstring next(loc, lsz);
            if (next.compare(0, 8, L"https://") == 0 || next.compare(0, 7, L"http://") == 0) cur = next;
            else if (!next.empty() && next[0] == L'/')
                cur = std::wstring(secure ? L"https://" : L"http://") + host + next;
            else { err = L"不支持的重定向地址"; return false; }
            continue;
        }
        if (status != 200)
        {
            err = Fmt(L"HTTP %lu", status);
            WinHttpCloseHandle(hr); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs);
            return false;
        }
        out.clear();
        for (;;)
        {
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(hr, &avail) || avail == 0) break;
            if (out.size() + avail > maxBytes)
            {
                err = L"下载文件过大";
                WinHttpCloseHandle(hr); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs);
                return false;
            }
            std::string chunk(avail, 0);
            DWORD got = 0;
            if (!WinHttpReadData(hr, &chunk[0], avail, &got) || got == 0) break;
            out.append(chunk.data(), got);
        }
        WinHttpCloseHandle(hr); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs);
        return true;
    }
    err = L"重定向次数过多";
    return false;
}

static std::string ExtractShaHex(const std::string& text)
{
    std::string hex;
    for (size_t i = 0; i < text.size(); i++)
    {
        char c = text[i];
        bool isHex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (isHex)
        {
            hex.push_back(c);
            if (hex.size() == 64) return hex;
        }
        else if (!hex.empty()) hex.clear();
    }
    return "";
}

static std::string Sha256Hex(const std::string& data)
{
    std::string hex;
    HCRYPTPROV hProv = 0;
    if (!CryptAcquireContextW(&hProv, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return hex;
    HCRYPTHASH hHash = 0;
    if (CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash))
    {
        if (CryptHashData(hHash, (const BYTE*)data.data(), (DWORD)data.size(), 0))
        {
            BYTE hash[32];
            DWORD hl = sizeof(hash);
            if (CryptGetHashParam(hHash, HP_HASHVAL, hash, &hl, 0))
            {
                static const char* hx = "0123456789abcdef";
                for (DWORD i = 0; i < hl; i++)
                {
                    hex.push_back(hx[(hash[i] >> 4) & 0xF]);
                    hex.push_back(hx[hash[i] & 0xF]);
                }
            }
        }
        CryptDestroyHash(hHash);
    }
    CryptReleaseContext(hProv, 0);
    return hex;
}

static bool WriteBinaryFile(const std::wstring& path, const std::string& data)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD w = 0;
    BOOL ok = data.empty() ? TRUE : WriteFile(h, data.data(), (DWORD)data.size(), &w, NULL);
    CloseHandle(h);
    return ok && w == data.size();
}

static void ParseVer(const std::wstring& s, int v[3])
{
    v[0] = v[1] = v[2] = 0;
    int idx = 0;
    for (size_t i = 0; i < s.size() && idx < 3; )
    {
        if (s[i] >= L'0' && s[i] <= L'9')
        {
            int n = 0;
            while (i < s.size() && s[i] >= L'0' && s[i] <= L'9') { n = n * 10 + (int)(s[i] - L'0'); i++; }
            v[idx++] = n;
        }
        else i++;
    }
}

static bool IsNewerVersion(const std::wstring& remote, const std::wstring& cur)
{
    int r[3], c[3];
    ParseVer(remote, r);
    ParseVer(cur, c);
    for (int i = 0; i < 3; i++)
        if (r[i] != c[i]) return r[i] > c[i];
    return false;
}

static DWORD WINAPI UpdateCheckThread(LPVOID param)
{
    bool silent = param != NULL;
    std::wstring tag, err, exeUrl, shaUrl, uiExeUrl, uiShaUrl;
    std::string body;
    if (!HttpGetUrl(L"https://api.github.com/repos/yss161/MCHOSE-AutoSwitch/releases/latest", 500000, body, err))
    {
        // err 已填充
    }
    else
    {
        ParseReleaseJson(body, tag, exeUrl, shaUrl, uiExeUrl, uiShaUrl);
        if (tag.empty()) err = L"返回内容无法解析";
    }

    UpdateResult* res = new UpdateResult();
    res->silent = silent;
    res->exeUrl = exeUrl;
    res->shaUrl = shaUrl;
    res->uiExeUrl = uiExeUrl;
    res->uiShaUrl = uiShaUrl;
    if (!err.empty()) { res->kind = 2; res->err = err; }
    else
    {
        res->tag = tag;
        res->kind = IsNewerVersion(tag, APP_VERSION) ? 1 : 0;
    }
    if (g_hWnd)
    {
        if (!PostMessageW(g_hWnd, WM_APP_UPDATE, 0, (LPARAM)res))
        {
            delete res;
            InterlockedExchange(&g_updateChecking, 0);
        }
    }
    else
    {
        delete res;
        InterlockedExchange(&g_updateChecking, 0);
    }
    return 0;
}

static void StartUpdateCheck(bool silent)
{
    if (InterlockedExchange(&g_updateChecking, 1) != 0)
    {
        if (!silent) Log(L"更新检查正在进行中");
        return;
    }
    Log(silent ? L"自动检查更新（每日一次）" : L"检查更新");
    HANDLE th = CreateThread(NULL, 0, UpdateCheckThread, (LPVOID)(INT_PTR)(silent ? 1 : 0), 0, NULL);
    if (th) CloseHandle(th);
    else InterlockedExchange(&g_updateChecking, 0);
}

static std::wstring PsQuote(const std::wstring& s)
{
    std::wstring out = L"'";
    for (size_t i = 0; i < s.size(); i++)
    {
        if (s[i] == L'\'') out += L"''";
        else out.push_back(s[i]);
    }
    out += L"'";
    return out;
}

static bool StartUpdateHelperAndExit(const std::wstring& tempDir, const std::wstring& newFile,
    const std::wstring& newFileUi, bool restartUi)
{
    std::vector<wchar_t> targetBuf(32768, 0);
    DWORD tn = GetModuleFileNameW(NULL, &targetBuf[0], (DWORD)targetBuf.size());
    if (tn == 0) return false;
    std::wstring target(&targetBuf[0], tn);
    size_t slash = target.find_last_of(L"\\/");
    std::wstring dir = (slash == std::wstring::npos) ? L"." : target.substr(0, slash);
    std::wstring uiTarget = dir + L"\\MCHOSE-AutoSwitch-UI.exe";
    std::wstring script = tempDir + L"\\apply-update.ps1";
    std::wstring failMarker = g_pref.Dir + L"\\update-failed.txt";
    DWORD pid = GetCurrentProcessId();

    std::wstring s;
    s += L"$ErrorActionPreference = 'Stop'\r\n";
    s += Fmt(L"$pidToWait = %lu\r\n", pid);
    s += L"$newFile = " + PsQuote(newFile) + L"\r\n";
    s += L"$target = " + PsQuote(target) + L"\r\n";
    s += L"$newUi = " + PsQuote(newFileUi.empty() ? std::wstring(L"") : newFileUi) + L"\r\n";
    s += L"$uiTarget = " + PsQuote(uiTarget) + L"\r\n";
    s += L"$restartUi = " + std::wstring(restartUi ? L"'1'" : L"'0'") + L"\r\n";
    s += L"$backup = \"$target.old\"\r\n";
    s += L"$backupUi = \"$uiTarget.old\"\r\n";
    s += L"$fail = " + PsQuote(failMarker) + L"\r\n";
    s += L"for ($i = 0; $i -lt 120; $i++) {\r\n";
    s += L"  if (-not (Get-Process -Id $pidToWait -ErrorAction SilentlyContinue)) { break }\r\n";
    s += L"  Start-Sleep -Milliseconds 500\r\n";
    s += L"}\r\n";
    s += L"Start-Sleep -Milliseconds 600\r\n";
    s += L"if ($newUi -ne '') {\r\n";
    s += L"  for ($j = 0; $j -lt 20; $j++) {\r\n";
    s += L"    $uiProcs = Get-Process -Name 'MCHOSE-AutoSwitch-UI' -ErrorAction SilentlyContinue\r\n";
    s += L"    if (-not $uiProcs) { break }\r\n";
    s += L"    $uiProcs | Stop-Process -Force -ErrorAction SilentlyContinue\r\n";
    s += L"    Start-Sleep -Milliseconds 300\r\n";
    s += L"  }\r\n";
    s += L"  Start-Sleep -Milliseconds 200\r\n";
    s += L"}\r\n";
    s += L"$uiExisted = Test-Path -LiteralPath $uiTarget\r\n";
    s += L"$failed = $false\r\n";
    s += L"try {\r\n";
    s += L"  if ($newUi -ne '') {\r\n";
    s += L"    if (Test-Path -LiteralPath $backupUi) { Remove-Item -LiteralPath $backupUi -Force -ErrorAction SilentlyContinue }\r\n";
    s += L"    if (Test-Path -LiteralPath $uiTarget) { Move-Item -LiteralPath $uiTarget -Destination $backupUi -Force }\r\n";
    s += L"    Copy-Item -LiteralPath $newUi -Destination $uiTarget -Force\r\n";
    s += L"  }\r\n";
    s += L"  if (Test-Path -LiteralPath $backup) { Remove-Item -LiteralPath $backup -Force -ErrorAction SilentlyContinue }\r\n";
    s += L"  Move-Item -LiteralPath $target -Destination $backup -Force\r\n";
    s += L"  try {\r\n";
    s += L"    Copy-Item -LiteralPath $newFile -Destination $target -Force\r\n";
    s += L"  } catch {\r\n";
    s += L"    if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Force -ErrorAction SilentlyContinue }\r\n";
    s += L"    if (Test-Path -LiteralPath $backup) { Move-Item -LiteralPath $backup -Destination $target -Force }\r\n";
    s += L"    throw\r\n";
    s += L"  }\r\n";
    s += L"  Start-Process -FilePath $target -WorkingDirectory (Split-Path -Parent $target)\r\n";
    s += L"  Start-Sleep -Milliseconds 700\r\n";
    s += L"  if ($restartUi -eq '1' -and (Test-Path -LiteralPath $uiTarget)) { Start-Process -FilePath $uiTarget -WorkingDirectory (Split-Path -Parent $uiTarget) }\r\n";
    s += L"  Start-Sleep -Milliseconds 1200\r\n";
    s += L"} catch {\r\n";
    s += L"  $failed = $true\r\n";
    s += L"  $err = $_.Exception.Message\r\n";
    s += L"  try {\r\n";
    s += L"    if ($newUi -ne '') {\r\n";
    s += L"      if (Test-Path -LiteralPath $backupUi) {\r\n";
    s += L"        if (Test-Path -LiteralPath $uiTarget) { Remove-Item -LiteralPath $uiTarget -Force -ErrorAction SilentlyContinue }\r\n";
    s += L"        Move-Item -LiteralPath $backupUi -Destination $uiTarget -Force\r\n";
    s += L"      } elseif (-not $uiExisted -and (Test-Path -LiteralPath $uiTarget)) {\r\n";
    s += L"        Remove-Item -LiteralPath $uiTarget -Force -ErrorAction SilentlyContinue\r\n";
    s += L"      }\r\n";
    s += L"    }\r\n";
    s += L"    if (Test-Path -LiteralPath $backup) {\r\n";
    s += L"      if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Force -ErrorAction SilentlyContinue }\r\n";
    s += L"      Move-Item -LiteralPath $backup -Destination $target -Force\r\n";
    s += L"    }\r\n";
    s += L"  } catch {}\r\n";
    s += L"  try { Set-Content -LiteralPath $fail -Value $err -Encoding UTF8 } catch {}\r\n";
    s += L"  if (Test-Path -LiteralPath $target) { Start-Process -FilePath $target -WorkingDirectory (Split-Path -Parent $target) }\r\n";
    s += L"  if ($restartUi -eq '1' -and (Test-Path -LiteralPath $uiTarget)) { Start-Sleep -Milliseconds 600; Start-Process -FilePath $uiTarget -WorkingDirectory (Split-Path -Parent $uiTarget) }\r\n";
    s += L"} finally {\r\n";
    s += L"  if (-not $failed) {\r\n";
    s += L"    Remove-Item -LiteralPath $backup -Force -ErrorAction SilentlyContinue\r\n";
    s += L"    Remove-Item -LiteralPath $backupUi -Force -ErrorAction SilentlyContinue\r\n";
    s += L"    Remove-Item -LiteralPath $newFile -Force -ErrorAction SilentlyContinue\r\n";
    s += L"    if ($newUi -ne '') { Remove-Item -LiteralPath $newUi -Force -ErrorAction SilentlyContinue }\r\n";
    s += L"    $tmpDir = Split-Path -Parent $newFile\r\n";
    s += L"    if ($tmpDir -and $tmpDir -ne (Split-Path -Parent $target)) { Remove-Item -LiteralPath $tmpDir -Recurse -Force -ErrorAction SilentlyContinue }\r\n";
    s += L"  }\r\n";
    s += L"}\r\n";
    s += L"try { Remove-Item -LiteralPath $PSCommandPath -Force -ErrorAction SilentlyContinue } catch {}\r\n";
    DiagWriteFile(script, s, true);

    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + script + L"\"";
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(0);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    if (!CreateProcessW(NULL, &cmdBuf[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
    {
        Log(Fmt(L"启动更新助手失败 (%lu)", GetLastError()));
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    Log(L"更新助手已启动，程序退出以完成替换");
    return true;
}

static DWORD WINAPI UpdateDownloadThread(LPVOID param)
{
    UpdateDownloadJob* job = (UpdateDownloadJob*)param;
    std::wstring tag = job->tag, exeUrl = job->exeUrl, shaUrl = job->shaUrl;
    std::wstring uiExeUrl = job->uiExeUrl, uiShaUrl = job->uiShaUrl;
    bool restartUi = job->restartUi;
    delete job;

    std::wstring err, tempDir, newFile, newFileUi;
    std::string exeData, uiData;
    auto fetchVerified = [&](const std::wstring& url, const std::wstring& shaUrlIn, const wchar_t* label, std::string& data) -> bool
    {
        std::wstring e;
        if (!HttpGetUrl(url, 20u * 1024 * 1024, data, e))
        {
            err = std::wstring(L"下载") + label + L"失败" + (e.empty() ? L"" : (L"：" + e));
            return false;
        }
        std::string shaData;
        if (!HttpGetUrl(shaUrlIn, 1024 * 1024, shaData, e))
        {
            err = std::wstring(L"下载") + label + L"校验文件失败" + (e.empty() ? L"" : (L"：" + e));
            return false;
        }
        std::string expected = ExtractShaHex(shaData);
        if (expected.size() != 64) { err = std::wstring(label) + L"校验文件格式无效"; return false; }
        std::string actual = Sha256Hex(data);
        if (actual.size() != 64) { err = std::wstring(label) + L"SHA-256 计算失败"; return false; }
        for (size_t i = 0; i < expected.size(); i++)
            if (expected[i] >= 'A' && expected[i] <= 'F') expected[i] = (char)(expected[i] - 'A' + 'a');
        if (expected != actual) { err = std::wstring(label) + L"SHA-256 校验不一致，已中止更新"; return false; }
        return true;
    };

    bool wantUi = !uiExeUrl.empty() && !uiShaUrl.empty();
    if (!fetchVerified(exeUrl, shaUrl, L"引擎更新", exeData)) { /* err set */ }
    else if (wantUi && !fetchVerified(uiExeUrl, uiShaUrl, L"界面更新", uiData)) { /* err set */ }

    if (err.empty())
    {
        wchar_t tmpBase[MAX_PATH];
        DWORD tn = GetTempPathW(MAX_PATH, tmpBase);
        std::wstring tmpBaseS = (tn > 0 && tn < MAX_PATH) ? tmpBase : L".";
        if (tmpBaseS.empty() || tmpBaseS[tmpBaseS.size() - 1] != L'\\') tmpBaseS += L"\\";
        tempDir = tmpBaseS + Fmt(L"MCHOSE-Update-%lu", GetCurrentProcessId());
        if (GetFileAttributesW(tempDir.c_str()) != INVALID_FILE_ATTRIBUTES) DiagDeleteDir(tempDir);
        if (!CreateDirectoryW(tempDir.c_str(), NULL))
        {
            err = Fmt(L"创建临时目录失败 (%lu)", GetLastError());
            tempDir.clear();
        }
        else
        {
            std::vector<wchar_t> targetBuf(32768, 0);
            DWORD n = GetModuleFileNameW(NULL, &targetBuf[0], (DWORD)targetBuf.size());
            std::wstring target(&targetBuf[0], n);
            size_t slash = target.find_last_of(L'\\');
            std::wstring baseName = (slash == std::wstring::npos) ? target : target.substr(slash + 1);
            if (baseName.empty()) baseName = L"MCHOSE-AutoSwitch-Cpp.exe";
            newFile = tempDir + L"\\" + baseName;
            if (!WriteBinaryFile(newFile, exeData))
            {
                err = Fmt(L"写入引擎更新文件失败 (%lu)", GetLastError());
                newFile.clear();
            }
            else if (wantUi)
            {
                newFileUi = tempDir + L"\\MCHOSE-AutoSwitch-UI.exe";
                if (!WriteBinaryFile(newFileUi, uiData))
                {
                    err = Fmt(L"写入界面更新文件失败 (%lu)", GetLastError());
                    newFileUi.clear();
                }
            }
        }
    }
    if (!err.empty() && !tempDir.empty())
    {
        DiagDeleteDir(tempDir);
        tempDir.clear();
        newFile.clear();
        newFileUi.clear();
    }

    UpdateDownloadResult* res = new UpdateDownloadResult();
    res->ok = err.empty();
    res->err = err;
    res->tempDir = tempDir;
    res->newFile = newFile;
    res->newFileUi = newFileUi;
    res->restartUi = restartUi;
    if (g_hWnd)
    {
        if (!PostMessageW(g_hWnd, WM_APP_UPDATE_DL, 0, (LPARAM)res))
        {
            delete res;
            InterlockedExchange(&g_updateDownloading, 0);
        }
    }
    else
    {
        delete res;
        InterlockedExchange(&g_updateDownloading, 0);
    }
    return 0;
}

static void StartUpdateDownload(HWND hwnd, const std::wstring& tag, const std::wstring& exeUrl, const std::wstring& shaUrl,
    const std::wstring& uiExeUrl, const std::wstring& uiShaUrl)
{
    if (InterlockedExchange(&g_updateDownloading, 1) != 0)
    {
        MessageBoxW(hwnd, L"更新正在下载中，请稍候。", L"检查更新", MB_OK | MB_ICONINFORMATION);
        return;
    }
    Log(L"开始下载更新 " + tag);
    UpdateDownloadJob* job = new UpdateDownloadJob();
    job->tag = tag;
    job->exeUrl = exeUrl;
    job->shaUrl = shaUrl;
    job->uiExeUrl = uiExeUrl;
    job->uiShaUrl = uiShaUrl;
    job->restartUi = InterlockedCompareExchange(&g_uiPipeConnected, 0, 0) != 0;
    HANDLE th = CreateThread(NULL, 0, UpdateDownloadThread, job, 0, NULL);
    if (th) CloseHandle(th);
    else
    {
        delete job;
        InterlockedExchange(&g_updateDownloading, 0);
        Log(L"自动更新失败: 无法启动下载线程");
        MessageBoxW(hwnd, L"自动更新失败：无法启动下载线程\n\n程序保持当前版本。", L"检查更新", MB_OK | MB_ICONWARNING);
    }
}

static bool ReadUtf8TextFile(const std::wstring& path, std::wstring& out)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    std::string data;
    char buf[4096];
    DWORD got = 0;
    while (ReadFile(h, buf, sizeof(buf), &got, NULL) && got > 0)
    {
        data.append(buf, got);
        if (data.size() > 65536) break;
    }
    CloseHandle(h);
    if (data.size() >= 3 && (BYTE)data[0] == 0xEF && (BYTE)data[1] == 0xBB && (BYTE)data[2] == 0xBF)
        data.erase(0, 3);
    out = Utf8ToWide(data);
    return true;
}

static void TrayBalloon(const std::wstring& title, const std::wstring& text)
{
    NOTIFYICONDATAW n = g_nid;
    n.uFlags = NIF_INFO;
    wcsncpy(n.szInfoTitle, title.c_str(), 63);
    wcsncpy(n.szInfo, text.c_str(), 255);
    n.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

static void ShowMainWindow(HWND hwnd)
{
    ShowWindow(hwnd, SW_SHOW);
    ShowWindow(hwnd, SW_RESTORE);
    SetForegroundWindow(hwnd);
    // 显示后重新定位到日志末尾：窗口一显示控件尺寸才确定，之前滚的位置会失准
    if (g_editLog)
    {
        int len = GetWindowTextLengthW(g_editLog);
        SendMessageW(g_editLog, EM_SETSEL, (WPARAM)len, (LPARAM)len);
        SendMessageW(g_editLog, EM_SCROLLCARET, 0, 0);
        SendMessageW(g_editLog, WM_VSCROLL, SB_BOTTOM, 0);
    }
    MicRefreshState(true);
    MicRepaintCard(hwnd);
}

static void ShowTrayMenu(HWND hwnd)
{
    HMENU m = CreatePopupMenu();
    LONG bpct = InterlockedCompareExchange(&g_batteryPct, 0, 0);
    LONG bq = InterlockedCompareExchange(&g_batteryQuerying, 0, 0);
    std::wstring bstat;
    if (bq) bstat = L"V9 PRO 电量：查询中…";
    else if (bpct >= 0)
    {
        bstat = Fmt(L"V9 PRO 电量：%d%%", (int)bpct);
        const wchar_t* sn = BatteryStatusName((int)InterlockedCompareExchange(&g_batteryStatus, 0, 0));
        if (sn[0]) bstat += std::wstring(L" · ") + sn;
    }
    else bstat = L"V9 PRO 电量：暂无数据";
    AppendMenuW(m, MF_STRING | MF_DISABLED | MF_GRAYED, 0, bstat.c_str());
    AppendMenuW(m, MF_STRING, 1006, L"立即获取电量");
    AppendMenuW(m, MF_STRING | (g_pref.ShowBatteryTray ? MF_CHECKED : 0), 1007, L"托盘显示电量图标");
    AppendMenuW(m, MF_STRING | (g_pref.LowBatteryNotify ? MF_CHECKED : 0), 1008, L"低电量提醒（20%/10%）");

    {
        int pst = PH_OFF;
        std::wstring pdetail, pdev;
        PhoneGetUiState(&pst, &pdetail, &pdev);
        bool pconn = (pst == PH_CONNECTED || pst == PH_CONNECTING);
        std::wstring ptext = pconn ? L"断开手机音频" : L"连接手机音频";
        if (!g_pref.PhoneAudioDeviceName.empty()) ptext += L"（" + g_pref.PhoneAudioDeviceName + L"）";
        bool pen = PhoneSupported() && !g_pref.PhoneAudioDeviceId.empty() &&
            (pconn || (InterlockedCompareExchange(&g_online, 0, 0) == ST_ONLINE && !g_pause));
        AppendMenuW(m, MF_STRING | (pen ? 0 : (MF_DISABLED | MF_GRAYED)), 1009, ptext.c_str());
    }

    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, 1001, L"打开主界面");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (g_pause ? MF_CHECKED : 0), 1002, L"暂停监控");
    AppendMenuW(m, MF_STRING | (GetAutoStart() ? MF_CHECKED : 0), 1003, L"开机自动启动");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, 1005, L"检查更新");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, 1004, L"退出");

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(m);
}

static void SaveSettingsFromUI(HWND hwnd)
{
    int sel = (int)SendMessageW(g_cmbOffline, CB_GETCURSEL, 0, 0);
    if (sel >= 0 && sel < (int)g_eps.size())
    {
        g_pref.OfflineId = g_eps[sel].Id;
        g_pref.OfflineName = g_eps[sel].Name;
    }
    int selOn = (int)SendMessageW(g_cmbOnline, CB_GETCURSEL, 0, 0);
    if (selOn <= 0) g_pref.OnlineId = L"";
    else if (selOn - 1 < (int)g_eps.size()) g_pref.OnlineId = g_eps[selOn - 1].Id;

    Step_Commit(g_stepPoll);
    g_pref.PollMs = Step_GetValue(g_stepPoll);

    Step_Commit(g_stepBattery);
    int bp = Step_GetValue(g_stepBattery);
    if (bp < 0) bp = 0;
    if (bp > 1440) bp = 1440;
    g_pref.BatteryPollMin = bp;

    g_pref.Pause = g_uiPause;
    InterlockedExchange(&g_pause, g_pref.Pause ? 1 : 0);

    g_pref.PhoneAudioAuto = g_uiPhoneAuto;
    g_pref.PhoneAudioDisconnectOffline = g_uiPhoneOffline;
    g_pref.PhoneAudioReconnectOnce = g_uiPhoneReconnect;
    if (PhoneComboHasDevice())
    {
        int sp = (int)SendMessageW(g_cmbPhone, CB_GETCURSEL, 0, 0);
        if (sp >= 0 && sp < (int)g_phoneUiDevs.size())
        {
            g_pref.PhoneAudioDeviceId = g_phoneUiDevs[sp].Id;
            g_pref.PhoneAudioDeviceName = g_phoneUiDevs[sp].Name;
        }
    }

    PrefsSave();
    PhoneSyncConfig();
    LogAndNotify(Fmt(L"已保存：兜底→%s，间隔 %d ms，电量间隔 %d 分钟，麦克风联动=%s",
        g_pref.OfflineName.c_str(), g_pref.PollMs, g_pref.BatteryPollMin, g_pref.MicAutoSwitch ? L"开" : L"关"));
    InterlockedExchange(&g_onlineRecheck, 1);
    UpdateLabels(hwnd);
    TrayUpdateTip();
}

// 命中测试自绘按钮
static int HitButton(POINT pt)
{
    for (int i = 0; i < g_btnCount; i++)
    {
        if (BtnDisabled(g_btns[i])) continue;
        RECT r = g_btns[i].rc;
        if (pt.x >= r.left && pt.x < r.right && pt.y >= r.top && pt.y < r.bottom) return i;
    }
    return -1;
}

static void ToggleClassicTheme(HWND hwnd)
{
    bool dark = !g_uiDark;
    g_pref.UiDark = dark;
    PrefsSave();
    ApplyUiPalette(dark);
    SetWindowDarkTitle(hwnd, dark);
    ApplyEditDarkScrollbar(dark);
    HWND kids[] = { g_editLog, g_cmbOffline, g_cmbOnline, g_cmbPhone, g_stepPoll, g_stepBattery,
        g_chkAutoStart, g_chkPause, g_chkTrayBattery, g_chkLowBattery, g_chkMicAuto, g_chkAutoUpdate,
        g_chkPhoneAuto, g_chkPhoneOffline, g_chkPhoneReconnect };
    for (size_t i = 0; i < sizeof(kids) / sizeof(kids[0]); i++)
        if (kids[i]) InvalidateRect(kids[i], NULL, TRUE);
    RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    Log(Fmt(L"界面主题 = %s", dark ? L"深色" : L"浅色"));
    UpdateLabels(hwnd);
}

static void DoButton(int idx, HWND hwnd)
{
    if (idx < 0 || idx >= g_btnCount) return;
    int id = g_btns[idx].id;
    if (id == BTN_THEME) { ToggleClassicTheme(hwnd); return; }
    if (id == BTN_SAVE) SaveSettingsFromUI(hwnd);
    else if (id == BTN_TEST)
    {
        int sel = (int)SendMessageW(g_cmbOffline, CB_GETCURSEL, 0, 0);
        if (sel < 0 || sel >= (int)g_eps.size()) { MessageBoxW(hwnd, L"请先选择目标扬声器", L"提示", MB_OK); return; }
        SwitchTo(g_eps[sel].Id, L"手动测试");
        UpdateLabels(hwnd);
    }
    else if (id == BTN_LOGDIR)
    {
        ShellExecuteW(hwnd, L"open", g_pref.Dir.c_str(), NULL, NULL, SW_SHOWNORMAL);
    }
    else if (id == BTN_REFRESH) { RefreshEndpointList(hwnd, true); UpdateLabels(hwnd); }
    else if (id == BTN_PHONE_REFRESH)
    {
        PhoneRequestEnumX(hwnd, true);
        UpdateLabels(hwnd);
    }
    else if (id == BTN_PHONE_CONNECT)
    {
        int pst = PH_OFF;
        PhoneGetUiState(&pst, NULL, NULL);
        if (pst == PH_CONNECTED || pst == PH_CONNECTING) PhoneRequestDisconnect();
        else PhoneRequestConnect();
        UpdateLabels(hwnd);
        TrayUpdateTip();
    }
    else if (id == BTN_BATTERY)
    {
        InterlockedExchange(&g_batteryReq, 1);
        TrayUpdateTip();
        UpdateLabels(hwnd);
    }
    else if (id == BTN_DIAG)
    {
        std::wstring p = ExportDiagnostics(hwnd);
        if (!p.empty())
        {
            bool isZip = (p.size() > 4 && _wcsicmp(p.c_str() + p.size() - 4, L".zip") == 0);
            std::wstring msg;
            if (isZip)
                msg = L"诊断包已导出：\n" + p + L"\n\n可直接发给开发者排查问题。诊断包不包含手机设备 ID/名称，也不会上传到网络。";
            else
                msg = L"系统 tar 打包失败，已改为导出为文件夹：\n" + p + L"\n\n可将该文件夹压缩后发给开发者排查问题。";
            MessageBoxW(hwnd, msg.c_str(), L"导出诊断包", MB_OK | (isZip ? MB_ICONINFORMATION : MB_ICONWARNING));
        }
    }
    else if (id == BTN_COPYLOG)
    {
        if (!g_editLog) return;
        int len = GetWindowTextLengthW(g_editLog);
        std::wstring t((size_t)len + 1, 0);
        GetWindowTextW(g_editLog, &t[0], len + 1);
        t.resize((size_t)len);
        if (OpenClipboard(hwnd))
        {
            EmptyClipboard();
            HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (len + 1) * sizeof(wchar_t));
            if (hg)
            {
                wchar_t* dst = (wchar_t*)GlobalLock(hg);
                if (dst) { memcpy(dst, t.c_str(), ((size_t)len + 1) * sizeof(wchar_t)); GlobalUnlock(hg); }
                SetClipboardData(CF_UNICODETEXT, hg);
            }
            CloseClipboard();
            Log(L"日志已复制到剪贴板");
        }
    }
}

// ============================================================
//  本地命名管道 IPC：给独立的新版 WPF 界面用（仅本机，本地管道）
//  协议：一行一个 UTF-8 JSON；所有请求都投递到 UI 线程执行，
//  避免后台线程访问 g_pref / g_eps / 控件状态产生竞争。
// ============================================================
#define IPC_PIPE_NAME L"\\\\.\\pipe\\MCHOSE-AutoSwitch-UI-v1"

struct IpcJob
{
    std::string req;
    std::string resp;
    HANDLE done;
};
static volatile LONG g_ipcStop = 0;
static HANDLE g_ipcThread = NULL;
static volatile LONG g_uiPipeBusy = 0;

static std::string W2U8(const std::wstring& w)
{
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
    if (n <= 0) return std::string();
    std::string out((size_t)n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &out[0], n, NULL, NULL);
    return out;
}

static std::wstring U8ToW(const std::string& s)
{
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
    if (n <= 0) return std::wstring();
    std::wstring out((size_t)n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n);
    return out;
}

static std::string JStr(const std::wstring& w)
{
    std::string u = W2U8(w);
    std::string o = "\"";
    for (size_t i = 0; i < u.size(); i++)
    {
        unsigned char c = (unsigned char)u[i];
        if (c == '"') o += "\\\"";
        else if (c == '\\') o += "\\\\";
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else if (c == '\t') o += "\\t";
        else if (c < 0x20)
        {
            char b[8];
            sprintf(b, "\\u%04x", (unsigned)c);
            o += b;
        }
        else o.push_back((char)c);
    }
    o += "\"";
    return o;
}

static std::string JInt(int v)
{
    char b[32];
    sprintf(b, "%d", v);
    return std::string(b);
}

static std::string JBool(bool v) { return v ? "true" : "false"; }

static void JAppendUtf8Cp(std::string& out, unsigned cp)
{
    if (cp <= 0x7F) out.push_back((char)cp);
    else if (cp <= 0x7FF)
    {
        out.push_back((char)(0xC0 | (cp >> 6)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    }
    else if (cp <= 0xFFFF)
    {
        out.push_back((char)(0xE0 | (cp >> 12)));
        out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    }
    else
    {
        out.push_back((char)(0xF0 | (cp >> 18)));
        out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    }
}

static bool JParseHex4(const std::string& s, size_t pos, unsigned& out)
{
    if (pos + 4 > s.size()) return false;
    unsigned v = 0;
    for (int i = 0; i < 4; i++)
    {
        char c = s[pos + i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
        else return false;
    }
    out = v;
    return true;
}

// 解析从 i（指向起始双引号）开始的 JSON 字符串，输出 UTF-8 原始字节
static bool JParseString(const std::string& s, size_t& i, std::string& out)
{
    out.clear();
    if (i >= s.size() || s[i] != '"') return false;
    i++;
    while (i < s.size())
    {
        unsigned char c = (unsigned char)s[i++];
        if (c == '"') return true;
        if (c != '\\') { out.push_back((char)c); continue; }
        if (i >= s.size()) return false;
        char e = s[i++];
        switch (e)
        {
        case '"': out.push_back('"'); break;
        case '\\': out.push_back('\\'); break;
        case '/': out.push_back('/'); break;
        case 'b': out.push_back('\b'); break;
        case 'f': out.push_back('\f'); break;
        case 'n': out.push_back('\n'); break;
        case 'r': out.push_back('\r'); break;
        case 't': out.push_back('\t'); break;
        case 'u':
        {
            unsigned u1 = 0;
            if (!JParseHex4(s, i, u1)) return false;
            i += 4;
            if (u1 >= 0xD800 && u1 <= 0xDBFF && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u')
            {
                unsigned u2 = 0;
                if (JParseHex4(s, i + 2, u2) && u2 >= 0xDC00 && u2 <= 0xDFFF)
                {
                    i += 6;
                    unsigned cp = 0x10000 + ((u1 - 0xD800) << 10) + (u2 - 0xDC00);
                    JAppendUtf8Cp(out, cp);
                    break;
                }
            }
            JAppendUtf8Cp(out, u1);
            break;
        }
        default: return false;
        }
    }
    return false;
}

static bool JFindValue(const std::string& js, const char* key, size_t& pos)
{
    std::string pat = std::string("\"") + key + "\"";
    size_t p = 0;
    while (true)
    {
        size_t f = js.find(pat, p);
        if (f == std::string::npos) return false;
        size_t k = f + pat.size();
        while (k < js.size() && (js[k] == ' ' || js[k] == '\t' || js[k] == '\r' || js[k] == '\n')) k++;
        if (k < js.size() && js[k] == ':')
        {
            k++;
            while (k < js.size() && (js[k] == ' ' || js[k] == '\t' || js[k] == '\r' || js[k] == '\n')) k++;
            pos = k;
            return true;
        }
        p = f + 1;
    }
}

static bool JHas(const std::string& js, const char* key)
{
    size_t pos = 0;
    return JFindValue(js, key, pos);
}

static bool JGetStrBytes(const std::string& js, const char* key, std::string& out)
{
    size_t pos = 0;
    if (!JFindValue(js, key, pos)) return false;
    size_t i = pos;
    return JParseString(js, i, out);
}

static std::wstring JGetStr(const std::string& js, const char* key, const std::wstring& def)
{
    std::string b;
    if (!JGetStrBytes(js, key, b)) return def;
    return U8ToW(b);
}

static int JGetInt(const std::string& js, const char* key, int def)
{
    size_t pos = 0;
    if (!JFindValue(js, key, pos)) return def;
    bool neg = false;
    if (pos < js.size() && js[pos] == '-') { neg = true; pos++; }
    int v = 0;
    bool any = false;
    while (pos < js.size() && js[pos] >= '0' && js[pos] <= '9')
    {
        v = v * 10 + (js[pos] - '0');
        any = true;
        pos++;
    }
    if (!any) return def;
    return neg ? -v : v;
}

static bool JGetBool(const std::string& js, const char* key, bool def)
{
    size_t pos = 0;
    if (!JFindValue(js, key, pos)) return def;
    if (js.compare(pos, 4, "true") == 0) return true;
    if (js.compare(pos, 5, "false") == 0) return false;
    if (pos < js.size() && js[pos] == '1') return true;
    if (pos < js.size() && js[pos] == '0') return false;
    return def;
}

static void SyncLegacyUiFromPrefs()
{
    g_uiAutoStart = GetAutoStart();
    g_uiPause = g_pref.Pause;
    g_uiTrayBattery = g_pref.ShowBatteryTray;
    g_uiLowBattery = g_pref.LowBatteryNotify;
    g_uiMicAuto = g_pref.MicAutoSwitch;
    g_uiAutoUpdate = g_pref.AutoUpdateCheck;
    g_uiPhoneAuto = g_pref.PhoneAudioAuto;
    g_uiPhoneOffline = g_pref.PhoneAudioDisconnectOffline;
    g_uiPhoneReconnect = g_pref.PhoneAudioReconnectOnce;
    if (g_stepPoll) Step_SetValue(g_stepPoll, g_pref.PollMs);
    if (g_stepBattery) Step_SetValue(g_stepBattery, g_pref.BatteryPollMin);
    if (g_cmbOffline)
    {
        int sel = -1;
        for (size_t i = 0; i < g_eps.size(); i++)
            if (g_eps[i].Id == g_pref.OfflineId) { sel = (int)i; break; }
        if (sel >= 0) SendMessageW(g_cmbOffline, CB_SETCURSEL, (WPARAM)sel, 0);
    }
    if (g_cmbOnline)
    {
        int selOn = 0;
        if (!g_pref.OnlineId.empty())
            for (size_t i = 0; i < g_eps.size(); i++)
                if (g_eps[i].Id == g_pref.OnlineId) { selOn = (int)i + 1; break; }
        SendMessageW(g_cmbOnline, CB_SETCURSEL, (WPARAM)selOn, 0);
    }
    HWND chks[] = { g_chkAutoStart, g_chkPause, g_chkTrayBattery, g_chkLowBattery, g_chkMicAuto, g_chkAutoUpdate, g_chkPhoneAuto, g_chkPhoneOffline, g_chkPhoneReconnect };
    for (size_t i = 0; i < sizeof(chks) / sizeof(chks[0]); i++)
        if (chks[i]) InvalidateRect(chks[i], NULL, TRUE);
    if (g_stepPoll) InvalidateRect(g_stepPoll, NULL, TRUE);
    if (g_stepBattery) InvalidateRect(g_stepBattery, NULL, TRUE);
}

static void IpcLogRingText(std::wstring& out, LONG* seqOut)
{
    EnterCriticalSection(&g_logLock);
    if (seqOut) *seqOut = g_logSeq;
    out.clear();
    for (size_t i = 0; i < g_logRing.size(); i++)
    {
        if (i) out += L"\n";
        out += g_logRing[i];
    }
    LeaveCriticalSection(&g_logLock);
}

static void IpcBatteryUpdatedText(std::wstring& out)
{
    LONG sec = InterlockedCompareExchange(&g_batteryUpdatedClock, 0, 0);
    if (sec <= 0) { out.clear(); return; }
    out = Fmt(L"%02d:%02d:%02d", (int)(sec / 3600), (int)((sec / 60) % 60), (int)(sec % 60));
}

static std::string IpcMicObj()
{
    std::string j = "{";
    j += "\"targetOk\":" + JBool(g_micTargetOk) + ",";
    j += "\"muted\":" + JBool(g_micMuted) + ",";
    j += "\"vol\":" + JInt(g_micVol) + ",";
    j += "\"level\":" + JInt(g_micLevel) + ",";
    j += "\"name\":" + JStr(g_micName) + ",";
    j += "\"id\":" + JStr(g_micId);
    j += "}";
    return j;
}

static std::string IpcStateObj()
{
    std::string j = "{";
    j += "\"version\":" + JStr(APP_VERSION) + ",";
    j += "\"online\":" + JInt(InterlockedCompareExchange(&g_online, 0, 0)) + ",";
    j += "\"receiver\":" + JInt(InterlockedCompareExchange(&g_receiver, 0, 0)) + ",";
    j += "\"paused\":" + JBool(InterlockedCompareExchange(&g_pause, 0, 0) != 0) + ",";
    j += "\"conflict\":" + JBool(InterlockedCompareExchange(&g_conflict, 0, 0) != 0) + ",";
    j += "\"uiConnected\":" + JBool(InterlockedCompareExchange(&g_uiPipeConnected, 0, 0) != 0) + ",";
    j += "\"defaultName\":" + JStr(g_curDefaultName) + ",";
    j += "\"targetName\":" + JStr(g_targetText) + ",";

    // 电量
    LONG bpct = InterlockedCompareExchange(&g_batteryPct, 0, 0);
    LONG bstat = InterlockedCompareExchange(&g_batteryStatus, 0, 0);
    LONG berr = InterlockedCompareExchange(&g_batteryErr, 0, 0);
    bool bq = InterlockedCompareExchange(&g_batteryQuerying, 0, 0) != 0;
    std::wstring btime;
    IpcBatteryUpdatedText(btime);
    j += "\"battery\":{";
    j += "\"pct\":" + JInt((int)bpct) + ",";
    j += "\"status\":" + JInt((int)bstat) + ",";
    j += "\"statusName\":" + JStr(BatteryStatusName((int)bstat)) + ",";
    j += "\"error\":" + JInt((int)berr) + ",";
    j += "\"querying\":" + JBool(bq) + ",";
    j += "\"updated\":" + JStr(btime);
    j += "},";

    // 手机音频
    int pst = PH_OFF;
    std::wstring pdetail, pdev;
    PhoneGetUiState(&pst, &pdetail, &pdev);
    j += "\"phone\":{";
    j += "\"state\":" + JInt(pst) + ",";
    j += "\"connected\":" + JBool(pst == PH_CONNECTED || pst == PH_CONNECTING) + ",";
    j += "\"connecting\":" + JBool(pst == PH_CONNECTING) + ",";
    j += "\"detail\":" + JStr(pdetail) + ",";
    j += "\"deviceName\":" + JStr(pdev) + ",";
    j += "\"supported\":" + JBool(PhoneSupported()) + ",";
    j += "\"supportChecked\":" + JBool(PhoneSupportChecked()) + ",";
    j += "\"enumerating\":" + JBool(InterlockedCompareExchange(&g_phoneUiBusy, 0, 0) != 0);
    j += "},";

    // 当前设置
    j += "\"settings\":{";
    j += "\"offlineId\":" + JStr(g_pref.OfflineId) + ",";
    j += "\"offlineName\":" + JStr(g_pref.OfflineName) + ",";
    j += "\"onlineId\":" + JStr(g_pref.OnlineId) + ",";
    j += "\"pollMs\":" + JInt(g_pref.PollMs) + ",";
    j += "\"batteryPollMin\":" + JInt(g_pref.BatteryPollMin) + ",";
    j += "\"pause\":" + JBool(g_pref.Pause) + ",";
    j += "\"autoStart\":" + JBool(GetAutoStart()) + ",";
    j += "\"showBatteryTray\":" + JBool(g_pref.ShowBatteryTray) + ",";
    j += "\"lowBatteryNotify\":" + JBool(g_pref.LowBatteryNotify) + ",";
    j += "\"micAutoSwitch\":" + JBool(g_pref.MicAutoSwitch) + ",";
    j += "\"autoUpdateCheck\":" + JBool(g_pref.AutoUpdateCheck) + ",";
    j += "\"phoneAudioAuto\":" + JBool(g_pref.PhoneAudioAuto) + ",";
    j += "\"phoneAudioDisconnectOffline\":" + JBool(g_pref.PhoneAudioDisconnectOffline) + ",";
    j += "\"phoneAudioReconnectOnce\":" + JBool(g_pref.PhoneAudioReconnectOnce) + ",";
    j += "\"phoneAudioDeviceId\":" + JStr(g_pref.PhoneAudioDeviceId) + ",";
    j += "\"phoneAudioDeviceName\":" + JStr(g_pref.PhoneAudioDeviceName);
    j += "},";

    // 播放端点列表
    j += "\"endpoints\":[";
    for (size_t i = 0; i < g_eps.size(); i++)
    {
        if (i) j += ",";
        j += "{\"id\":" + JStr(g_eps[i].Id) + ",\"name\":" + JStr(g_eps[i].Name) + ",\"active\":" + JBool(g_eps[i].Active) + "}";
    }
    j += "],";

    // 已枚举到的手机列表（含占位前先放上次选中设备）
    j += "\"phoneDevices\":[";
    bool firstPd = true;
    for (size_t i = 0; i < g_phoneUiDevs.size(); i++)
    {
        if (g_phoneUiDevs[i].Id.empty()) continue;
        if (!firstPd) j += ",";
        firstPd = false;
        j += "{\"id\":" + JStr(g_phoneUiDevs[i].Id) + ",\"name\":" + JStr(g_phoneUiDevs[i].Name) + "}";
    }
    j += "],";

    // 耳机麦克风
    j += "\"mic\":" + IpcMicObj() + ",";

    LONG logSeq = 0;
    EnterCriticalSection(&g_logLock);
    logSeq = g_logSeq;
    LeaveCriticalSection(&g_logLock);
    j += "\"logSeq\":" + JInt((int)logSeq);
    j += "}";
    return j;
}

static std::string IpcRespOk(int id, const std::string& fields = "")
{
    std::string r = "{\"ok\":true,\"id\":" + JInt(id);
    if (!fields.empty()) r += "," + fields;
    r += "}";
    return r;
}

static std::string IpcRespErr(int id, const std::wstring& msg)
{
    return "{\"ok\":false,\"id\":" + JInt(id) + ",\"error\":" + JStr(msg) + "}";
}

static void IpcHandleJob(IpcJob* job)
{
    if (!job) return;
    const std::string& req = job->req;
    int id = JGetInt(req, "id", 0);
    std::wstring cmd = JGetStr(req, "cmd", L"");
    HWND hwnd = g_hWnd;

    if (cmd == L"state")
    {
        job->resp = IpcRespOk(id, "\"state\":" + IpcStateObj());
        return;
    }
    if (cmd == L"mic_state")
    {
        job->resp = IpcRespOk(id, "\"mic\":" + IpcMicObj());
        return;
    }
    if (cmd == L"get_log")
    {
        std::wstring log;
        LONG seq = 0;
        IpcLogRingText(log, &seq);
        job->resp = IpcRespOk(id, "\"logSeq\":" + JInt((int)seq) + ",\"log\":" + JStr(log));
        return;
    }
    if (cmd == L"mic_monitor")
    {
        bool on = JGetBool(req, "on", false);
        if (on)
        {
            if (g_classicUiMode || (hwnd && IsWindowVisible(hwnd) && !IsIconic(hwnd)))
            {
                job->resp = IpcRespErr(id, L"旧界面正在显示，暂不启用新版电平采集");
                return;
            }
            InterlockedExchange(&g_bridgeMicOn, 1);
            if (hwnd) SetTimer(hwnd, 5, 50, NULL);
        }
        else
        {
            MicBridgeOff(hwnd, true);
        }
        job->resp = IpcRespOk(id, "\"micOn\":" + JBool(on));
        return;
    }
    if (cmd == L"save")
    {
        if (JHas(req, "offlineId"))
        {
            std::wstring oid = JGetStr(req, "offlineId", L"");
            for (size_t i = 0; i < g_eps.size(); i++)
                if (g_eps[i].Id == oid) { g_pref.OfflineId = g_eps[i].Id; g_pref.OfflineName = g_eps[i].Name; break; }
        }
        if (JHas(req, "onlineId"))
        {
            std::wstring nid = JGetStr(req, "onlineId", L"");
            if (nid.empty() || nid == g_pref.OnlineId) g_pref.OnlineId = nid;
            else
            {
                for (size_t i = 0; i < g_eps.size(); i++)
                    if (g_eps[i].Id == nid) { g_pref.OnlineId = nid; break; }
            }
        }
        if (JHas(req, "pollMs"))
        {
            int v = JGetInt(req, "pollMs", g_pref.PollMs);
            if (v < 60) v = 60;
            if (v > 3000) v = 3000;
            g_pref.PollMs = v;
        }
        if (JHas(req, "batteryPollMin"))
        {
            int v = JGetInt(req, "batteryPollMin", g_pref.BatteryPollMin);
            if (v < 0) v = 0;
            if (v > 1440) v = 1440;
            g_pref.BatteryPollMin = v;
        }
        if (JHas(req, "showBatteryTray")) g_pref.ShowBatteryTray = JGetBool(req, "showBatteryTray", g_pref.ShowBatteryTray);
        if (JHas(req, "lowBatteryNotify"))
        {
            g_pref.LowBatteryNotify = JGetBool(req, "lowBatteryNotify", g_pref.LowBatteryNotify);
            if (g_pref.LowBatteryNotify) g_lowNotified = 0;
        }
        if (JHas(req, "micAutoSwitch")) g_pref.MicAutoSwitch = JGetBool(req, "micAutoSwitch", g_pref.MicAutoSwitch);
        if (JHas(req, "autoUpdateCheck")) g_pref.AutoUpdateCheck = JGetBool(req, "autoUpdateCheck", g_pref.AutoUpdateCheck);
        if (JHas(req, "phoneAudioAuto")) g_pref.PhoneAudioAuto = JGetBool(req, "phoneAudioAuto", g_pref.PhoneAudioAuto);
        if (JHas(req, "phoneAudioDisconnectOffline")) g_pref.PhoneAudioDisconnectOffline = JGetBool(req, "phoneAudioDisconnectOffline", g_pref.PhoneAudioDisconnectOffline);
        if (JHas(req, "phoneAudioReconnectOnce")) g_pref.PhoneAudioReconnectOnce = JGetBool(req, "phoneAudioReconnectOnce", g_pref.PhoneAudioReconnectOnce);
        if (JHas(req, "phoneAudioDeviceId"))
        {
            std::wstring did = JGetStr(req, "phoneAudioDeviceId", L"");
            std::wstring dnm = JGetStr(req, "phoneAudioDeviceName", g_pref.PhoneAudioDeviceName);
            if (!did.empty())
            {
                g_pref.PhoneAudioDeviceId = did;
                g_pref.PhoneAudioDeviceName = dnm;
            }
        }
        if (JHas(req, "autoStart"))
        {
            bool want = JGetBool(req, "autoStart", GetAutoStart());
            if (want != GetAutoStart()) SetAutoStart(want);
        }
        PrefsSave();
        PhoneSyncConfig();
        InterlockedExchange(&g_onlineRecheck, 1);
        SyncLegacyUiFromPrefs();
        Log(Fmt(L"已从新版界面保存：兜底→%s，间隔 %d ms，电量间隔 %d 分钟，麦克风联动=%s",
            g_pref.OfflineName.c_str(), g_pref.PollMs, g_pref.BatteryPollMin, g_pref.MicAutoSwitch ? L"开" : L"关"));
        TrayUpdateTip();
        UpdateLabels(hwnd);
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"set_pause")
    {
        bool on = JGetBool(req, "pause", !g_pref.Pause);
        g_pref.Pause = on;
        InterlockedExchange(&g_pause, on ? 1 : 0);
        PrefsSave();
        PhoneSyncConfig();
        SyncLegacyUiFromPrefs();
        Log(Fmt(L"暂停监控 = %s", on ? L"是" : L"否"));
        TrayUpdateTip();
        UpdateLabels(hwnd);
        job->resp = IpcRespOk(id, "\"paused\":" + JBool(on));
        return;
    }
    if (cmd == L"test_switch")
    {
        std::wstring oid = JGetStr(req, "offlineId", g_pref.OfflineId);
        std::wstring name;
        for (size_t i = 0; i < g_eps.size(); i++)
            if (g_eps[i].Id == oid) { name = g_eps[i].Name; break; }
        if (oid.empty() || name.empty())
        {
            job->resp = IpcRespErr(id, L"请先选择目标扬声器");
            return;
        }
        SwitchTo(oid, L"手动测试");
        UpdateLabels(hwnd);
        job->resp = IpcRespOk(id, "\"target\":" + JStr(name));
        return;
    }
    if (cmd == L"battery_now")
    {
        InterlockedExchange(&g_batteryReq, 1);
        TrayUpdateTip();
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"phone_refresh")
    {
        PhoneRequestEnumX(hwnd, true);
        UpdateLabels(hwnd);
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"phone_toggle")
    {
        int pst = PH_OFF;
        PhoneGetUiState(&pst, NULL, NULL);
        bool disc = (pst == PH_CONNECTED || pst == PH_CONNECTING);
        if (disc) PhoneRequestDisconnect(); else PhoneRequestConnect();
        UpdateLabels(hwnd);
        TrayUpdateTip();
        job->resp = IpcRespOk(id, std::string("\"action\":") + (disc ? "\"disconnect\"" : "\"connect\""));
        return;
    }
    if (cmd == L"phone_connect")
    {
        PhoneRequestConnect();
        UpdateLabels(hwnd);
        TrayUpdateTip();
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"phone_disconnect")
    {
        PhoneRequestDisconnect();
        UpdateLabels(hwnd);
        TrayUpdateTip();
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"select_phone")
    {
        std::wstring did = JGetStr(req, "deviceId", L"");
        std::wstring dnm = JGetStr(req, "deviceName", g_pref.PhoneAudioDeviceName);
        if (did.empty())
        {
            job->resp = IpcRespErr(id, L"无效的手机设备");
            return;
        }
        if (did != g_pref.PhoneAudioDeviceId || dnm != g_pref.PhoneAudioDeviceName)
        {
            g_pref.PhoneAudioDeviceId = did;
            g_pref.PhoneAudioDeviceName = dnm;
            PrefsSave();
            Log(L"手机音频设备 = " + dnm);
            PhoneSyncConfig();
            UpdateLabels(hwnd);
            TrayUpdateTip();
        }
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"mic_set_volume")
    {
        if (!g_micTargetOk)
        {
            job->resp = IpcRespErr(id, L"当前默认录音设备不是 2.4G 耳机麦克风");
            return;
        }
        int v = JGetInt(req, "value", g_micVol);
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        g_micVol = v;
        if (!g_micId.empty()) AudioSetMicVolume(g_micId, g_micVol / 100.0f);
        job->resp = IpcRespOk(id, "\"vol\":" + JInt(g_micVol));
        return;
    }
    if (cmd == L"mic_set_mute")
    {
        if (!g_micTargetOk || g_micId.empty())
        {
            job->resp = IpcRespErr(id, L"当前默认录音设备不是 2.4G 耳机麦克风");
            return;
        }
        bool target = JGetBool(req, "muted", !g_micMuted);
        if (AudioSetMicMute(g_micId, target))
        {
            g_micMuted = target;
            Log(target ? L"[麦克风] 已手动静音（2.4G 耳机麦克风）" : L"[麦克风] 已手动取消静音（2.4G 耳机麦克风）");
        }
        job->resp = IpcRespOk(id, "\"muted\":" + JBool(g_micMuted));
        return;
    }
    if (cmd == L"export_diag")
    {
        std::wstring p = ExportDiagnostics(hwnd);
        if (p.empty())
        {
            job->resp = IpcRespErr(id, L"导出诊断包失败");
            return;
        }
        bool isZip = (p.size() > 4 && _wcsicmp(p.c_str() + p.size() - 4, L".zip") == 0);
        job->resp = IpcRespOk(id, "\"path\":" + JStr(p) + ",\"isZip\":" + JBool(isZip));
        return;
    }
    if (cmd == L"copy_log")
    {
        std::wstring text;
        IpcLogRingText(text, NULL);
        bool ok = false;
        if (OpenClipboard(hwnd))
        {
            EmptyClipboard();
            size_t bytes = (text.size() + 1) * sizeof(wchar_t);
            HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (hg)
            {
                wchar_t* dst = (wchar_t*)GlobalLock(hg);
                if (dst) { memcpy(dst, text.c_str(), bytes); GlobalUnlock(hg); }
                SetClipboardData(CF_UNICODETEXT, hg);
                ok = true;
            }
            CloseClipboard();
        }
        if (ok) Log(L"日志已复制到剪贴板");
        if (!ok) { job->resp = IpcRespErr(id, L"复制日志失败"); return; }
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"open_data_dir")
    {
        ShellExecuteW(hwnd, L"open", g_pref.Dir.c_str(), NULL, NULL, SW_SHOWNORMAL);
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"check_update")
    {
        StartUpdateCheck(false);
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"refresh_devices")
    {
        RefreshEndpointList(hwnd, true);
        UpdateLabels(hwnd);
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"open_classic")
    {
        ShowMainWindow(hwnd);
        job->resp = IpcRespOk(id);
        return;
    }
    if (cmd == L"quit_app")
    {
        PostMessageW(hwnd, WM_COMMAND, 1004, 0);
        job->resp = IpcRespOk(id);
        return;
    }
    job->resp = IpcRespErr(id, L"未知命令");
}

static void IpcRunOnUiThread(IpcJob* job)
{
    if (!g_hWnd || !PostMessageW(g_hWnd, WM_APP_IPC, 0, (LPARAM)job))
    {
        job->resp = "{\"ok\":false,\"id\":0,\"error\":\"engine window unavailable\"}";
        if (job->done) SetEvent(job->done);
        return;
    }
    WaitForSingleObject(job->done, INFINITE);
}

static DWORD WINAPI IpcConnThread(LPVOID)
{
    while (InterlockedCompareExchange(&g_ipcStop, 0, 0) == 0)
    {
        HANDLE h = CreateNamedPipeW(IPC_PIPE_NAME,
            PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES, 65536, 65536, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) { Sleep(500); continue; }
        BOOL ok = ConnectNamedPipe(h, NULL);
        if (!ok && GetLastError() == ERROR_PIPE_CONNECTED) ok = TRUE;
        if (!ok) { CloseHandle(h); continue; }

        InterlockedExchange(&g_uiPipeConnected, 1);
        std::string buf;
        char tmp[8192];
        while (InterlockedCompareExchange(&g_ipcStop, 0, 0) == 0)
        {
            DWORD got = 0;
            BOOL r = ReadFile(h, tmp, sizeof(tmp), &got, NULL);
            if (!r || got == 0)
            {
                if (!r && GetLastError() == ERROR_MORE_DATA) { buf.append(tmp, got); continue; }
                break;
            }
            buf.append(tmp, got);
            if (buf.size() > 1024 * 1024) buf.clear();
            size_t nl;
            while ((nl = buf.find('\n')) != std::string::npos)
            {
                std::string line = buf.substr(0, nl);
                buf.erase(0, nl + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) continue;
                IpcJob* job = new IpcJob();
                job->req = line;
                job->done = CreateEventW(NULL, TRUE, FALSE, NULL);
                IpcRunOnUiThread(job);
                std::string resp = job->resp;
                if (job->done) CloseHandle(job->done);
                delete job;
                resp.push_back('\n');
                size_t off = 0;
                bool werr = false;
                while (off < resp.size())
                {
                    DWORD wr = 0;
                    if (!WriteFile(h, resp.data() + off, (DWORD)(resp.size() - off), &wr, NULL) || wr == 0) { werr = true; break; }
                    off += wr;
                }
                if (werr) break;
            }
        }
        InterlockedExchange(&g_uiPipeConnected, 0);
        if (g_hWnd) PostMessageW(g_hWnd, WM_APP_IPC, 1, 0);
        DisconnectNamedPipe(h);
        CloseHandle(h);
    }
    return 0;
}

static void IpcStart()
{
    InterlockedExchange(&g_ipcStop, 0);
    if (!g_ipcThread) g_ipcThread = CreateThread(NULL, 0, IpcConnThread, NULL, 0, NULL);
}

static void IpcStop()
{
    InterlockedExchange(&g_ipcStop, 1);
    // 不强制 join：进程即将退出，管道线程会随进程回收
}

// 打开主界面：默认唤起独立 WPF 新版；没有新版 exe 或带 --classic-ui 时回退旧自绘界面
static void OpenMainUI(HWND hwnd)
{
    if (g_classicUiMode)
    {
        ShowMainWindow(hwnd);
        return;
    }
    wchar_t exe[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    std::wstring path(exe, n);
    size_t slash = path.find_last_of(L"\\/");
    std::wstring dir = (slash == std::wstring::npos) ? L"." : path.substr(0, slash);
    std::wstring ui = dir + L"\\MCHOSE-AutoSwitch-UI.exe";
    if (GetFileAttributesW(ui.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        HINSTANCE r = ShellExecuteW(hwnd, L"open", ui.c_str(), NULL, dir.c_str(), SW_SHOWNORMAL);
        if ((INT_PTR)r > 32) return;
        Log(L"启动新版界面失败，已回退旧界面");
    }
    ShowMainWindow(hwnd);
}

static void CreateChildControls(HWND hwnd)
{
    g_cmbOffline = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        0, 0, 100, 100, hwnd, (HMENU)2001, g_hInst, NULL);
    g_cmbOnline = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        0, 0, 100, 100, hwnd, (HMENU)2002, g_hInst, NULL);

    // 下拉列表换成自绘弹窗（原生下拉滚轮是一格一行硬跳，不丝滑）
    SetWindowSubclass(g_cmbOffline, ComboSubclassProc, 1, 0);
    SetWindowSubclass(g_cmbOnline, ComboSubclassProc, 1, 0);

    g_chkAutoStart = CreateWindowExW(0, L"BUTTON", L"开机自动启动（登录后在托盘静默运行）",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 100, 22, hwnd, (HMENU)2003, g_hInst, NULL);
    g_chkPause = CreateWindowExW(0, L"BUTTON", L"暂停监控",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 100, 22, hwnd, (HMENU)2004, g_hInst, NULL);
    g_chkTrayBattery = CreateWindowExW(0, L"BUTTON", L"托盘显示电量图标",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 100, 22, hwnd, (HMENU)2008, g_hInst, NULL);
    g_chkLowBattery = CreateWindowExW(0, L"BUTTON", L"低电量提醒（20%/10%）",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 100, 22, hwnd, (HMENU)2009, g_hInst, NULL);
    g_chkMicAuto = CreateWindowExW(0, L"BUTTON", L"耳机连上自动切麦克风并解除静音",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 100, 22, hwnd, (HMENU)2013, g_hInst, NULL);
    g_chkAutoUpdate = CreateWindowExW(0, L"BUTTON", L"启动时每天检查一次更新（只提示，不自动安装）",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 100, 22, hwnd, (HMENU)2014, g_hInst, NULL);

    // 手机蓝牙音频（A2DP Sink）辅助功能区
    g_chkPhoneAuto = CreateWindowExW(0, L"BUTTON", L"耳机连上时自动检测并连接手机",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 100, 22, hwnd, (HMENU)2010, g_hInst, NULL);
    g_chkPhoneOffline = CreateWindowExW(0, L"BUTTON", L"耳机断开时同时断开",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 100, 22, hwnd, (HMENU)2011, g_hInst, NULL);
    g_chkPhoneReconnect = CreateWindowExW(0, L"BUTTON", L"首次连接后自动断开重连一次（修复首次无声）",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 100, 22, hwnd, (HMENU)2015, g_hInst, NULL);
    g_cmbPhone = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        0, 0, 100, 100, hwnd, (HMENU)2012, g_hInst, NULL);
    SetWindowSubclass(g_cmbPhone, ComboSubclassProc, 1, 0);

    g_stepPoll = CreateWindowExW(0, STEP_CLASS, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 96, 26, hwnd, (HMENU)2005, g_hInst, NULL);
    Step_Init(g_stepPoll, 60, 3000, 20, g_pref.PollMs);

    g_stepBattery = CreateWindowExW(0, STEP_CLASS, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 76, 26, hwnd, (HMENU)2006, g_hInst, NULL);
    Step_Init(g_stepBattery, 0, 1440, 1, g_pref.BatteryPollMin);

    g_editLog = CreateWindowExW(0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
        0, 0, 100, 100, hwnd, (HMENU)2007, g_hInst, NULL);

    // 字体
    SendMessageW(g_cmbOffline, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_cmbOnline, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_chkAutoStart, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_chkPause, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_chkTrayBattery, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_chkLowBattery, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_chkMicAuto, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_chkAutoUpdate, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_chkPhoneAuto, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_chkPhoneOffline, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_chkPhoneReconnect, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_cmbPhone, WM_SETFONT, (WPARAM)g_fBody, TRUE);
    SendMessageW(g_editLog, WM_SETFONT, (WPARAM)g_fMono, TRUE);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    // 任务栏重建（explorer 重启）后要重新加托盘图标
    if (g_taskbarCreated != 0 && msg == g_taskbarCreated)
    {
        TrayAdd(hwnd);
        TrayUpdateTip();
        return 0;
    }

    switch (msg)
    {
    case WM_CREATE:
    {
        g_hWnd = hwnd;
        ApplyUiPalette(g_pref.UiDark);
        SetWindowDarkTitle(hwnd, g_pref.UiDark);
        BuildFonts();
        CreateChildControls(hwnd);
        ApplyEditDarkScrollbar(g_pref.UiDark);

        g_uiAutoStart = GetAutoStart();
        g_uiPause = g_pref.Pause;
        g_uiTrayBattery = g_pref.ShowBatteryTray;
        g_uiLowBattery = g_pref.LowBatteryNotify;
        g_uiMicAuto = g_pref.MicAutoSwitch;
        g_uiAutoUpdate = g_pref.AutoUpdateCheck;
        g_uiPhoneAuto = g_pref.PhoneAudioAuto;
        g_uiPhoneOffline = g_pref.PhoneAudioDisconnectOffline;
        g_uiPhoneReconnect = g_pref.PhoneAudioReconnectOnce;
        Step_SetValue(g_stepPoll, g_pref.PollMs);
        Step_SetValue(g_stepBattery, g_pref.BatteryPollMin);

        LayoutControls(hwnd);
        RefreshEndpointList(hwnd, false);

        // 手机设备下拉：先放占位/上次选择的设备，再在后台线程枚举已配对手机
        g_phoneUiDevs.clear();
        SendMessageW(g_cmbPhone, CB_RESETCONTENT, 0, 0);
        if (!g_pref.PhoneAudioDeviceId.empty())
        {
            PhoneDeviceX pd;
            pd.Id = g_pref.PhoneAudioDeviceId;
            pd.Name = g_pref.PhoneAudioDeviceName.empty() ? L"已选手机" : g_pref.PhoneAudioDeviceName;
            g_phoneUiDevs.push_back(pd);
            SendMessageW(g_cmbPhone, CB_ADDSTRING, 0, (LPARAM)pd.Name.c_str());
        }
        else
        {
            PhoneDeviceX pd;
            pd.Name = L"正在查找已配对手机…";
            g_phoneUiDevs.push_back(pd);
            SendMessageW(g_cmbPhone, CB_ADDSTRING, 0, (LPARAM)pd.Name.c_str());
        }
        SendMessageW(g_cmbPhone, CB_SETCURSEL, 0, 0);
        PhoneRequestEnumX(hwnd, false);

        UpdateLabels(hwnd);
        LoadRecentLog();
        SetTimer(hwnd, 1, 500, NULL);
        SetTimer(hwnd, 2, 3000, NULL);   // 每 3 秒探一次另一个版本是否也在跑
        SetTimer(hwnd, 4, 6000, NULL);   // 启动后延迟检查每日更新
        TrayAdd(hwnd);
        TrayUpdateTip();
        return 0;
    }

    case WM_DRAWITEM:
    {
        const DRAWITEMSTRUCT* di = (const DRAWITEMSTRUCT*)lp;
        if (di && di->CtlID == 2003) DrawCheckOwner(di, g_uiAutoStart, L"开机自动启动（登录后在托盘静默运行）");
        else if (di && di->CtlID == 2004) DrawCheckOwner(di, g_uiPause, L"暂停监控");
        else if (di && di->CtlID == 2008) DrawCheckOwner(di, g_uiTrayBattery, L"托盘显示电量图标");
        else if (di && di->CtlID == 2009) DrawCheckOwner(di, g_uiLowBattery, L"低电量提醒（20%/10%）");
        else if (di && di->CtlID == 2010) DrawCheckOwner(di, g_uiPhoneAuto, L"耳机连上时自动检测并连接手机");
        else if (di && di->CtlID == 2011) DrawCheckOwner(di, g_uiPhoneOffline, L"耳机断开时同时断开");
        else if (di && di->CtlID == 2015) DrawCheckOwner(di, g_uiPhoneReconnect, L"首次连接后自动断开重连一次（修复首次无声）");
        else if (di && di->CtlID == 2013) DrawCheckOwner(di, g_uiMicAuto, L"耳机连上自动切麦克风并解除静音");
        else if (di && di->CtlID == 2014) DrawCheckOwner(di, g_uiAutoUpdate, L"启动时每天检查一次更新（只提示，不自动安装）");
        return TRUE;
    }

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        PaintWindow(hwnd, dc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_CTLCOLORSTATIC:
    {
        HDC dc = (HDC)wp;
        HWND who = (HWND)lp;
        if (who == g_editLog)      // 只读的多行 Edit 走 STATIC 通知
        {
            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, C_LOG_BG);
            SetTextColor(dc, C_TEXT_MAIN);
            return (LRESULT)UiBrushLog();
        }
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, C_TEXT_MAIN);
        return (LRESULT)GetStockObject(NULL_BRUSH);
    }

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    {
        HDC dc = (HDC)wp;
        SetTextColor(dc, C_TEXT_MAIN);
        SetBkColor(dc, C_INPUT_BG);
        return (LRESULT)UiBrushInput();
    }

    case WM_CTLCOLORBTN:
    {
        HDC dc = (HDC)wp;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, C_TEXT_MAIN);
        return (LRESULT)UiBrushCard();
    }

    case WM_MOUSEMOVE:
    {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (g_micVolDragging)
        {
            MicSetVolFromX(hwnd, pt.x);
            return 0;
        }
        {
            RECT mr = MicMuteRect();
            bool mh = g_micTargetOk && PtInRect(&mr, pt);
            if (mh != g_micMuteHover)
            {
                g_micMuteHover = mh;
                if (!g_micMuteDown) MicRepaintCard(hwnd);
            }
        }
        int hit = HitButton(pt);
        // 只重画悬停状态变化的那个按钮本身。之前是整窗 InvalidateRect，
        // 主窗口没有 WS_CLIPCHILDREN，整窗重绘的 BitBlt 会盖掉子控件（下拉框/复选框/日志框），
        // 子控件再自己重画一遍，鼠标划过按钮时那些文字就会闪。
        for (int i = 0; i < g_btnCount; i++)
        {
            bool hv = (i == hit);
            if (g_btns[i].hover != hv)
            {
                g_btns[i].hover = hv;
                InvalidateRect(hwnd, &g_btns[i].rc, FALSE);
            }
        }
        // 手型光标
        TRACKMOUSEEVENT tme;
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd;
        TrackMouseEvent(&tme);
        return 0;
    }

    case WM_MOUSELEAVE:
    {
        if (g_micMuteHover && !g_micMuteDown)
        {
            g_micMuteHover = false;
            MicRepaintCard(hwnd);
        }
        for (int i = 0; i < g_btnCount; i++)
            if (g_btns[i].hover) { g_btns[i].hover = false; InvalidateRect(hwnd, &g_btns[i].rc, FALSE); }
        return 0;
    }

    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT)
        {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            if (HitButton(pt) >= 0) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
            if (g_micTargetOk)
            {
                RECT sr = MicSliderRect(), mr = MicMuteRect();
                if (PtInRect(&sr, pt) || PtInRect(&mr, pt)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
            }
        }
        break;

    case WM_LBUTTONDOWN:
    {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (g_micTargetOk)
        {
            RECT mr = MicMuteRect();
            if (PtInRect(&mr, pt))
            {
                g_micMuteDown = true;
                g_micMuteHover = true;
                SetCapture(hwnd);
                MicRepaintCard(hwnd);
                return 0;
            }
            RECT sr = MicSliderRect();
            if (PtInRect(&sr, pt))
            {
                g_micVolDragging = true;
                SetCapture(hwnd);
                MicSetVolFromX(hwnd, pt.x);
                return 0;
            }
        }
        int hit = HitButton(pt);
        if (hit >= 0) { g_btns[hit].down = true; InvalidateRect(hwnd, &g_btns[hit].rc, FALSE); SetCapture(hwnd); }
        return 0;
    }

    case WM_LBUTTONUP:
    {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (g_micMuteDown)
        {
            g_micMuteDown = false;
            RECT mr = MicMuteRect();
            bool inside = PtInRect(&mr, pt) != 0;
            if (GetCapture() == hwnd) ReleaseCapture();
            if (inside && g_micTargetOk && !g_micId.empty())
            {
                bool target = !g_micMuted;
                if (AudioSetMicMute(g_micId, target))
                {
                    g_micMuted = target;
                    Log(target ? L"[麦克风] 已手动静音（2.4G 耳机麦克风）" : L"[麦克风] 已手动取消静音（2.4G 耳机麦克风）");
                }
            }
            MicRepaintCard(hwnd);
            return 0;
        }
        if (g_micVolDragging)
        {
            g_micVolDragging = false;
            MicSetVolFromX(hwnd, pt.x);
            if (GetCapture() == hwnd) ReleaseCapture();
            MicRepaintCard(hwnd);
            return 0;
        }
        int hit = HitButton(pt);
        for (int i = 0; i < g_btnCount; i++)
            if (g_btns[i].down) { g_btns[i].down = false; InvalidateRect(hwnd, &g_btns[i].rc, FALSE); }
        if (GetCapture() == hwnd) ReleaseCapture();
        if (hit >= 0) DoButton(hit, hwnd);
        return 0;
    }

    case WM_CAPTURECHANGED:
        if ((HWND)lp != hwnd && (g_micVolDragging || g_micMuteDown))
        {
            g_micVolDragging = false;
            g_micMuteDown = false;
            MicRepaintCard(hwnd);
        }
        return 0;

    case WM_COMMAND:
    {
        int id = LOWORD(wp);
        int code = HIWORD(wp);

        // 托盘菜单
        if (id == 1001) { OpenMainUI(hwnd); return 0; }
        if (id == 1002)
        {
            g_pref.Pause = !g_pref.Pause;
            InterlockedExchange(&g_pause, g_pref.Pause ? 1 : 0);
            PrefsSave();
            PhoneSyncConfig();
            g_uiPause = g_pref.Pause;
            InvalidateRect(g_chkPause, NULL, TRUE);
            Log(Fmt(L"暂停监控 = %s", g_pref.Pause ? L"是" : L"否"));
            TrayUpdateTip();
            UpdateLabels(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (id == 1003)
        {
            bool target = !GetAutoStart();
            SetAutoStart(target);
            g_uiAutoStart = target;
            InvalidateRect(g_chkAutoStart, NULL, TRUE);
            Log(Fmt(L"开机自启 = %s", target ? L"开" : L"关"));
            return 0;
        }
        if (id == 1004)
        {
            Log(L"用户退出程序");
            DestroyWindow(hwnd);
            return 0;
        }
        if (id == 1005)
        {
            StartUpdateCheck(false);
            return 0;
        }
        if (id == 1006)
        {
            InterlockedExchange(&g_batteryReq, 1);
            TrayUpdateTip();
            return 0;
        }
        if (id == 1007)
        {
            g_pref.ShowBatteryTray = !g_pref.ShowBatteryTray;
            g_uiTrayBattery = g_pref.ShowBatteryTray;
            PrefsSave();
            Log(Fmt(L"托盘显示电量图标 = %s", g_pref.ShowBatteryTray ? L"开" : L"关"));
            if (g_chkTrayBattery) InvalidateRect(g_chkTrayBattery, NULL, TRUE);
            TrayUpdateTip();
            return 0;
        }
        if (id == 1008)
        {
            g_pref.LowBatteryNotify = !g_pref.LowBatteryNotify;
            g_uiLowBattery = g_pref.LowBatteryNotify;
            if (g_pref.LowBatteryNotify) g_lowNotified = 0;
            PrefsSave();
            Log(Fmt(L"低电量提醒 = %s", g_pref.LowBatteryNotify ? L"开" : L"关"));
            if (g_chkLowBattery) InvalidateRect(g_chkLowBattery, NULL, TRUE);
            return 0;
        }
        if (id == 1009)
        {
            int pst = PH_OFF;
            PhoneGetUiState(&pst, NULL, NULL);
            if (pst == PH_CONNECTED || pst == PH_CONNECTING) PhoneRequestDisconnect();
            else PhoneRequestConnect();
            UpdateLabels(hwnd);
            TrayUpdateTip();
            return 0;
        }
        if (id == 2003 && code == BN_CLICKED)
        {
            bool on = !g_uiAutoStart;
            g_uiAutoStart = on;
            SetAutoStart(on);
            Log(Fmt(L"开机自启 = %s", on ? L"开" : L"关"));
            InvalidateRect(g_chkAutoStart, NULL, TRUE);
        }
        else if (id == 2004 && code == BN_CLICKED)
        {
            bool on = !g_uiPause;
            g_uiPause = on;
            g_pref.Pause = on;
            InterlockedExchange(&g_pause, on ? 1 : 0);
            PrefsSave();
            PhoneSyncConfig();
            Log(Fmt(L"暂停监控 = %s", on ? L"是" : L"否"));
            TrayUpdateTip();
            InvalidateRect(g_chkPause, NULL, TRUE);
            UpdateLabels(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        else if (id == 2008 && code == BN_CLICKED)
        {
            bool on = !g_uiTrayBattery;
            g_uiTrayBattery = on;
            g_pref.ShowBatteryTray = on;
            PrefsSave();
            Log(Fmt(L"托盘显示电量图标 = %s", on ? L"开" : L"关"));
            InvalidateRect(g_chkTrayBattery, NULL, TRUE);
            TrayUpdateTip();
        }
        else if (id == 2009 && code == BN_CLICKED)
        {
            bool on = !g_uiLowBattery;
            g_uiLowBattery = on;
            g_pref.LowBatteryNotify = on;
            if (on) g_lowNotified = 0;
            PrefsSave();
            Log(Fmt(L"低电量提醒 = %s", on ? L"开" : L"关"));
            InvalidateRect(g_chkLowBattery, NULL, TRUE);
        }
        else if (id == 2010 && code == BN_CLICKED)
        {
            bool on = !g_uiPhoneAuto;
            g_uiPhoneAuto = on;
            g_pref.PhoneAudioAuto = on;
            PrefsSave();
            PhoneSyncConfig();
            Log(Fmt(L"手机音频自动连接 = %s", on ? L"开" : L"关"));
            InvalidateRect(g_chkPhoneAuto, NULL, TRUE);
            UpdateLabels(hwnd);
            TrayUpdateTip();
        }
        else if (id == 2011 && code == BN_CLICKED)
        {
            bool on = !g_uiPhoneOffline;
            g_uiPhoneOffline = on;
            g_pref.PhoneAudioDisconnectOffline = on;
            PrefsSave();
            PhoneSyncConfig();
            Log(Fmt(L"耳机断开时断开手机音频 = %s", on ? L"开" : L"关"));
            InvalidateRect(g_chkPhoneOffline, NULL, TRUE);
            UpdateLabels(hwnd);
            TrayUpdateTip();
        }
        else if (id == 2015 && code == BN_CLICKED)
        {
            bool on = !g_uiPhoneReconnect;
            g_uiPhoneReconnect = on;
            g_pref.PhoneAudioReconnectOnce = on;
            PrefsSave();
            PhoneSyncConfig();
            Log(Fmt(L"手机音频首次连接后自动断开重连 = %s", on ? L"开" : L"关"));
            InvalidateRect(g_chkPhoneReconnect, NULL, TRUE);
            UpdateLabels(hwnd);
            TrayUpdateTip();
        }
        else if (id == 2013 && code == BN_CLICKED)
        {
            bool on = !g_uiMicAuto;
            g_uiMicAuto = on;
            g_pref.MicAutoSwitch = on;
            PrefsSave();
            Log(Fmt(L"耳机连上自动切麦克风 = %s", on ? L"开" : L"关"));
            if (on) InterlockedExchange(&g_onlineRecheck, 1);
            InvalidateRect(g_chkMicAuto, NULL, TRUE);
        }
        else if (id == 2014 && code == BN_CLICKED)
        {
            bool on = !g_uiAutoUpdate;
            g_uiAutoUpdate = on;
            g_pref.AutoUpdateCheck = on;
            PrefsSave();
            Log(Fmt(L"启动时自动检查更新 = %s", on ? L"开" : L"关"));
            InvalidateRect(g_chkAutoUpdate, NULL, TRUE);
        }
        else if (id == 2012 && code == CBN_SELCHANGE)
        {
            int sel = (int)SendMessageW(g_cmbPhone, CB_GETCURSEL, 0, 0);
            if (sel >= 0 && sel < (int)g_phoneUiDevs.size())
            {
                const PhoneDeviceX& pd = g_phoneUiDevs[sel];
                if (!pd.Id.empty() && pd.Name.find(L"不可用") == std::wstring::npos &&
                    (pd.Id != g_pref.PhoneAudioDeviceId || pd.Name != g_pref.PhoneAudioDeviceName))
                {
                    g_pref.PhoneAudioDeviceId = pd.Id;
                    g_pref.PhoneAudioDeviceName = pd.Name;
                    PrefsSave();
                    Log(L"手机音频设备 = " + pd.Name);
                    PhoneSyncConfig();
                    UpdateLabels(hwnd);
                    TrayUpdateTip();
                }
            }
        }
        return 0;
    }

    case WM_APP_IPC:
    {
        if (wp == 1)
        {
            // 新界面断开连接：停止为它采集的麦克风电平
            InterlockedExchange(&g_uiPipeConnected, 0);
            MicBridgeOff(hwnd, true);
            return 0;
        }
        IpcJob* job = (IpcJob*)lp;
        if (job)
        {
            IpcHandleJob(job);
            if (job->done) SetEvent(job->done);
        }
        return 0;
    }

    case WM_APP_LOG:
    {
        std::wstring* p = (std::wstring*)wp;
        if (p) { AppendLogLine(*p); delete p; }
        return 0;
    }

    case WM_APP_UPDATE:
    {
        InterlockedExchange(&g_updateChecking, 0);
        UpdateResult* res = (UpdateResult*)lp;
        if (res)
        {
            bool silent = res->silent;
            if (res->kind == 2)
            {
                Log(L"检查更新失败: " + res->err);
                if (!silent)
                {
                    std::wstring m = L"检查更新失败：" + res->err + L"\n请检查网络后重试。";
                    MessageBoxW(hwnd, m.c_str(), L"检查更新", MB_OK | MB_ICONWARNING);
                }
            }
            else
            {
                Log(L"最新版本 = " + res->tag);
                if (res->kind == 1)
                {
                    std::wstring tag = res->tag, exeUrl = res->exeUrl, shaUrl = res->shaUrl;
                    std::wstring uiExeUrl = res->uiExeUrl, uiShaUrl = res->uiShaUrl;
                    bool hasAssets = !exeUrl.empty() && !shaUrl.empty();
                    if (!hasAssets)
                    {
                        std::wstring m = L"发现新版本 " + tag + L"（当前 " + APP_VERSION + L"）。\n\n"
                            L"该版本暂未提供在线更新校验文件，是否打开下载页面？";
                        if (MessageBoxW(hwnd, m.c_str(), L"检查更新", MB_YESNO | MB_ICONINFORMATION) == IDYES)
                            ShellExecuteW(hwnd, L"open", RELEASE_URL, NULL, NULL, SW_SHOWNORMAL);
                    }
                    else
                    {
                        bool hasUiAssets = !uiExeUrl.empty() && !uiShaUrl.empty();
                        std::wstring m = L"发现新版本 " + tag + L"（当前 " + APP_VERSION + L"）。\n\n"
                            L"是否下载并自动安装更新？\n"
                            L"下载后会校验 SHA-256；安装时程序会短暂退出，替换完成后自动重启。";
                        if (hasUiAssets) m += L"\n新版界面程序也会一并更新。";
                        if (MessageBoxW(hwnd, m.c_str(), L"检查更新", MB_YESNO | MB_ICONINFORMATION) == IDYES)
                            StartUpdateDownload(hwnd, tag, exeUrl, shaUrl, uiExeUrl, uiShaUrl);
                    }
                }
                else if (!silent)
                {
                    std::wstring m = std::wstring(L"当前已是最新版本（") + APP_VERSION + L"）。";
                    MessageBoxW(hwnd, m.c_str(), L"检查更新", MB_OK | MB_ICONINFORMATION);
                }
            }
            delete res;
        }
        return 0;
    }

    case WM_APP_UPDATE_DL:
    {
        InterlockedExchange(&g_updateDownloading, 0);
        UpdateDownloadResult* res = (UpdateDownloadResult*)lp;
        if (res)
        {
            if (!res->ok)
            {
                Log(L"自动更新失败: " + res->err);
                std::wstring m = L"自动更新失败：" + res->err + L"\n\n程序保持当前版本。";
                MessageBoxW(hwnd, m.c_str(), L"检查更新", MB_OK | MB_ICONWARNING);
            }
            else
            {
                Log(L"更新下载完成，SHA-256 校验通过");
                if (StartUpdateHelperAndExit(res->tempDir, res->newFile, res->newFileUi, res->restartUi))
                {
                    delete res;
                    DestroyWindow(hwnd);
                    return 0;
                }
                DiagDeleteDir(res->tempDir);
                MessageBoxW(hwnd, L"启动更新助手失败\n\n程序保持当前版本。", L"检查更新", MB_OK | MB_ICONWARNING);
            }
            delete res;
        }
        return 0;
    }

    case WM_APP_STATE:
        TrayUpdateTip();
        RefreshTargetText();
        UpdateLabels(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_APP_PHONE_DEVS:
    {
        PhoneEnumResultX* r = (PhoneEnumResultX*)lp;
        if (r) ApplyPhoneEnumResultX(hwnd, r);
        return 0;
    }

    case WM_APP_SWITCH:
    {
        std::wstring* p = (std::wstring*)wp;
        if (p)
        {
            TrayBalloon(L"已切换播放设备", *p);
            delete p;
        }
        TrayUpdateTip();
        return 0;
    }

    case WM_TRAYICON:
    {
        if (lp == WM_LBUTTONDBLCLK) OpenMainUI(hwnd);
        else if (lp == WM_RBUTTONUP) ShowTrayMenu(hwnd);
        return 0;
    }

    case WM_TIMER:
    {
        if (wp == 1)
        {
            // 唤出请求（再次启动 exe 时写文件）
            std::wstring flag = g_pref.Dir + L"\\show.request";
            if (GetFileAttributesW(flag.c_str()) != INVALID_FILE_ATTRIBUTES)
            {
                DeleteFileW(flag.c_str());
                OpenMainUI(hwnd);
            }
            static int tick = 0;
            if (++tick % 4 == 0)
            {
                std::wstring cur = NameOf(AudioGetDefaultId());
                bool changed = (cur != g_curDefaultName);
                g_curDefaultName = cur;
                RefreshTargetText();
                TrayUpdateTip();
                if (changed) InvalidateRect(hwnd, NULL, FALSE);   // 没变就别整窗重画
            }
        }
        if (wp == 2)
        {
            LONG now = OtherVersionRunning() ? 1 : 0;
            if (now != InterlockedCompareExchange(&g_conflict, 0, 0))
            {
                InterlockedExchange(&g_conflict, now);
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        if (wp == 3)
        {
            MicTimerTick(hwnd);
        }
        if (wp == 5)
        {
            MicBridgeTick(hwnd);
        }
        if (wp == 4)
        {
            // 启动后延迟 6 秒，每天检查一次更新（只提示，不自动安装）
            KillTimer(hwnd, 4);
            if (g_pref.AutoUpdateCheck)
            {
                SYSTEMTIME st;
                GetLocalTime(&st);
                std::wstring today = Fmt(L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
                if (g_pref.LastUpdateCheck != today)
                {
                    g_pref.LastUpdateCheck = today;
                    PrefsSave();
                    StartUpdateCheck(true);
                }
            }
        }
        return 0;
    }

    case WM_MOUSEWHEEL:
        // 鼠标在音量滑条上时滚轮微调音量（每格 2%）
        if (g_micTargetOk)
        {
            POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            ScreenToClient(hwnd, &pt);
            RECT sr = MicSliderRect();
            if (PtInRect(&sr, pt))
            {
                int d = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 2 : -2;
                int nv = g_micVol + d;
                if (nv < 0) nv = 0;
                if (nv > 100) nv = 100;
                if (nv != g_micVol)
                {
                    g_micVol = nv;
                    if (!g_micId.empty()) AudioSetMicVolume(g_micId, g_micVol / 100.0f);
                    MicRepaintCard(hwnd);
                }
                return 0;
            }
        }
        // 焦点万一不在 ComboBox 上（滚轮消息跟着焦点走），这里兜底转发给下拉弹窗
        if (g_dd.hwnd) { DD_OnWheel(GET_WHEEL_DELTA_WPARAM(wp)); return 0; }
        break;

    case WM_DPICHANGED:
    {
        // 跨显示器 DPI 变化：重算缩放、重建字体、重排控件，并跟随系统推荐的新位置
        int nd = HIWORD(wp);
        if (nd > 0) g_dpi = nd;
        g_scale = g_dpi / 96.0f;
        if (g_scale < 1.0f) g_scale = 1.0f;
        if (g_dd.hwnd) DD_Close();
        BuildFonts();
        SendMessageW(g_cmbOffline, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_cmbOnline, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_chkAutoStart, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_chkPause, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_chkTrayBattery, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_chkLowBattery, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_chkMicAuto, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_chkAutoUpdate, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_chkPhoneAuto, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_chkPhoneOffline, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_chkPhoneReconnect, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_cmbPhone, WM_SETFONT, (WPARAM)g_fBody, TRUE);
        SendMessageW(g_editLog, WM_SETFONT, (WPARAM)g_fMono, TRUE);
        LayoutControls(hwnd);
        RECT* pr = (RECT*)lp;
        if (pr) SetWindowPos(hwnd, NULL, pr->left, pr->top, pr->right - pr->left, pr->bottom - pr->top,
            SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(hwnd, NULL, TRUE);
        if (g_stepPoll) InvalidateRect(g_stepPoll, NULL, TRUE);
        if (g_stepBattery) InvalidateRect(g_stepBattery, NULL, TRUE);
        return 0;
    }

    case WM_SHOWWINDOW:
        if (wp)
        {
            // 旧界面显示时由旧 timer3 接管电平，关闭给新版界面用的桥接 timer5
            if (InterlockedExchange(&g_bridgeMicOn, 0) != 0)
            {
                KillTimer(hwnd, 5);
                MicWaveStop();
            }
            MicRefreshState(true);
            SetTimer(hwnd, 3, 50, NULL);
            MicRepaintCard(hwnd);
        }
        else
        {
            KillTimer(hwnd, 3);
            MicWaveStop();
            g_micVolDragging = false;
            g_micMuteDown = false;
            g_micMuteHover = false;
        }
        break;

    case WM_SIZE:
        if (wp == SIZE_MINIMIZED)
        {
            KillTimer(hwnd, 3);
            MicWaveStop();
        }
        else if (IsWindowVisible(hwnd))
        {
            SetTimer(hwnd, 3, 50, NULL);
        }
        break;

    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && g_dd.hwnd) DD_Close();
        break;

    case WM_CLOSE:
        if (g_dd.hwnd) DD_Close();
        ShowWindow(hwnd, SW_HIDE);
        return 0;

    case WM_ENDSESSION:
        if (wp) { EngineStop(); }
        return 0;

    case WM_DESTROY:
        if (g_dd.hwnd) DD_Close();
        if (g_trayIcon) { DestroyIcon(g_trayIcon); g_trayIcon = NULL; }
        if (g_battIcon) { DestroyIcon(g_battIcon); g_battIcon = NULL; }
        if (g_battAdded) { Shell_NotifyIconW(NIM_DELETE, &g_nidBatt); g_battAdded = false; }
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 3);
        KillTimer(hwnd, 4);
        KillTimer(hwnd, 5);
        IpcStop();
        MicWaveStop();
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        PostQuitMessage(0);
        return 0;

    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- 入口 ----------------
static void DoTrayExit()
{
    Log(L"用户退出程序");
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int)
{
    g_hInst = hInst;
    if (wcsstr(lpCmdLine, L"--classic-ui") != NULL) g_classicUiMode = true;

    InitializeCriticalSection(&g_logLock);
    InitializeCriticalSection(&g_cfgLock);
    InitializeCriticalSection(&g_phoneLock);
    g_phoneWake = CreateEventW(NULL, FALSE, FALSE, NULL);

    // DPI：manifest 已声明 per-monitor v2，这里取系统 DPI 用于布局换算
    {
        HDC dc = GetDC(NULL);
        g_dpi = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(NULL, dc);
        if (g_dpi <= 0) g_dpi = 96;
        g_scale = g_dpi / 96.0f;
        if (g_scale < 1.0f) g_scale = 1.0f;
    }

    GdiplusStartup(&g_gdiToken, &g_gdiIn, NULL);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    InitCommonControls();
    PrefsInit();

    // 自检：验证 IPolicyConfig 切换链路（切到自身，不改变听感）
    if (wcsstr(lpCmdLine, L"--selftest") != NULL)
    {
        CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        std::wstring cur = AudioGetDefaultId();
        Log(L"[自检] 当前默认端点: " + cur + L"  " + NameOf(cur));
        std::wstring res = AudioSetDefault(cur);
        Log(L"[自检] SetDefaultEndpoint(自身) => " + res);
        std::wstring after = AudioGetDefaultId();
        Log(L"[自检] 调用后默认端点 = " + after + L"，与之前一致: " + (after == cur ? L"是" : L"否"));
        std::vector<Endpoint> eps = ListRender();
        Log(Fmt(L"[自检] 枚举到 %d 个播放端点", (int)eps.size()));
        for (size_t i = 0; i < eps.size() && i < 8; i++)
            Log(Fmt(L"[自检]   [%d] %s  %s", (int)i, eps[i].Name.c_str(), eps[i].Id.c_str()));
        CoUninitialize();
        return 0;
    }

    // 电量诊断：发送一次 55 65 01，打印原始回复后退出
    // 退出码：0 成功 / 2 未找到接收器或型号不支持 / 3 无有效回复
    if (wcsstr(lpCmdLine, L"--probe-battery") != NULL)
    {
        std::wstring out;
        int code = 0;
        Probe probe;
        if (!probe.Open())
        {
            out = L"[电量诊断] 未找到 MCHOSE 接收器的探针通道（接收器未插或已被其它程序占用）";
            code = 2;
        }
        else if (!probe.batteryOk)
        {
            out = L"[电量诊断] 当前接收器不是 V9 PRO（PID_385D），不发送电量查询";
            code = 2;
        }
        else
        {
            int pct = -1, st = -1;
            int r = probe.AskBattery(800, &pct, &st);
            if (r == 1)
            {
                out = Fmt(L"[电量诊断] 原始回复: 55 65 %02X %02X（电量 %d%%，状态 %d %s）",
                    pct, st, pct, st, BatteryStatusName(st));
                code = 0;
            }
            else
            {
                out = Fmt(L"[电量诊断] 800ms 内没有收到有效的 55 65 电量回复（结果=%d，可能固件不支持或耳机休眠）", r);
                code = 3;
            }
        }
        probe.Close();
        Log(out);
        AttachConsole(ATTACH_PARENT_PROCESS);
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut && hOut != INVALID_HANDLE_VALUE)
        {
            std::wstring line = out + L"\r\n";
            DWORD written = 0;
            WriteConsoleW(hOut, line.c_str(), (DWORD)line.size(), &written, NULL);
        }
        CoUninitialize();
        return code;
    }

    // 命令行导出诊断包（界面打不开时的兜底）：--export-diagnostics
    if (wcsstr(lpCmdLine, L"--export-diagnostics") != NULL)
    {
        std::wstring p = ExportDiagnostics(NULL);
        AttachConsole(ATTACH_PARENT_PROCESS);
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut && hOut != INVALID_HANDLE_VALUE)
        {
            std::wstring line = p + L"\r\n";
            DWORD written = 0;
            WriteConsoleW(hOut, line.c_str(), (DWORD)line.size(), &written, NULL);
        }
        GdiplusShutdown(g_gdiToken);
        CoUninitialize();
        return p.empty() ? 1 : 0;
    }

    // 单实例
    SetLastError(0);   // CreateMutexW 新建时不写 last error，必须先清掉再判断
    HANDLE mutex = CreateMutexW(NULL, TRUE, MUTEX_CPP);
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        std::wstring flag = g_pref.Dir + L"\\show.request";
        HANDLE h = CreateFileW(flag.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        return 0;
    }

    // 两版共享的互斥量：抢不到说明 C# 版已经在管设备，本版直接退出
    SetLastError(0);
    HANDLE mutexCommon = CreateMutexW(NULL, TRUE, MUTEX_COMMON);
    if (mutexCommon && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        MessageBoxW(NULL,
            L"检测到另一个版本（C# 版 MCHOSE-AutoSwitch.exe）已经在运行。\n\n"
            L"两个版本会抢同一个耳机接收器通道，只能有一个生效。\n"
            L"本程序（C++ 版）现在退出，不会接管设备。\n\n"
            L"想换用本版本的话，请先在托盘退出另一个版本，再启动本程序。",
            L"MCHOSE 耳机自动切换", MB_OK | MB_ICONWARNING);
        return 0;
    }
    SetRunningMark(L"C++");
    // 这两个句柄要一直持有到进程结束，别被当成未使用变量清掉
    (void)mutex;
    (void)mutexCommon;

    // 上次自动更新失败的标记（更新助手回滚旧版后会写入）
    {
        std::wstring fm = g_pref.Dir + L"\\update-failed.txt";
        std::wstring failMsg;
        if (ReadUtf8TextFile(fm, failMsg))
        {
            DeleteFileW(fm.c_str());
            std::wstring m = L"上次自动更新失败，已恢复旧版本：";
            if (!failMsg.empty()) m += L"\n" + failMsg;
            MessageBoxW(NULL, m.c_str(), L"MCHOSE 耳机自动切换", MB_OK | MB_ICONWARNING);
        }
    }

    // 首次运行：挑一个默认目标
    if (g_pref.OfflineId.empty())
    {
        std::vector<Endpoint> holder;
        Endpoint* d = PickDefaultOffline(holder);
        if (d) { g_pref.OfflineId = d->Id; g_pref.OfflineName = d->Name; PrefsSave(); }
    }

    g_icon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    if (!g_icon) g_icon = LoadIconW(NULL, IDI_APPLICATION);

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = g_icon;
    wc.hIconSm = g_icon;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"MCHOSEAutoSwitchCpp";
    RegisterClassExW(&wc);

    // 自绘下拉列表弹窗（丝滑滚动）
    WNDCLASSEXW ddc;
    memset(&ddc, 0, sizeof(ddc));
    ddc.cbSize = sizeof(ddc);
    ddc.style = CS_DROPSHADOW;
    ddc.lpfnWndProc = DDProc;
    ddc.hInstance = hInst;
    ddc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    ddc.lpszClassName = DD_CLASS;
    RegisterClassExW(&ddc);

    // 自绘数值步进器（替代老式 EDIT + UpDown）
    WNDCLASSEXW stc;
    memset(&stc, 0, sizeof(stc));
    stc.cbSize = sizeof(stc);
    stc.style = CS_HREDRAW | CS_VREDRAW;
    stc.lpfnWndProc = StepProc;
    stc.hInstance = hInst;
    stc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    stc.lpszClassName = STEP_CLASS;
    RegisterClassExW(&stc);

    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    int w = S(520), h = S(1004);
    RECT rc = { 0, 0, w, h };
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, 0);
    int ww = rc.right - rc.left, wh = rc.bottom - rc.top;

    g_hWnd = CreateWindowExW(0, L"MCHOSEAutoSwitchCpp", L"MCHOSE 耳机自动切换",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
        (GetSystemMetrics(SM_CXSCREEN) - ww) / 2, (GetSystemMetrics(SM_CYSCREEN) - wh) / 2,
        ww, wh, NULL, NULL, hInst, NULL);
    if (!g_hWnd) return 1;

    g_curDefaultName = NameOf(AudioGetDefaultId());
    IpcStart();

    // 引擎
    InterlockedExchange(&g_online, ST_UNKNOWN);
    InterlockedExchange(&g_receiver, ST_UNKNOWN);
    InterlockedExchange(&g_pause, g_pref.Pause ? 1 : 0);
    EngineStart();
    Log(L"程序启动");

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    EngineStop();
    DoTrayExit();
    if (g_phoneWake) { CloseHandle(g_phoneWake); g_phoneWake = NULL; }
    GdiplusShutdown(g_gdiToken);
    CoUninitialize();
    return 0;
}
