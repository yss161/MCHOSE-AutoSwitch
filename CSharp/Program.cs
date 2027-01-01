using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.Globalization;
using System.IO;
using System.Net;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
using Microsoft.Win32;

namespace MchoseAutoSwitch
{
    // ========================= 版本信息 =========================
    internal static class AppInfo
    {
        public const string Version = "v1.4.0";
        public const string ReleaseUrl = "https://github.com/yss161/MCHOSE-AutoSwitch/releases/latest";
        public const string LatestApi = "https://api.github.com/repos/yss161/MCHOSE-AutoSwitch/releases/latest";

        // a 是否比 b 新（只比较数字段，忽略前缀 v）
        public static bool IsNewer(string a, string b)
        {
            int[] ia = ParseVer(a), ib = ParseVer(b);
            for (int i = 0; i < 3; i++)
            {
                if (ia[i] != ib[i]) return ia[i] > ib[i];
            }
            return false;
        }

        private static int[] ParseVer(string s)
        {
            int[] v = new int[3];
            if (s == null) return v;
            int idx = 0;
            for (int i = 0; i < s.Length && idx < 3; )
            {
                if (s[i] >= '0' && s[i] <= '9')
                {
                    int n = 0;
                    while (i < s.Length && s[i] >= '0' && s[i] <= '9') { n = n * 10 + (s[i] - '0'); i++; }
                    v[idx++] = n;
                }
                else i++;
            }
            return v;
        }
    }

    // ========================= 配置与日志 =========================
    internal static class Prefs
    {
        public static readonly string Dir = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "MCHOSE-AutoSwitch");
        public static readonly string IniPath = Path.Combine(Dir, "settings.ini");
        public static readonly string LogPath = Path.Combine(Dir, "app.log");
        private static readonly object _logLock = new object();

        public static string OfflineId = "";
        public static string OfflineName = "";
        public static string OnlineId = "";
        public static int PollMs = 100;
        public static bool PauseMonitor = false;
        // 电量是辅助功能：默认 15 分钟查一次，0 = 关闭自动查询；托盘第二图标/低电量提醒默认开启
        public static int BatteryPollMin = 15;
        public static bool ShowBatteryTray = true;
        public static bool LowBatteryNotify = true;
        // 手机蓝牙音频（Windows AudioPlaybackConnection / A2DP Sink）辅助功能
        public static bool PhoneAudioAuto = false;
        public static string PhoneAudioDeviceId = "";
        public static string PhoneAudioDeviceName = "";
        public static bool PhoneAudioDisconnectOffline = true;
        public static bool PhoneAudioReconnectOnce = false;
        // 设备记忆：连上耳机前使用的默认扬声器/麦克风，断开或退出时恢复
        public static string SpeakerRestoreId = "";
        public static string SpeakerRestoreName = "";
        public static string MicRestoreId = "";
        public static string MicRestoreName = "";
        // 辅助功能：耳机连上时自动切换到耳机麦克风并解除静音
        public static bool MicAutoSwitch = true;
        // 自动更新：启动时每天检查一次（只提示，不自动安装）；记录上次检查日期避免同一天重复
        public static bool AutoUpdateCheck = true;
        public static string LastUpdateCheck = "";

        public static void Init()
        {
            try { if (!Directory.Exists(Dir)) Directory.CreateDirectory(Dir); } catch { }
            Load();
        }

        public static void Load()
        {
            try
            {
                if (!File.Exists(IniPath)) return;
                foreach (string raw in File.ReadAllLines(IniPath, Encoding.UTF8))
                {
                    string line = raw.Trim();
                    if (line.Length == 0 || line.StartsWith("#") || line.StartsWith("[")) continue;
                    int eq = line.IndexOf('=');
                    if (eq <= 0) continue;
                    string k = line.Substring(0, eq).Trim();
                    string v = line.Substring(eq + 1).Trim();
                    if (k == "OfflineId") OfflineId = v;
                    else if (k == "OfflineName") OfflineName = v;
                    else if (k == "OnlineId") OnlineId = v;
                    else if (k == "PollMs") { int n; if (int.TryParse(v, out n)) PollMs = n; }
                    else if (k == "PauseMonitor") PauseMonitor = (v == "1");
                    else if (k == "BatteryPollMin") { int n; if (int.TryParse(v, out n)) BatteryPollMin = n; }
                    else if (k == "ShowBatteryTray") ShowBatteryTray = (v == "1");
                    else if (k == "LowBatteryNotify") LowBatteryNotify = (v == "1");
                    else if (k == "PhoneAudioAuto") PhoneAudioAuto = (v == "1");
                    else if (k == "PhoneAudioDeviceId") PhoneAudioDeviceId = v;
                    else if (k == "PhoneAudioDeviceName") PhoneAudioDeviceName = v;
                    else if (k == "PhoneAudioDisconnectOffline") PhoneAudioDisconnectOffline = (v == "1");
                    else if (k == "PhoneAudioReconnectOnce") PhoneAudioReconnectOnce = (v == "1");
                    else if (k == "SpeakerRestoreId") SpeakerRestoreId = v;
                    else if (k == "SpeakerRestoreName") SpeakerRestoreName = v;
                    else if (k == "MicRestoreId") MicRestoreId = v;
                    else if (k == "MicRestoreName") MicRestoreName = v;
                    else if (k == "MicAutoSwitch") MicAutoSwitch = (v != "0");
                    else if (k == "AutoUpdateCheck") AutoUpdateCheck = (v != "0");
                    else if (k == "LastUpdateCheck") LastUpdateCheck = v;
                }
            }
            catch { }
            if (PollMs < 60) PollMs = 100;
            if (BatteryPollMin < 0) BatteryPollMin = 15;
            if (BatteryPollMin > 1440) BatteryPollMin = 1440;
        }

        public static void Save()
        {
            try
            {
                if (!Directory.Exists(Dir)) Directory.CreateDirectory(Dir);
                var sb = new StringBuilder();
                sb.AppendLine("# MCHOSE 耳机自动切换 配置");
                sb.AppendLine("OfflineId=" + OfflineId);
                sb.AppendLine("OfflineName=" + OfflineName);
                sb.AppendLine("OnlineId=" + OnlineId);
                sb.AppendLine("PollMs=" + PollMs);
                sb.AppendLine("PauseMonitor=" + (PauseMonitor ? "1" : "0"));
                sb.AppendLine("BatteryPollMin=" + BatteryPollMin);
                sb.AppendLine("ShowBatteryTray=" + (ShowBatteryTray ? "1" : "0"));
                sb.AppendLine("LowBatteryNotify=" + (LowBatteryNotify ? "1" : "0"));
                sb.AppendLine("PhoneAudioAuto=" + (PhoneAudioAuto ? "1" : "0"));
                sb.AppendLine("PhoneAudioDeviceId=" + PhoneAudioDeviceId);
                sb.AppendLine("PhoneAudioDeviceName=" + PhoneAudioDeviceName);
                sb.AppendLine("PhoneAudioDisconnectOffline=" + (PhoneAudioDisconnectOffline ? "1" : "0"));
                sb.AppendLine("PhoneAudioReconnectOnce=" + (PhoneAudioReconnectOnce ? "1" : "0"));
                sb.AppendLine("SpeakerRestoreId=" + SpeakerRestoreId);
                sb.AppendLine("SpeakerRestoreName=" + SpeakerRestoreName);
                sb.AppendLine("MicRestoreId=" + MicRestoreId);
                sb.AppendLine("MicRestoreName=" + MicRestoreName);
                sb.AppendLine("MicAutoSwitch=" + (MicAutoSwitch ? "1" : "0"));
                sb.AppendLine("AutoUpdateCheck=" + (AutoUpdateCheck ? "1" : "0"));
                sb.AppendLine("LastUpdateCheck=" + LastUpdateCheck);
                File.WriteAllText(IniPath, sb.ToString(), Encoding.UTF8);
            }
            catch { }
        }

        public static void Log(string msg)
        {
            string line = string.Format("[{0}] {1}", DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss.fff"), msg);
            try
            {
                lock (_logLock)
                {
                    if (!Directory.Exists(Dir)) Directory.CreateDirectory(Dir);
                    File.AppendAllText(LogPath, line + Environment.NewLine, Encoding.UTF8);
                    FileInfo fi = new FileInfo(LogPath);
                    if (fi.Exists && fi.Length > 1024 * 512)
                    {
                        string old = LogPath + ".1";
                        try { if (File.Exists(old)) File.Delete(old); File.Move(LogPath, old); } catch { }
                    }
                }
            }
            catch { }
        }

        // ---- 开机自启（当前用户 Run 项）----
        private const string RunKey = @"Software\Microsoft\Windows\CurrentVersion\Run";
        private const string RunName = "MCHOSE AutoSwitch";

        public static bool GetAutoStart()
        {
            try
            {
                using (RegistryKey k = Registry.CurrentUser.OpenSubKey(RunKey, false))
                {
                    if (k == null) return false;
                    return k.GetValue(RunName) != null;
                }
            }
            catch { return false; }
        }

        public static void SetAutoStart(bool on)
        {
            try
            {
                using (RegistryKey k = Registry.CurrentUser.OpenSubKey(RunKey, true))
                {
                    if (k == null) return;
                    if (on) k.SetValue(RunName, "\"" + Application.ExecutablePath + "\"");
                    else k.DeleteValue(RunName, false);
                }
            }
            catch (Exception ex) { Log("设置自启动失败: " + ex.Message); }
        }
    }

    // ========================= HID 探针 =========================
    internal static class Hid
    {
        public const string ProbeCmd = "55110200";
        // MCHOSE V9 PRO 电量查询：只读命令 55 65 01，回复 55 65 <percent> <status>
        public const string BatteryCmd = "556501";

        [StructLayout(LayoutKind.Sequential)]
        private struct DID { public int cbSize; public Guid g; public int Flags; public IntPtr Reserved; }

        [StructLayout(LayoutKind.Sequential)]
        private struct OVL
        {
            public IntPtr Internal; public IntPtr InternalHigh;
            public int Offset; public int OffsetHigh; public IntPtr hEvent;
        }

        [StructLayout(LayoutKind.Sequential)]
        private struct CAPS
        {
            public ushort Usage; public ushort UsagePage; public ushort InLen; public ushort OutLen; public ushort FeatLen;
            [MarshalAs(UnmanagedType.ByValArray, SizeConst = 17)] public ushort[] R;
            public ushort A1, A2, A3, A4, A5, A6, A7, A8, A9, A10;
        }

        [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        private static extern IntPtr SetupDiGetClassDevs(ref Guid g, IntPtr e, IntPtr h, int f);
        [DllImport("setupapi.dll", SetLastError = true)]
        private static extern bool SetupDiEnumDeviceInterfaces(IntPtr s, IntPtr d, ref Guid g, int i, ref DID data);
        [DllImport("setupapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        private static extern bool SetupDiGetDeviceInterfaceDetail(IntPtr s, ref DID d, IntPtr det, int sz, out int req, IntPtr di);
        [DllImport("setupapi.dll")]
        private static extern bool SetupDiDestroyDeviceInfoList(IntPtr s);
        [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
        private static extern IntPtr CreateFileW(string n, uint a, uint sh, IntPtr sec, uint disp, uint fl, IntPtr t);
        [DllImport("kernel32.dll", SetLastError = true)]
        private static extern bool CloseHandle(IntPtr h);
        [DllImport("kernel32.dll", SetLastError = true)]
        private static extern bool WriteFile(IntPtr h, byte[] b, int n, IntPtr w, IntPtr ov);
        [DllImport("kernel32.dll", SetLastError = true)]
        private static extern bool ReadFile(IntPtr h, byte[] b, int n, IntPtr r, IntPtr ov);
        [DllImport("kernel32.dll", SetLastError = true)]
        private static extern bool GetOverlappedResult(IntPtr h, IntPtr ov, out int n, bool wait);
        [DllImport("kernel32.dll", SetLastError = true)]
        private static extern bool CancelIo(IntPtr h);
        [DllImport("kernel32.dll", SetLastError = true)]
        private static extern IntPtr CreateEvent(IntPtr a, bool m, bool i, IntPtr n);
        [DllImport("kernel32.dll")]
        private static extern uint WaitForSingleObject(IntPtr e, int ms);
        [DllImport("hid.dll")]
        private static extern bool HidD_GetPreparsedData(IntPtr h, out IntPtr pp);
        [DllImport("hid.dll")]
        private static extern bool HidD_FreePreparsedData(IntPtr pp);
        [DllImport("hid.dll")]
        private static extern int HidP_GetCaps(IntPtr pp, ref CAPS caps);

        public static string[] Paths()
        {
            List<string> list = new List<string>();
            Guid hid = new Guid("4d1e55b2-f16f-11cf-88cb-001111000030");
            IntPtr set = SetupDiGetClassDevs(ref hid, IntPtr.Zero, IntPtr.Zero, 0x12);
            DID d = new DID();
            d.cbSize = Marshal.SizeOf(typeof(DID));
            for (int i = 0; ; i++)
            {
                if (!SetupDiEnumDeviceInterfaces(set, IntPtr.Zero, ref hid, i, ref d)) break;
                int req;
                SetupDiGetDeviceInterfaceDetail(set, ref d, IntPtr.Zero, 0, out req, IntPtr.Zero);
                IntPtr buf = Marshal.AllocHGlobal(req);
                Marshal.WriteInt32(buf, IntPtr.Size == 8 ? 8 : 6);
                if (SetupDiGetDeviceInterfaceDetail(set, ref d, buf, req, out req, IntPtr.Zero))
                {
                    string p = Marshal.PtrToStringUni(new IntPtr(buf.ToInt64() + 4));
                    if (p.ToLower().Contains("vid_291d")) list.Add(p);
                }
                Marshal.FreeHGlobal(buf);
            }
            SetupDiDestroyDeviceInfoList(set);
            return list.ToArray();
        }

        public static long Open(string path)
        {
            IntPtr h = CreateFileW(path, 0xC0000000, 3, IntPtr.Zero, 3, 0x40000000, IntPtr.Zero);
            if (h == (IntPtr)(-1)) return -Marshal.GetLastWin32Error();
            return h.ToInt64();
        }

        public static void Close(long h)
        {
            try { CloseHandle(new IntPtr(h)); } catch { }
        }

        public static string Caps(long hl)
        {
            IntPtr h = new IntPtr(hl);
            IntPtr pp;
            if (!HidD_GetPreparsedData(h, out pp)) return "CapsFail";
            CAPS c = new CAPS();
            c.R = new ushort[17];
            HidP_GetCaps(pp, ref c);
            HidD_FreePreparsedData(pp);
            return string.Format("pg=0x{0:X4} in={1} out={2} feat={3}", c.UsagePage, c.InLen, c.OutLen, c.FeatLen);
        }

        private static byte[] Hex(string s)
        {
            s = s.Replace(" ", "").Replace("-", "");
            byte[] b = new byte[s.Length / 2];
            for (int i = 0; i < b.Length; i++) b[i] = Convert.ToByte(s.Substring(i * 2, 2), 16);
            return b;
        }

        private static IntPtr NewOvl(IntPtr ev)
        {
            OVL o = new OVL();
            o.hEvent = ev;
            IntPtr p = Marshal.AllocHGlobal(Marshal.SizeOf(typeof(OVL)));
            Marshal.StructureToPtr(o, p, false);
            return p;
        }

        public static bool WriteCmd(long hl, string cmdHex, int waitMs)
        {
            IntPtr h = new IntPtr(hl);
            IntPtr ev = CreateEvent(IntPtr.Zero, true, false, IntPtr.Zero);
            IntPtr ov = NewOvl(ev);
            try
            {
                byte[] ob = new byte[64];
                byte[] cmd = Hex(cmdHex);
                Array.Copy(cmd, ob, Math.Min(cmd.Length, 64));
                int w;
                bool ok = WriteFile(h, ob, 64, IntPtr.Zero, ov);
                if (ok) return true;
                int e = Marshal.GetLastWin32Error();
                if (e != 997) return false;
                if (WaitForSingleObject(ev, waitMs) != 0) { CancelIo(h); return false; }
                GetOverlappedResult(h, ov, out w, false);
                return true;
            }
            catch { return false; }
            finally { Marshal.FreeHGlobal(ov); CloseHandle(ev); }
        }

        // 返回 "55 11 ..." 十六进制串；超时返回 "TIMEOUT"；出错返回 "ERR:..."
        public static string ReadIn(long hl, int waitMs)
        {
            IntPtr h = new IntPtr(hl);
            IntPtr ev = CreateEvent(IntPtr.Zero, true, false, IntPtr.Zero);
            IntPtr ov = NewOvl(ev);
            try
            {
                byte[] ib = new byte[64];
                int got = 0;
                bool ok = ReadFile(h, ib, 64, IntPtr.Zero, ov);
                if (!ok)
                {
                    int e = Marshal.GetLastWin32Error();
                    if (e != 997) return "ERR:" + e;
                    if (WaitForSingleObject(ev, waitMs) != 0) { CancelIo(h); return "TIMEOUT"; }
                    GetOverlappedResult(h, ov, out got, false);
                }
                else got = 64;
                if (got <= 0) return "TIMEOUT";
                return BitConverter.ToString(ib, 0, Math.Min(got, 64)).Replace("-", " ");
            }
            catch (Exception ex) { return "ERR:" + ex.Message; }
            finally { Marshal.FreeHGlobal(ov); CloseHandle(ev); }
        }

        // 解析 "55 65 <percent> <status> ..."；未知/畸形报告返回 false
        public static bool TryParseBattery(string s, out int pct, out int status)
        {
            pct = -1; status = -1;
            if (string.IsNullOrEmpty(s) || s.Length < 11) return false;
            if (!s.StartsWith("55 65 ")) return false;
            try
            {
                pct = Convert.ToInt32(s.Substring(6, 2), 16);
                status = Convert.ToInt32(s.Substring(9, 2), 16);
            }
            catch { return false; }
            return pct >= 0 && pct <= 100;
        }

        // 专门等电量回复（可能前面混着探针回显或其他报告，忽略并继续等）
        public static string ReadBattery(long hl, int waitMs)
        {
            DateTime deadline = DateTime.UtcNow.AddMilliseconds(waitMs);
            string last = "TIMEOUT";
            for (int i = 0; i < 4; i++)
            {
                int remain = (int)(deadline - DateTime.UtcNow).TotalMilliseconds;
                if (remain < 0) remain = 0;
                string r = ReadIn(hl, remain);
                if (r.StartsWith("55 65 ")) return r;
                if (r.StartsWith("ERR:")) return r;
                last = r;
                if (DateTime.UtcNow >= deadline) break;
            }
            return last;
        }
    }

    // ========================= 音频设备 =========================
    internal class Endpoint
    {
        public string Id = "";
        public string Name = "";
        public bool Active = false;
        public override string ToString() { return Name; }
    }

    internal static class Audio
    {
        [ComImport, Guid("f8679f50-850a-41cf-9c72-430f290290c8"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        private interface IPolicyConfig
        {
            void GetMixFormat([MarshalAs(UnmanagedType.LPWStr)] string id, out IntPtr fmt);
            void GetDeviceFormat([MarshalAs(UnmanagedType.LPWStr)] string id, bool def, out IntPtr fmt);
            void ResetDeviceFormat([MarshalAs(UnmanagedType.LPWStr)] string id);
            void SetDeviceFormat([MarshalAs(UnmanagedType.LPWStr)] string id, IntPtr a, IntPtr b);
            void GetProcessingPeriod([MarshalAs(UnmanagedType.LPWStr)] string id, bool def, out long a, out long b);
            void SetProcessingPeriod([MarshalAs(UnmanagedType.LPWStr)] string id, out long a);
            void GetShareMode([MarshalAs(UnmanagedType.LPWStr)] string id, out IntPtr m);
            void SetShareMode([MarshalAs(UnmanagedType.LPWStr)] string id, IntPtr m);
            void GetPropertyValue([MarshalAs(UnmanagedType.LPWStr)] string id, IntPtr key, out IntPtr v);
            void SetPropertyValue([MarshalAs(UnmanagedType.LPWStr)] string id, IntPtr key, IntPtr v);
            int SetDefaultEndpoint([MarshalAs(UnmanagedType.LPWStr)] string id, int role);
            int SetEndpointVisibility([MarshalAs(UnmanagedType.LPWStr)] string id, bool visible);
        }

        [ComImport, Guid("870af99c-171d-4f9e-af0d-e63df40c2bc9")]
        private class CPolicyConfigClient { }

        [ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")]
        private class MMDeviceEnumerator { }

        [ComImport, Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        private interface IMMDeviceEnumerator
        {
            int EnumAudioEndpoints(int dataFlow, int stateMask, out IntPtr devices);
            int GetDefaultAudioEndpoint(int dataFlow, int role, out IMMDevice device);
            int GetDevice([MarshalAs(UnmanagedType.LPWStr)] string id, out IMMDevice device);
        }

        [ComImport, Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        private interface IMMDevice
        {
            int Activate(ref Guid iid, int ctx, IntPtr p, out IntPtr iface);
            int OpenPropertyStore(int access, out IntPtr store);
            int GetId([MarshalAs(UnmanagedType.LPWStr)] out string id);
            int GetState(out int state);
        }

        // 端点音量/静音（Core Audio IAudioEndpointVolume）
        [ComImport, Guid("5CDF2C82-841E-4546-9722-0CF74078229A"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        private interface IAudioEndpointVolume
        {
            int RegisterControlChangeNotify(IntPtr p);
            int UnregisterControlChangeNotify(IntPtr p);
            int GetChannelCount(out int count);
            int SetMasterVolumeLevel(float level, ref Guid ctx);
            int SetMasterVolumeLevelScalar(float level, ref Guid ctx);
            int GetMasterVolumeLevel(out float level);
            int GetMasterVolumeLevelScalar(out float level);
            int SetChannelVolumeLevel(uint ch, float level, ref Guid ctx);
            int SetChannelVolumeLevelScalar(uint ch, float level, ref Guid ctx);
            int GetChannelVolumeLevel(uint ch, out float level);
            int GetChannelVolumeLevelScalar(uint ch, out float level);
            int SetMute([MarshalAs(UnmanagedType.Bool)] bool mute, ref Guid ctx);
            int GetMute([MarshalAs(UnmanagedType.Bool)] out bool mute);
        }

        private const string RenderKey = @"SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Render";
        private const string CaptureKey = @"SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Capture";
        private const string PkName = "{b3f8fa53-0004-438e-9003-51a46e139bfc},6";
        private const string PkForm = "{a45c254e-df1c-4efd-8020-67d146a850e0},2";

        public static string SetDefault(string deviceId)
        {
            try
            {
                IPolicyConfig pc = (IPolicyConfig)new CPolicyConfigClient();
                string r = "";
                for (int role = 0; role <= 2; role++)
                {
                    int hr = pc.SetDefaultEndpoint(deviceId, role);
                    r += "r" + role + "=0x" + hr.ToString("X8") + " ";
                }
                Marshal.ReleaseComObject(pc);
                return r.Trim();
            }
            catch (Exception ex) { return "异常: " + ex.Message; }
        }

        public static string GetDefaultId()
        {
            return GetDefaultIdFor(0);
        }

        public static string GetDefaultCaptureId()
        {
            return GetDefaultIdFor(1);
        }

        private static string GetDefaultIdFor(int flow)
        {
            try
            {
                IMMDeviceEnumerator en = (IMMDeviceEnumerator)new MMDeviceEnumerator();
                IMMDevice dev;
                int hr = en.GetDefaultAudioEndpoint(flow, 1, out dev);
                if (hr != 0) { Marshal.ReleaseComObject(en); return ""; }
                string id;
                dev.GetId(out id);
                Marshal.ReleaseComObject(dev);
                Marshal.ReleaseComObject(en);
                return id;
            }
            catch { return ""; }
        }

        // 枚举所有渲染端点（从注册表读，无需额外 COM 封送）
        public static List<Endpoint> ListRender()
        {
            return ListFromRegistry(RenderKey, "{0.0.0.00000000}.");
        }

        // 枚举所有录音端点
        public static List<Endpoint> ListCapture()
        {
            return ListFromRegistry(CaptureKey, "{0.0.1.00000000}.");
        }

        private static List<Endpoint> ListFromRegistry(string key, string idPrefix)
        {
            List<Endpoint> list = new List<Endpoint>();
            try
            {
                using (RegistryKey root = Registry.LocalMachine.OpenSubKey(key, false))
                {
                    if (root == null) return list;
                    foreach (string guidName in root.GetSubKeyNames())
                    {
                        string devName = "";
                        string formName = "";
                        int state = 0;
                        try
                        {
                            using (RegistryKey sub = root.OpenSubKey(guidName, false))
                            {
                                if (sub == null) continue;
                                object st = sub.GetValue("DeviceState");
                                if (st is int) state = (int)st;
                                using (RegistryKey props = sub.OpenSubKey("Properties", false))
                                {
                                    if (props != null)
                                    {
                                        object n = props.GetValue(PkName);
                                        if (n != null) devName = n.ToString();
                                        object f = props.GetValue(PkForm);
                                        if (f != null) formName = f.ToString();
                                    }
                                }
                            }
                        }
                        catch { continue; }
                        if (devName.Length == 0) continue;
                        Endpoint ep = new Endpoint();
                        ep.Id = idPrefix + guidName;
                        ep.Name = formName.Length > 0 ? (devName + " (" + formName + ")") : devName;
                        ep.Active = (state == 1);
                        list.Add(ep);
                    }
                }
            }
            catch { }
            list.Sort(delegate (Endpoint a, Endpoint b)
            {
                if (a.Active != b.Active) return a.Active ? -1 : 1;
                return string.Compare(a.Name, b.Name, StringComparison.OrdinalIgnoreCase);
            });
            return list;
        }

        public static string NameOf(string id)
        {
            if (string.IsNullOrEmpty(id)) return "(无)";
            foreach (Endpoint ep in ListRender())
                if (ep.Id == id) return ep.Name;
            return id;
        }

        public static string NameOfCapture(string id)
        {
            if (string.IsNullOrEmpty(id)) return "(无)";
            foreach (Endpoint ep in ListCapture())
                if (ep.Id == id) return ep.Name;
            return id;
        }

        public static bool IsActiveRender(string id)
        {
            if (string.IsNullOrEmpty(id)) return false;
            foreach (Endpoint ep in ListRender())
                if (ep.Id == id) return ep.Active;
            return false;
        }

        public static bool IsActiveCapture(string id)
        {
            if (string.IsNullOrEmpty(id)) return false;
            foreach (Endpoint ep in ListCapture())
                if (ep.Id == id) return ep.Active;
            return false;
        }

        private static bool IsHandsFreeName(string upperName)
        {
            return upperName.Contains("HANDS-FREE") || upperName.Contains("HANDSFREE") || upperName.Contains("免提");
        }

        // 自动识别耳机端点（活动 + 名称含 MCHOSE）
        public static string FindHeadsetId()
        {
            foreach (Endpoint ep in ListRender())
                if (ep.Active && ep.Name.ToUpper().Contains("MCHOSE")) return ep.Id;
            return null;
        }

        public static bool IsHeadset(string id)
        {
            if (string.IsNullOrEmpty(id)) return false;
            string n = NameOf(id);
            if (n.ToUpper().Contains("MCHOSE")) return true;
            string h = FindHeadsetId();
            return h != null && h == id;
        }

        // 自动识别耳机的 2.4G 麦克风端点：排除蓝牙 Hands-Free/免提端点
        public static string FindHeadsetMicId()
        {
            foreach (Endpoint ep in ListCapture())
            {
                if (!ep.Active) continue;
                string un = ep.Name.ToUpper();
                if (un.Contains("MCHOSE") && !IsHandsFreeName(un)) return ep.Id;
            }
            return null;
        }

        public static bool IsHeadsetMic(string id)
        {
            if (string.IsNullOrEmpty(id)) return false;
            string un = NameOfCapture(id).ToUpper();
            if (un.Contains("MCHOSE") && !IsHandsFreeName(un)) return true;
            string h = FindHeadsetMicId();
            return h != null && h == id;
        }

        public static bool IsAnyMchoseCapture(string id)
        {
            if (string.IsNullOrEmpty(id)) return false;
            return NameOfCapture(id).ToUpper().Contains("MCHOSE");
        }

        // 挑一个合理的默认「断开后切换到」设备
        public static Endpoint PickDefaultOffline()
        {
            List<Endpoint> list = ListRender();
            foreach (Endpoint ep in list)
                if (ep.Active && ep.Name.ToUpper().Contains("REALTEK")) return ep;
            foreach (Endpoint ep in list)
            {
                string un = ep.Name.ToUpper();
                if (ep.Active && !un.Contains("MCHOSE") && !un.Contains("MIXLINE") && !un.Contains("网易") && !un.Contains("NVIDIA"))
                    return ep;
            }
            foreach (Endpoint ep in list)
                if (ep.Active && !ep.Name.ToUpper().Contains("MCHOSE")) return ep;
            return null;
        }

        // 找不到原默认麦克风时的兜底：优先内置 Realtek / 麦克风阵列，排除耳机/虚拟设备
        public static Endpoint PickDefaultMic()
        {
            List<Endpoint> list = ListCapture();
            foreach (Endpoint ep in list)
                if (ep.Active && ep.Name.ToUpper().Contains("REALTEK")) return ep;
            foreach (Endpoint ep in list)
            {
                string un = ep.Name.ToUpper();
                if (!ep.Active) continue;
                if (un.Contains("MCHOSE") || un.Contains("MIXLINE") || un.Contains("网易") || un.Contains("NVIDIA")) continue;
                if (IsHandsFreeName(un)) continue;
                return ep;
            }
            foreach (Endpoint ep in list)
                if (ep.Active && !ep.Name.ToUpper().Contains("MCHOSE")) return ep;
            return null;
        }

        private static int SetMicMuteRaw(string id, bool mute)
        {
            IMMDeviceEnumerator en = null;
            IMMDevice dev = null;
            IntPtr pVol = IntPtr.Zero;
            IAudioEndpointVolume vol = null;
            try
            {
                en = (IMMDeviceEnumerator)new MMDeviceEnumerator();
                int hr = en.GetDevice(id, out dev);
                if (hr != 0 || dev == null) return hr != 0 ? hr : -1;
                Guid iid = typeof(IAudioEndpointVolume).GUID;
                hr = dev.Activate(ref iid, 23, IntPtr.Zero, out pVol);
                if (hr != 0 || pVol == IntPtr.Zero) return hr != 0 ? hr : -1;
                vol = (IAudioEndpointVolume)Marshal.GetObjectForIUnknown(pVol);
                Guid ctx = Guid.Empty;
                return vol.SetMute(mute, ref ctx);
            }
            catch { return -1; }
            finally
            {
                if (vol != null) Marshal.ReleaseComObject(vol);
                if (pVol != IntPtr.Zero) Marshal.Release(pVol);
                if (dev != null) Marshal.ReleaseComObject(dev);
                if (en != null) Marshal.ReleaseComObject(en);
            }
        }

        private static int GetMicMuteRaw(string id, out bool mute)
        {
            mute = false;
            IMMDeviceEnumerator en = null;
            IMMDevice dev = null;
            IntPtr pVol = IntPtr.Zero;
            IAudioEndpointVolume vol = null;
            try
            {
                en = (IMMDeviceEnumerator)new MMDeviceEnumerator();
                int hr = en.GetDevice(id, out dev);
                if (hr != 0 || dev == null) return hr != 0 ? hr : -1;
                Guid iid = typeof(IAudioEndpointVolume).GUID;
                hr = dev.Activate(ref iid, 23, IntPtr.Zero, out pVol);
                if (hr != 0 || pVol == IntPtr.Zero) return hr != 0 ? hr : -1;
                vol = (IAudioEndpointVolume)Marshal.GetObjectForIUnknown(pVol);
                return vol.GetMute(out mute);
            }
            catch { return -1; }
            finally
            {
                if (vol != null) Marshal.ReleaseComObject(vol);
                if (pVol != IntPtr.Zero) Marshal.Release(pVol);
                if (dev != null) Marshal.ReleaseComObject(dev);
                if (en != null) Marshal.ReleaseComObject(en);
            }
        }

        // 返回 "already" / "unmuted" / "失败原因"
        public static string EnsureMicUnmuted(string id)
        {
            bool muted;
            int hr = GetMicMuteRaw(id, out muted);
            if (hr != 0) return "读取静音状态失败(0x" + hr.ToString("X8") + ")";
            if (!muted) return "already";
            hr = SetMicMuteRaw(id, false);
            if (hr != 0) return "取消静音失败(0x" + hr.ToString("X8") + ")";
            return "unmuted";
        }

        public static string GetMicMuteText(string id)
        {
            bool muted;
            int hr = GetMicMuteRaw(id, out muted);
            if (hr != 0) return "未知";
            return muted ? "已静音" : "已开启";
        }

        // ---------- 耳机麦克风卡片：音量/静音读写（只在点击/拖动时调用） ----------
        private static int SetMicVolumeRaw(string id, float scalar)
        {
            IMMDeviceEnumerator en = null;
            IMMDevice dev = null;
            IntPtr pVol = IntPtr.Zero;
            IAudioEndpointVolume vol = null;
            try
            {
                en = (IMMDeviceEnumerator)new MMDeviceEnumerator();
                int hr = en.GetDevice(id, out dev);
                if (hr != 0 || dev == null) return hr != 0 ? hr : -1;
                Guid iid = typeof(IAudioEndpointVolume).GUID;
                hr = dev.Activate(ref iid, 23, IntPtr.Zero, out pVol);
                if (hr != 0 || pVol == IntPtr.Zero) return hr != 0 ? hr : -1;
                vol = (IAudioEndpointVolume)Marshal.GetObjectForIUnknown(pVol);
                Guid ctx = Guid.Empty;
                return vol.SetMasterVolumeLevelScalar(scalar, ref ctx);
            }
            catch { return -1; }
            finally
            {
                if (vol != null) Marshal.ReleaseComObject(vol);
                if (pVol != IntPtr.Zero) Marshal.Release(pVol);
                if (dev != null) Marshal.ReleaseComObject(dev);
                if (en != null) Marshal.ReleaseComObject(en);
            }
        }

        private static int GetMicVolumeRaw(string id, out float scalar)
        {
            scalar = 0f;
            IMMDeviceEnumerator en = null;
            IMMDevice dev = null;
            IntPtr pVol = IntPtr.Zero;
            IAudioEndpointVolume vol = null;
            try
            {
                en = (IMMDeviceEnumerator)new MMDeviceEnumerator();
                int hr = en.GetDevice(id, out dev);
                if (hr != 0 || dev == null) return hr != 0 ? hr : -1;
                Guid iid = typeof(IAudioEndpointVolume).GUID;
                hr = dev.Activate(ref iid, 23, IntPtr.Zero, out pVol);
                if (hr != 0 || pVol == IntPtr.Zero) return hr != 0 ? hr : -1;
                vol = (IAudioEndpointVolume)Marshal.GetObjectForIUnknown(pVol);
                return vol.GetMasterVolumeLevelScalar(out scalar);
            }
            catch { return -1; }
            finally
            {
                if (vol != null) Marshal.ReleaseComObject(vol);
                if (pVol != IntPtr.Zero) Marshal.Release(pVol);
                if (dev != null) Marshal.ReleaseComObject(dev);
                if (en != null) Marshal.ReleaseComObject(en);
            }
        }

        public static int GetMicVolumePercent(string id, out int percent)
        {
            percent = 0;
            float sc;
            int hr = GetMicVolumeRaw(id, out sc);
            if (hr != 0) return hr;
            int p = (int)Math.Round(sc * 100f);
            if (p < 0) p = 0;
            if (p > 100) p = 100;
            percent = p;
            return 0;
        }

        public static int SetMicVolumePercent(string id, int percent)
        {
            if (percent < 0) percent = 0;
            if (percent > 100) percent = 100;
            return SetMicVolumeRaw(id, percent / 100f);
        }

        public static int GetMicMute(string id, out bool mute)
        {
            return GetMicMuteRaw(id, out mute);
        }

        public static int SetMicMute(string id, bool mute)
        {
            return SetMicMuteRaw(id, mute);
        }
    }

    // ========================= 耳机麦克风实时电平采集 =========================
    // 仅在主界面可见且当前默认录音设备是 MCHOSE 2.4G 麦克风时运行；
    // 用 winmm waveIn 开 16kHz/16bit/单声道小缓冲，轮询 DONE 标志算 RMS，不占独立线程。
    internal sealed class MicLevelMonitor : IDisposable
    {
        [StructLayout(LayoutKind.Sequential)]
        private struct WAVEFORMATEX
        {
            public ushort wFormatTag;
            public ushort nChannels;
            public uint nSamplesPerSec;
            public uint nAvgBytesPerSec;
            public ushort nBlockAlign;
            public ushort wBitsPerSample;
            public ushort cbSize;
        }

        [StructLayout(LayoutKind.Sequential)]
        private struct WAVEHDR
        {
            public IntPtr lpData;
            public uint dwBufferLength;
            public uint dwBytesRecorded;
            public IntPtr dwUser;
            public uint dwFlags;
            public uint dwLoops;
            public IntPtr lpNext;
            public IntPtr reserved;
        }

        [DllImport("winmm.dll")]
        private static extern int waveInOpen(out IntPtr hwi, UIntPtr deviceId, ref WAVEFORMATEX fmt, IntPtr callback, IntPtr instance, int flags);
        [DllImport("winmm.dll")]
        private static extern int waveInPrepareHeader(IntPtr hwi, IntPtr hdr, uint size);
        [DllImport("winmm.dll")]
        private static extern int waveInUnprepareHeader(IntPtr hwi, IntPtr hdr, uint size);
        [DllImport("winmm.dll")]
        private static extern int waveInAddBuffer(IntPtr hwi, IntPtr hdr, uint size);
        [DllImport("winmm.dll")]
        private static extern int waveInStart(IntPtr hwi);
        [DllImport("winmm.dll")]
        private static extern int waveInStop(IntPtr hwi);
        [DllImport("winmm.dll")]
        private static extern int waveInReset(IntPtr hwi);
        [DllImport("winmm.dll")]
        private static extern int waveInClose(IntPtr hwi);

        private const int BufSamples = 800;          // 50ms @ 16kHz mono 16bit
        private const int BufBytes = BufSamples * 2;
        private const uint WHDR_DONE = 0x00000001;

        private IntPtr _hwi = IntPtr.Zero;
        private IntPtr _hdrs = IntPtr.Zero;
        private readonly IntPtr[] _data = new IntPtr[2];
        private readonly IntPtr[] _hdrPtr = new IntPtr[2];
        private readonly bool[] _prepared = new bool[2];
        private readonly byte[] _readBuf = new byte[BufBytes];
        private int _hdrSize;

        public bool IsRunning { get { return _hwi != IntPtr.Zero; } }
        public int LastError = 0;

        public bool Start()
        {
            Stop();
            LastError = 0;
            try
            {
                WAVEFORMATEX fmt = new WAVEFORMATEX();
                fmt.wFormatTag = 1;
                fmt.nChannels = 1;
                fmt.nSamplesPerSec = 16000;
                fmt.wBitsPerSample = 16;
                fmt.nBlockAlign = 2;
                fmt.nAvgBytesPerSec = 32000;
                IntPtr h;
                int r = waveInOpen(out h, new UIntPtr(0xFFFFFFFF), ref fmt, IntPtr.Zero, IntPtr.Zero, 0); // WAVE_MAPPER, CALLBACK_NULL
                if (r != 0 || h == IntPtr.Zero) { LastError = r != 0 ? r : -1; return false; }
                _hwi = h;
                _hdrSize = Marshal.SizeOf(typeof(WAVEHDR));
                _hdrs = Marshal.AllocHGlobal(_hdrSize * 2);
                for (int i = 0; i < 2; i++)
                {
                    _data[i] = Marshal.AllocHGlobal(BufBytes);
                    _hdrPtr[i] = new IntPtr(_hdrs.ToInt64() + _hdrSize * i);
                    WAVEHDR hdr = new WAVEHDR();
                    hdr.lpData = _data[i];
                    hdr.dwBufferLength = BufBytes;
                    Marshal.StructureToPtr(hdr, _hdrPtr[i], false);
                    r = waveInPrepareHeader(_hwi, _hdrPtr[i], (uint)_hdrSize);
                    if (r != 0) { LastError = r; Stop(); return false; }
                    _prepared[i] = true;
                    r = waveInAddBuffer(_hwi, _hdrPtr[i], (uint)_hdrSize);
                    if (r != 0) { LastError = r; Stop(); return false; }
                }
                r = waveInStart(_hwi);
                if (r != 0) { LastError = r; Stop(); return false; }
                return true;
            }
            catch
            {
                LastError = -1;
                Stop();
                return false;
            }
        }

        public void Stop()
        {
            try
            {
                if (_hwi != IntPtr.Zero)
                {
                    waveInStop(_hwi);
                    waveInReset(_hwi);
                    for (int i = 0; i < 2; i++)
                    {
                        if (_prepared[i] && _hdrPtr[i] != IntPtr.Zero)
                            waveInUnprepareHeader(_hwi, _hdrPtr[i], (uint)_hdrSize);
                        _prepared[i] = false;
                    }
                    waveInClose(_hwi);
                }
            }
            catch { }
            finally
            {
                _hwi = IntPtr.Zero;
                for (int i = 0; i < 2; i++)
                {
                    if (_data[i] != IntPtr.Zero) { try { Marshal.FreeHGlobal(_data[i]); } catch { } _data[i] = IntPtr.Zero; }
                    _hdrPtr[i] = IntPtr.Zero;
                    _prepared[i] = false;
                }
                if (_hdrs != IntPtr.Zero) { try { Marshal.FreeHGlobal(_hdrs); } catch { } _hdrs = IntPtr.Zero; }
            }
        }

        // 取走已完成缓冲并重新入队；有数据返回 true，level01 为按 dB 映射并限幅后的 0~1
        public bool Poll(out float level01)
        {
            level01 = 0f;
            if (_hwi == IntPtr.Zero || _hdrs == IntPtr.Zero) return false;
            bool got = false;
            double sumSq = 0;
            long total = 0;
            try
            {
                for (int i = 0; i < 2; i++)
                {
                    if (_hdrPtr[i] == IntPtr.Zero) continue;
                    WAVEHDR hdr = (WAVEHDR)Marshal.PtrToStructure(_hdrPtr[i], typeof(WAVEHDR));
                    if ((hdr.dwFlags & WHDR_DONE) == 0) continue;
                    long n = hdr.dwBytesRecorded / 2;
                    long max = hdr.dwBufferLength / 2;
                    if (n > max) n = max;
                    if (n > BufSamples) n = BufSamples;
                    if (n > 0)
                    {
                        Marshal.Copy(hdr.lpData, _readBuf, 0, (int)(n * 2));
                        for (long k = 0; k < n; k++)
                        {
                            short s = (short)(_readBuf[k * 2] | (_readBuf[k * 2 + 1] << 8));
                            double v = s / 32768.0;
                            sumSq += v * v;
                        }
                    }
                    total += n;
                    hdr.dwFlags &= ~WHDR_DONE;   // 只清除 DONE，保留 WHDR_PREPARED，否则重新入队会报 WAVERR_UNPREPARED
                    hdr.dwBytesRecorded = 0;
                    hdr.dwLoops = 0;
                    Marshal.StructureToPtr(hdr, _hdrPtr[i], false);
                    int r = waveInAddBuffer(_hwi, _hdrPtr[i], (uint)_hdrSize);
                    if (r != 0) LastError = r;
                    got = true;
                }
            }
            catch { return false; }
            if (!got || total <= 0) return got;
            double rms = Math.Sqrt(sumSq / total);
            if (rms <= 0.00001) { level01 = 0f; return true; }
            double db = 20.0 * Math.Log10(rms);
            double norm = (db + 60.0) / 60.0;   // -60dBFS ~ 0dBFS 映射到 0~1
            if (norm < 0) norm = 0;
            if (norm > 1) norm = 1;
            level01 = (float)norm;
            return true;
        }

        public void Dispose()
        {
            Stop();
        }
    }

    // ========================= 手机蓝牙音频（A2DP Sink） =========================
    // 用 Windows 自带的 Windows.Media.Audio.AudioPlaybackConnection 把已配对手机的蓝牙音频
    // 接到电脑上。本地 csc 没有完整 WinRT 元数据，所以通过反射调用，不增加系统 SDK 依赖。
    internal sealed class PhoneDevice
    {
        public string Id = "";
        public string Name = "";
        public override string ToString() { return Name; }
    }

    internal static class WinRtPhone
    {
        public static bool Supported()
        {
            try
            {
                return Type.GetType("Windows.Media.Audio.AudioPlaybackConnection, Windows.Media.Audio, ContentType=WindowsRuntime", false) != null
                    && Type.GetType("Windows.Devices.Enumeration.DeviceInformation, Windows.Devices.Enumeration, ContentType=WindowsRuntime", false) != null;
            }
            catch { return false; }
        }

        private static Type FindType(string name, string ns)
        {
            return Type.GetType(ns + "." + name + ", " + ns + ", ContentType=WindowsRuntime", false);
        }

        private static MethodInfo PickMethod(Type t, string name, BindingFlags flags, object[] args)
        {
            int n = args == null ? 0 : args.Length;
            foreach (MethodInfo m in t.GetMethods(flags))
            {
                if (m.Name != name) continue;
                ParameterInfo[] ps = m.GetParameters();
                if (ps.Length != n) continue;
                bool ok = true;
                for (int i = 0; i < n; i++)
                {
                    if (args[i] == null) continue;
                    if (!ps[i].ParameterType.IsInstanceOfType(args[i])) { ok = false; break; }
                }
                if (ok) return m;
            }
            return null;
        }

        private static object InvokeStatic(Type t, string name, object[] args)
        {
            MethodInfo m = PickMethod(t, name, BindingFlags.Public | BindingFlags.Static, args);
            if (m == null) throw new MissingMethodException(t.Name, name);
            try { return m.Invoke(null, args); }
            catch (TargetInvocationException ex) { throw ex.InnerException ?? ex; }
        }

        private static object Invoke(object obj, string name, object[] args)
        {
            MethodInfo m = PickMethod(obj.GetType(), name, BindingFlags.Public | BindingFlags.Instance, args);
            if (m == null) throw new MissingMethodException(obj.GetType().Name, name);
            try { return m.Invoke(obj, args); }
            catch (TargetInvocationException ex) { throw ex.InnerException ?? ex; }
        }

        private static object Prop(object obj, string name)
        {
            PropertyInfo p = obj.GetType().GetProperty(name, BindingFlags.Public | BindingFlags.Instance);
            if (p == null) throw new MissingMemberException(obj.GetType().Name, name);
            return p.GetValue(obj, null);
        }

        public static List<PhoneDevice> ListDevices(out string error)
        {
            error = "";
            List<PhoneDevice> list = new List<PhoneDevice>();
            try
            {
                Type apc = FindType("AudioPlaybackConnection", "Windows.Media.Audio");
                Type di = FindType("DeviceInformation", "Windows.Devices.Enumeration");
                Type coll = FindType("DeviceInformationCollection", "Windows.Devices.Enumeration");
                if (apc == null || di == null || coll == null) { error = "当前系统不支持（需要 Windows 10 2004 及以上）"; return list; }
                string selector = (string)InvokeStatic(apc, "GetDeviceSelector", null);
                object op = InvokeStatic(di, "FindAllAsync", new object[] { selector });
                object result = WaitOperation(op, coll, 8000);
                if (result == null) { error = "枚举手机蓝牙音频设备超时"; return list; }
                System.Collections.IEnumerable en = result as System.Collections.IEnumerable;
                if (en != null)
                {
                    foreach (object o in en)
                    {
                        PhoneDevice d = FromDevice(o);
                        if (d != null && d.Id.Length > 0) list.Add(d);
                    }
                }
                else
                {
                    // 兜底：部分投影下集合不暴露 IEnumerable，改走 Count / GetAt
                    object cnt = Prop(result, "Count");
                    int n = cnt == null ? 0 : Convert.ToInt32(cnt);
                    for (int i = 0; i < n; i++)
                    {
                        object o = Invoke(result, "GetAt", new object[] { (uint)i });
                        PhoneDevice d = FromDevice(o);
                        if (d != null && d.Id.Length > 0) list.Add(d);
                    }
                }
                list.Sort(delegate (PhoneDevice a, PhoneDevice b) { return string.Compare(a.Name, b.Name, StringComparison.CurrentCultureIgnoreCase); });
            }
            catch (Exception ex) { error = "枚举设备失败：" + ShortError(ex); }
            return list;
        }

        private static PhoneDevice FromDevice(object o)
        {
            if (o == null) return null;
            try
            {
                PhoneDevice d = new PhoneDevice();
                object id = Prop(o, "Id");
                object nm = Prop(o, "Name");
                d.Id = id == null ? "" : id.ToString();
                d.Name = nm == null ? "" : nm.ToString();
                return d;
            }
            catch { return null; }
        }

        private static object WaitOperation(object op, Type resultType, int timeoutMs)
        {
            if (op == null) return null;
            MethodInfo asTask = null;
            foreach (MethodInfo m in typeof(System.WindowsRuntimeSystemExtensions).GetMethods(BindingFlags.Public | BindingFlags.Static))
            {
                if (m.Name != "AsTask" || !m.IsGenericMethodDefinition) continue;
                if (m.GetGenericArguments().Length != 1) continue;
                ParameterInfo[] ps = m.GetParameters();
                if (ps.Length != 1) continue;
                if (ps[0].ParameterType.Name.StartsWith("IAsyncOperation`1")) { asTask = m; break; }
            }
            if (asTask == null) throw new MissingMethodException("AsTask(IAsyncOperation<T>)");
            MethodInfo closed = asTask.MakeGenericMethod(resultType);
            Task task = (Task)closed.Invoke(null, new object[] { op });
            if (!task.Wait(timeoutMs)) throw new TimeoutException("等待系统响应超时");
            return task.GetType().GetProperty("Result").GetValue(task, null);
        }

        public static string ShortError(Exception ex)
        {
            if (ex == null) return "未知错误";
            string m = ex.Message;
            if (string.IsNullOrEmpty(m)) m = ex.GetType().Name;
            return m;
        }

        // 连接手机音频。成功放 conn，失败返回中文原因。
        public static bool OpenConnection(string deviceId, out object conn, out string error)
        {
            conn = null;
            error = "";
            try
            {
                Type apc = FindType("AudioPlaybackConnection", "Windows.Media.Audio");
                if (apc == null) { error = "系统不支持手机音频连接"; return false; }
                object c = InvokeStatic(apc, "TryCreateFromId", new object[] { deviceId });
                if (c == null) { error = "无法创建设备连接（手机可能已取消配对）"; return false; }
                try
                {
                    Invoke(c, "Start", null);
                    object res = Invoke(c, "Open", null);
                    string st = res == null ? "UnknownFailure" : Convert.ToString(Prop(res, "Status"));
                    if (st == "Success" || st == "0")
                    {
                        conn = c;
                        return true;
                    }
                    if (st == "RequestTimedOut" || st == "1") error = "连接超时（手机未响应）";
                    else if (st == "DeniedBySystem" || st == "2") error = "系统拒绝（可能蓝牙未开启或被其它程序占用）";
                    else error = "连接失败（UnknownFailure）";
                }
                finally
                {
                    if (conn == null) CloseConnection(c);
                }
                return false;
            }
            catch (Exception ex)
            {
                error = ShortError(ex);
                return false;
            }
        }

        public static void CloseConnection(object conn)
        {
            if (conn == null) return;
            try
            {
                IDisposable d = conn as IDisposable;
                if (d != null) { d.Dispose(); return; }
                MethodInfo m = conn.GetType().GetMethod("Dispose", BindingFlags.Public | BindingFlags.Instance);
                if (m != null) m.Invoke(conn, null);
            }
            catch { }
        }

        public static string ConnectionState(object conn)
        {
            if (conn == null) return "Closed";
            try { return Convert.ToString(Prop(conn, "State")); }
            catch { return "Closed"; }
        }
    }

    // 检测已选手机的经典蓝牙是否处于连接状态（只读取，不发起连接/查询）。
    // 用系统自带的 bthprops.cpl，避免额外依赖；每次只枚举已记住设备，开销很小。
    internal static class PhoneBt
    {
        [StructLayout(LayoutKind.Sequential)]
        private struct SEARCH_PARAMS
        {
            public int dwSize;
            public int fReturnAuthenticated;
            public int fReturnRemembered;
            public int fReturnUnknown;
            public int fReturnConnected;
            public int fIssueInquiry;
            public byte cTimeoutMultiplier;
            public IntPtr hRadio;
        }

        [StructLayout(LayoutKind.Sequential)]
        private struct SYSTEMTIME_X
        {
            public ushort wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
        }

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        private struct DEVICE_INFO
        {
            public int dwSize;
            public ulong Address;
            public uint ulClassofDevice;
            public int fConnected;
            public int fRemembered;
            public int fAuthenticated;
            public SYSTEMTIME_X stLastSeen;
            public SYSTEMTIME_X stLastUsed;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 248)]
            public string szName;
        }

        [DllImport("bthprops.cpl", CharSet = CharSet.Unicode, SetLastError = true)]
        private static extern IntPtr BluetoothFindFirstDevice(ref SEARCH_PARAMS p, ref DEVICE_INFO i);

        [DllImport("bthprops.cpl", CharSet = CharSet.Unicode, SetLastError = true)]
        private static extern bool BluetoothFindNextDevice(IntPtr h, ref DEVICE_INFO i);

        [DllImport("bthprops.cpl", SetLastError = true)]
        private static extern bool BluetoothFindDeviceClose(IntPtr h);

        private static int HexVal(char c)
        {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        }

        private static bool ParseHex12At(string s, int start, out ulong addr)
        {
            addr = 0;
            if (start < 0 || start + 12 > s.Length) return false;
            if (start > 0 && HexVal(s[start - 1]) >= 0) return false;
            if (start + 12 < s.Length && HexVal(s[start + 12]) >= 0) return false;
            for (int i = 0; i < 12; i++)
            {
                int v = HexVal(s[start + i]);
                if (v < 0) return false;
                addr = (addr << 4) | (ulong)(uint)v;
            }
            return true;
        }

        // 从 AudioPlaybackConnection 的设备 ID 中解析蓝牙地址（12 位十六进制）
        public static bool TryParseAddress(string deviceId, out ulong addr)
        {
            addr = 0;
            if (string.IsNullOrEmpty(deviceId)) return false;
            int p = deviceId.IndexOf("&0&", StringComparison.OrdinalIgnoreCase);
            if (p >= 0 && ParseHex12At(deviceId, p + 3, out addr)) return true;
            for (int i = 0; i + 12 <= deviceId.Length; i++)
            {
                if (HexVal(deviceId[i]) < 0) continue;
                if (ParseHex12At(deviceId, i, out addr)) return true;
            }
            return false;
        }

        public static bool IsConnected(string deviceId)
        {
            ulong addr;
            if (!TryParseAddress(deviceId, out addr)) return false;
            try
            {
                SEARCH_PARAMS sp = new SEARCH_PARAMS();
                sp.dwSize = Marshal.SizeOf(typeof(SEARCH_PARAMS));
                sp.fReturnAuthenticated = 1;
                sp.fReturnRemembered = 1;
                sp.fReturnUnknown = 0;
                sp.fReturnConnected = 1;
                sp.fIssueInquiry = 0;
                DEVICE_INFO info = new DEVICE_INFO();
                info.dwSize = Marshal.SizeOf(typeof(DEVICE_INFO));
                info.szName = "";
                IntPtr h = BluetoothFindFirstDevice(ref sp, ref info);
                if (h == IntPtr.Zero) return false;
                try
                {
                    do
                    {
                        if (info.Address == addr) return info.fConnected != 0;
                    } while (BluetoothFindNextDevice(h, ref info));
                    return false;
                }
                finally
                {
                    BluetoothFindDeviceClose(h);
                }
            }
            catch { return false; }
        }
    }

    internal sealed class PhoneAudio
    {
        public const int StOff = 0;
        public const int StConnecting = 1;
        public const int StConnected = 2;
        public const int StError = 3;
        public const int StUnsupported = 4;
        public const int StPaused = 5;

        public volatile int Status = StOff;
        public volatile string Detail = "";
        public volatile string DeviceName = "";

        private readonly Action<string> _log;
        private readonly Action _changed;
        private readonly AutoResetEvent _wake = new AutoResetEvent(false);
        private Thread _thread;
        private volatile bool _stop;
        private volatile bool _auto, _offlineDisconnect, _headset, _paused, _reconnectOnce;
        private volatile string _devId = "", _devName = "";
        private int _cfgVer;

        private int _reqConnect, _reqDisconnect;

        public PhoneAudio(Action<string> log, Action changed)
        {
            _log = log;
            _changed = changed;
        }

        public bool IsConnected { get { return Status == StConnected; } }

        public void Configure(bool auto, string devId, string devName, bool offlineDisconnect, bool paused, bool reconnectOnce)
        {
            bool coreChanged = (_auto != auto) || (_devId != (devId ?? "")) || (_paused != paused);
            _auto = auto;
            _devId = devId ?? "";
            _devName = devName ?? "";
            _offlineDisconnect = offlineDisconnect;
            _paused = paused;
            _reconnectOnce = reconnectOnce;
            if (coreChanged) Interlocked.Increment(ref _cfgVer);
            _wake.Set();
        }

        public void SetHeadsetReady(bool ready)
        {
            if (_headset == ready) return;
            _headset = ready;
            _wake.Set();
        }

        public void RequestConnect()
        {
            Interlocked.Exchange(ref _reqDisconnect, 0);
            Interlocked.Exchange(ref _reqConnect, 1);
            _wake.Set();
        }

        public void RequestDisconnect()
        {
            Interlocked.Exchange(ref _reqConnect, 0);
            Interlocked.Exchange(ref _reqDisconnect, 1);
            _wake.Set();
        }

        public void Start()
        {
            if (_thread != null) return;
            _stop = false;
            _thread = new Thread(Worker);
            _thread.IsBackground = true;
            _thread.Name = "PhoneAudio";
            _thread.Start();
        }

        public void Stop()
        {
            _stop = true;
            _wake.Set();
            Thread t = _thread;
            if (t != null) t.Join(1600);
            _thread = null;
        }

        private void Publish(int st, string detail, string devName)
        {
            bool ch = Status != st || Detail != detail || DeviceName != devName;
            Status = st;
            Detail = detail ?? "";
            DeviceName = devName ?? "";
            if (ch && _changed != null) { try { _changed(); } catch { } }
        }

        private void Log(string m)
        {
            if (_log != null) { try { _log("[手机音频] " + m); } catch { } }
        }

        private void Worker()
        {
            int seenCfg = -1;
            bool seenHeadset = false, seenPaused = false;
            object conn = null;
            int attempts = 0;
            DateTime nextAt = DateTime.MinValue;
            bool exhausted = false, suppressed = false, manual = false;
            int reconnectStage = 0;   // 0=无 1=等待自动断开 2=等待自动重连
            DateTime reconnectAt = DateTime.MinValue;
            bool reconnectDone = false;
            bool btWait = false, btNeedDrop = false;
            bool unsupported = !WinRtPhone.Supported();
            if (unsupported) Publish(StUnsupported, "当前系统不支持（需要 Windows 10 2004 及以上）", _devName);

            while (!_stop)
            {
                try
                {
                    // 1) 配置变更：核心项（自动开关/设备/暂停）变化时断开，按新配置重来
                    int cfg = _cfgVer;
                    if (seenCfg < 0) seenCfg = cfg;
                    else if (cfg != seenCfg)
                    {
                        seenCfg = cfg;
                        if (conn != null) { WinRtPhone.CloseConnection(conn); conn = null; Log("设置已变更，已断开手机音频"); }
                        attempts = 0; nextAt = DateTime.MinValue; exhausted = false; suppressed = false; manual = false;
                        reconnectStage = 0; reconnectDone = false; btWait = false; btNeedDrop = false;
                    }

                    // 2) 手动请求
                    if (Interlocked.Exchange(ref _reqDisconnect, 0) != 0)
                    {
                        if (conn != null) { WinRtPhone.CloseConnection(conn); conn = null; }
                        manual = false; suppressed = true; exhausted = false; attempts = 0; nextAt = DateTime.MinValue;
                        reconnectStage = 0; btWait = false; btNeedDrop = false; reconnectDone = true;
                        Publish(StOff, "已手动断开", _devName);
                        Log("已手动断开");
                    }
                    if (Interlocked.Exchange(ref _reqConnect, 0) != 0)
                    {
                        if (unsupported) { Publish(StUnsupported, "当前系统不支持（需要 Windows 10 2004 及以上）", _devName); }
                        else if (_devId.Length == 0) { Publish(StError, "请先选择手机设备", _devName); }
                        else if (!_headset) { Publish(StError, "请先连接耳机", _devName); }
                        else if (conn == null)
                        {
                            manual = true; suppressed = false; exhausted = false; attempts = 0; nextAt = DateTime.MinValue;
                            reconnectStage = 0; btWait = false; btNeedDrop = false; reconnectDone = true;
                            Log("手动连接手机音频");
                        }
                    }

                    // 3) 耳机状态变化（上线/下线）
                    if (_headset != seenHeadset)
                    {
                        seenHeadset = _headset;
                        attempts = 0; nextAt = DateTime.MinValue; exhausted = false; suppressed = false; manual = false;
                        reconnectStage = 0; reconnectDone = false; btWait = false; btNeedDrop = false;
                        if (_headset && conn == null) Log("耳机已就绪，准备连接手机音频");
                    }
                    if (_paused != seenPaused)
                    {
                        seenPaused = _paused;
                        attempts = 0; nextAt = DateTime.MinValue; exhausted = false;
                        reconnectStage = 0; reconnectDone = false; btWait = false; btNeedDrop = false;
                    }

                    if (unsupported)
                    {
                        if (conn != null) { WinRtPhone.CloseConnection(conn); conn = null; }
                        reconnectStage = 0; btWait = false; btNeedDrop = false;
                        Publish(StUnsupported, "当前系统不支持（需要 Windows 10 2004 及以上）", _devName);
                        _wake.WaitOne(200);
                        continue;
                    }

                    if (_paused)
                    {
                        if (conn != null) { WinRtPhone.CloseConnection(conn); conn = null; Log("监控已暂停，已断开手机音频"); }
                        reconnectStage = 0; btWait = false; btNeedDrop = false;
                        Publish(StPaused, "监控已暂停", _devName);
                        _wake.WaitOne(150);
                        continue;
                    }

                    string devId = _devId;
                    string devName = string.IsNullOrEmpty(_devName) ? "已选手机" : _devName;

                    // 4) 耳机未就绪：默认断开；关闭“断开时同步断开”时只保留已有连接，不再新连
                    if (!_headset)
                    {
                        reconnectStage = 0; btWait = false; btNeedDrop = false;
                        if (_offlineDisconnect)
                        {
                            if (conn != null) { WinRtPhone.CloseConnection(conn); conn = null; Log("耳机已断开，已断开手机音频"); }
                            Publish(StOff, "等待耳机连接", devName);
                            attempts = 0; nextAt = DateTime.MinValue; exhausted = false; suppressed = false; manual = false;
                            reconnectDone = false;
                        }
                        else
                        {
                            if (conn != null)
                            {
                                if (WinRtPhone.ConnectionState(conn) == "Opened" || WinRtPhone.ConnectionState(conn) == "1")
                                {
                                    Publish(StConnected, "已保留连接（耳机未连接）", devName);
                                }
                                else
                                {
                                    WinRtPhone.CloseConnection(conn); conn = null;
                                    Publish(StOff, "等待耳机连接", devName);
                                }
                            }
                            else Publish(StOff, "等待耳机连接", devName);
                        }
                        _wake.WaitOne(200);
                        continue;
                    }

                    bool autoWanted = _auto && devId.Length > 0 && !suppressed && !exhausted;
                    bool manualWanted = manual && devId.Length > 0 && !exhausted;
                    bool should = autoWanted || manualWanted;

                    // 5) 不需要连接就断开（例如关闭自动、手动断开、未选设备）
                    if (!should)
                    {
                        reconnectStage = 0; btWait = false; btNeedDrop = false;
                        if (conn != null) { WinRtPhone.CloseConnection(conn); conn = null; Log("已断开手机音频"); }
                        if (_auto && devId.Length == 0) Publish(StOff, "未选择手机设备", devName);
                        else if (suppressed) Publish(StOff, "已手动断开", devName);
                        else if (exhausted) { /* 保持上次错误状态 */ }
                        else Publish(StOff, "未启用（勾选自动连接或点“立即连接”）", devName);
                        _wake.WaitOne(150);
                        continue;
                    }

                    // 5.1) 用户中途关闭“首次连接后自动重连”时，取消尚未执行的断开
                    if (reconnectStage == 1 && !_reconnectOnce) reconnectStage = 0;

                    // 5.2) 首次连接成功后的自动断开重连（只对自动连接、每个耳机周期只做一次）
                    if (reconnectStage == 1 && conn != null)
                    {
                        string cst = WinRtPhone.ConnectionState(conn);
                        if (cst != "Opened" && cst != "1")
                        {
                            reconnectStage = 0; reconnectDone = false;   // 自然断开，交给后面常规断线重连
                        }
                        else if (DateTime.UtcNow < reconnectAt)
                        {
                            Publish(StConnected, "准备自动重连（修复首次无声）…", devName);
                            _wake.WaitOne(100);
                            continue;
                        }
                        else
                        {
                            WinRtPhone.CloseConnection(conn); conn = null;
                            reconnectStage = 2; reconnectAt = DateTime.UtcNow.AddMilliseconds(1500);
                            Log("首次连接后自动重连：已断开，约 1.5 秒后重新连接");
                            Publish(StConnecting, "正在自动重连（修复首次无声）…", devName);
                            _wake.WaitOne(100);
                            continue;
                        }
                    }
                    if (reconnectStage == 2)
                    {
                        if (DateTime.UtcNow < reconnectAt)
                        {
                            Publish(StConnecting, "正在自动重连（修复首次无声）…", devName);
                            _wake.WaitOne(100);
                            continue;
                        }
                        reconnectStage = 0;
                        attempts = 0; exhausted = false; nextAt = DateTime.MinValue; manual = false;
                        Log("开始自动重连手机音频");
                    }

                    // 5.3) 等待检测到手机蓝牙连接（耳机保持连接、自动连接开启时）
                    if (btWait && conn == null)
                    {
                        bool btOn = PhoneBt.IsConnected(devId);
                        if (btOn && !btNeedDrop)
                        {
                            btWait = false; attempts = 0; exhausted = false; nextAt = DateTime.MinValue; manual = false;
                            Log("检测到手机蓝牙已连接，自动连接手机音频");
                        }
                        else
                        {
                            if (!btOn)
                            {
                                if (btNeedDrop) Log("手机蓝牙已断开，等待重新连接后自动连接手机音频");
                                btNeedDrop = false;
                            }
                            Publish(StOff, btNeedDrop ? "连接失败，等待手机蓝牙重新连接…" : "等待手机蓝牙连接…", devName);
                            _wake.WaitOne(800);
                            continue;
                        }
                    }

                    // 6) 已有连接：检查是否仍处于打开状态
                    if (conn != null)
                    {
                        string st = WinRtPhone.ConnectionState(conn);
                        if (st == "Opened" || st == "1")
                        {
                            reconnectStage = 0;
                            Publish(StConnected, devName, devName);
                            _wake.WaitOne(120);
                            continue;
                        }
                        WinRtPhone.CloseConnection(conn); conn = null;
                        Log("手机音频连接已断开");
                        attempts = 0; exhausted = false; nextAt = DateTime.UtcNow.AddSeconds(2);
                        reconnectStage = 0;
                        Publish(StOff, "连接已断开，2 秒后重连", devName);
                        _wake.WaitOne(120);
                        continue;
                    }

                    // 7) 到达重试时间再尝试
                    DateTime now = DateTime.UtcNow;
                    if (now < nextAt)
                    {
                        int remain = (int)Math.Ceiling((nextAt - now).TotalSeconds);
                        Publish(StError, "连接失败，约 " + remain + " 秒后重试", devName);
                        _wake.WaitOne(100);
                        continue;
                    }

                    attempts++;
                    Publish(StConnecting, "正在连接 " + devName, devName);
                    if (attempts == 1) Log("开始连接：" + devName);
                    else Log("第 " + attempts + " 次尝试连接：" + devName);

                    object c = null;
                    string err = "";
                    bool ok = false;
                    try { ok = WinRtPhone.OpenConnection(devId, out c, out err); }
                    catch (Exception ex) { err = WinRtPhone.ShortError(ex); }

                    if (_stop)
                    {
                        if (c != null) WinRtPhone.CloseConnection(c);
                        break;
                    }
                    if (ok)
                    {
                        conn = c; attempts = 0; exhausted = false; nextAt = DateTime.MinValue;
                        Publish(StConnected, devName, devName);
                        Log("已连接：" + devName);
                        if (_reconnectOnce && !manual && !reconnectDone)
                        {
                            reconnectDone = true;
                            reconnectStage = 1;
                            reconnectAt = DateTime.UtcNow.AddMilliseconds(900);
                            Log("首次连接成功，约 1 秒后自动断开重连一次（修复首次无声）");
                        }
                    }
                    else
                    {
                        if (c != null) WinRtPhone.CloseConnection(c);
                        if (string.IsNullOrEmpty(err)) err = "未知错误";
                        Log("连接失败：" + err + "（第 " + attempts + "/3 次）");
                        if (attempts < 3)
                        {
                            nextAt = DateTime.UtcNow.AddSeconds(2);
                            Publish(StError, err + "，2 秒后重试 (" + attempts + "/3)", devName);
                        }
                        else
                        {
                            bool wasManual = manual;
                            manual = false;
                            if (!wasManual && _auto && devId.Length > 0 && !suppressed)
                            {
                                bool btOn = PhoneBt.IsConnected(devId);
                                exhausted = false;
                                btWait = true; btNeedDrop = btOn; nextAt = DateTime.MinValue; reconnectStage = 0;
                                if (btOn)
                                {
                                    Publish(StOff, "连接失败，等待手机蓝牙重新连接…", devName);
                                    Log("已重试 3 次仍未成功，等待手机蓝牙断开并重新连接后自动重试");
                                }
                                else
                                {
                                    Publish(StOff, "等待手机蓝牙连接…", devName);
                                    Log("已重试 3 次仍未成功，等待检测到手机蓝牙连接后自动重试");
                                }
                            }
                            else
                            {
                                exhausted = true;
                                Publish(StError, err + "（已重试 3 次，停止自动重试）", devName);
                                Log("已重试 3 次仍未成功，停止自动重试；耳机关机重连或点“立即连接”可再次尝试");
                            }
                        }
                    }
                }
                catch (Exception ex)
                {
                    Log("后台异常：" + WinRtPhone.ShortError(ex));
                    if (conn != null) { WinRtPhone.CloseConnection(conn); conn = null; }
                    try { Publish(StError, "后台异常：" + WinRtPhone.ShortError(ex), _devName); } catch { }
                }
                _wake.WaitOne(120);
            }

            if (conn != null) { WinRtPhone.CloseConnection(conn); conn = null; }
            Publish(StOff, "", _devName);
        }
    }

    // ========================= 监控引擎 =========================
    internal class Engine
    {
        public const int Debounce = 2;

        public event Action<string> OnLog;
        public event Action OnState;
        public event Action<string> OnSwitched;

        public bool? Online = null;
        public bool? ReceiverOnline = null;
        public string LastSwitchTo = "";

        // ---- 电量（辅助信息，不参与在线判定/自动切换）----
        public const int BattErrNone = 0;
        public const int BattErrNoReply = 1;
        public const int BattErrPaused = 2;
        public const int BattErrOffline = 3;
        public const int BattErrUnsupported = 4;
        public volatile int BatteryPercent = -1;
        public volatile int BatteryStatus = -1;
        public volatile bool BatteryQuerying = false;
        public volatile int BatteryError = BattErrNone;
        private long _batteryUpdatedTicks;
        private long _batteryReq;
        private bool _batterySupported;
        private int _batteryFail;
        private readonly PhoneAudio _phone;

        public Engine()
        {
            _phone = new PhoneAudio(Log, Fire);
        }

        public PhoneAudio Phone { get { return _phone; } }

        public DateTime BatteryUpdatedAt
        {
            get
            {
                long t = Interlocked.Read(ref _batteryUpdatedTicks);
                return t <= 0 ? DateTime.MinValue : new DateTime(t);
            }
        }

        public static string BatteryStatusName(int st)
        {
            if (st == 2) return "使用中";
            if (st == 3) return "充电中";
            if (st == 4) return "已充满";
            if (st == 26) return "休眠";
            return "";
        }

        public void RequestBattery() { Interlocked.Exchange(ref _batteryReq, 1); }
        public void RefreshState() { Fire(); }

        private void SyncPhoneConfig()
        {
            _phone.Configure(Prefs.PhoneAudioAuto, Prefs.PhoneAudioDeviceId, Prefs.PhoneAudioDeviceName,
                Prefs.PhoneAudioDisconnectOffline, Prefs.PauseMonitor, Prefs.PhoneAudioReconnectOnce);
        }

        public void RefreshPhoneAudio()
        {
            SyncPhoneConfig();
            Fire();
        }

        public void RequestPhoneConnect() { _phone.RequestConnect(); }
        public void RequestPhoneDisconnect() { _phone.RequestDisconnect(); }

        private Thread _thread;
        private volatile bool _stop;
        private long _probe;
        private int _openFail;
        private DateTime _failAt, _okAt, _lastOkAt, _tJudge;

        // 刚插上接收器时，Windows 的音频端点可能还要过一会儿才注册进注册表。
        // 这期间切换到耳机会因为「找不到端点」失败，需要自动重试几秒。
        private const int OnlineRetryMs = 10000;
        private const int OnlineRetryStepMs = 300;
        private bool _onlinePending;
        private DateTime _onlineRetryAt, _onlineRetryUntil;
        private int _onlineRecheck;
        private bool _exitRestored;

        private void Log(string m) { Prefs.Log(m); if (OnLog != null) OnLog(m); }
        private void Fire() { if (OnState != null) OnState(); }

        public void RequestOnlineRecheck() { Interlocked.Exchange(ref _onlineRecheck, 1); }

        public void Start()
        {
            _stop = false;
            SyncPhoneConfig();
            _phone.Start();
            _thread = new Thread(Loop);
            _thread.IsBackground = true;
            _thread.Start();
        }

        public void Stop()
        {
            _stop = true;
            _phone.Stop();
            Thread t = _thread;
            if (t != null) t.Join(1500);
            if (!_exitRestored)
            {
                _exitRestored = true;
                try { RestoreDevices("退出程序"); } catch { }
            }
        }

        private long OpenProbe()
        {
            _batterySupported = false;
            foreach (string p in Hid.Paths())
            {
                long h = Hid.Open(p);
                if (h <= 0) continue;
                if (Hid.Caps(h).Contains("FF90"))
                {
                    // 只对 V9 PRO 的 291D:385D 发电量查询，别泛化到未知型号
                    _batterySupported = p.ToLower().Contains("pid_385d");
                    return h;
                }
                Hid.Close(h);
            }
            return 0;
        }

        private void UpdateBattery(int pct, int status)
        {
            BatteryPercent = (status == 26) ? -1 : pct;
            BatteryStatus = status;
            BatteryError = BattErrNone;
            BatteryQuerying = false;
            Interlocked.Exchange(ref _batteryUpdatedTicks, DateTime.Now.Ticks);
            Fire();
        }

        private void QueryBattery()
        {
            if (_probe <= 0) return;
            if (!_batterySupported) { BatteryError = BattErrUnsupported; BatteryQuerying = false; Fire(); return; }
            if (Online != true) { BatteryError = BattErrOffline; BatteryQuerying = false; Fire(); return; }
            BatteryQuerying = true;
            BatteryError = BattErrNone;
            Fire();
            Hid.WriteCmd(_probe, Hid.BatteryCmd, 120);
            string r = Hid.ReadBattery(_probe, 300);
            int bp, bs;
            if (Hid.TryParseBattery(r, out bp, out bs))
            {
                if (_batteryFail > 0) Log("电量查询已恢复");
                _batteryFail = 0;
                UpdateBattery(bp, bs);
            }
            else
            {
                _batteryFail++;
                BatteryError = BattErrNoReply;
                BatteryQuerying = false;
                if (_batteryFail == 1) Log("电量查询无应答（可能固件不支持或耳机休眠）");
                Fire();
            }
        }

        private void Loop()
        {
            int ok = 0, fail = 0, beat = 0;
            long lastBattTry = 0;
            int lastBattMin = -1;
            bool forceBatt = false;
            Log("监控线程启动");
            while (!_stop)
            {
                bool answered = false;
                bool wasOnline = false;
                int sleepMs = Prefs.PollMs;
                try
                {
                    if (Prefs.PauseMonitor)
                    {
                        SyncPhoneConfig();
                        if (Interlocked.Exchange(ref _batteryReq, 0) != 0)
                        {
                            BatteryQuerying = false;
                            BatteryError = BattErrPaused;
                            Fire();
                        }
                        Thread.Sleep(300);
                        continue;
                    }

                    if (_probe <= 0)
                    {
                        _probe = OpenProbe();
                        if (_probe <= 0)
                        {
                            _openFail++;
                            if (_openFail >= 5 && ReceiverOnline != false)
                            {
                                ReceiverOnline = false;
                                Online = false;
                                _onlinePending = false;
                                Log("接收器通道不可用（可能已拔出）");
                                Fire();
                                ApplyOffline("接收器不在");
                            }
                            Thread.Sleep(500);
                            continue;
                        }
                        _openFail = 0;
                        if (ReceiverOnline != true)
                        {
                            ReceiverOnline = true;
                            Log("探针通道已打开（接收器已连接）");
                            Fire();
                        }
                        else Log("探针通道已打开");
                    }

                    // 应答往返实测 0~2ms（预热 25ms）；首次 80ms、二次确认 140ms 足够，
                    // 二次确认比原来的 250ms 快一大截，仍能挡掉单次无线抖动
                    wasOnline = Online == true;
                    int readTo = (fail > 0) ? 100 : 50;
                    Hid.WriteCmd(_probe, Hid.ProbeCmd, 120);
                    string r = "TIMEOUT";
                    DateTime rdl = DateTime.UtcNow.AddMilliseconds(readTo);
                    // 探针读的时候可能混入耳机的 55 65 电量推送：解析掉继续等 55 11，不能当探针应答
                    for (int ri = 0; ri < 3; ri++)
                    {
                        int rem = (int)(rdl - DateTime.UtcNow).TotalMilliseconds;
                        if (rem < 0) rem = 0;
                        r = Hid.ReadIn(_probe, rem);
                        if (r.StartsWith("55 11")) break;
                        int sp, ss;
                        if (_batterySupported && Hid.TryParseBattery(r, out sp, out ss))
                        {
                            UpdateBattery(sp, ss);
                            rdl = DateTime.UtcNow.AddMilliseconds(Math.Max(30, readTo));
                            continue;
                        }
                        break;
                    }
                    answered = r.StartsWith("55 11");

                    if (answered) { if (ok == 0) _okAt = DateTime.Now; ok++; fail = 0; _lastOkAt = DateTime.Now; }
                    else { if (fail == 0) _failAt = DateTime.Now; fail++; ok = 0; }

                    if (r.StartsWith("ERR:"))
                    {
                        Hid.Close(_probe); _probe = 0;
                        _batterySupported = false;
                        Log("通道异常(" + r + ")，将重开");
                    }

                    if (Online == null)
                    {
                        if (ok >= Debounce)
                        {
                            Online = true; forceBatt = true; Log("初始状态：耳机已连接"); Fire();
                            if (!ApplyOnline("启动时已连接")) ScheduleOnlineRetry();
                        }
                        else if (fail >= Debounce)
                        {
                            Online = false; _onlinePending = false;
                            Log("初始状态：耳机未连接"); Fire(); ApplyOffline("启动时未连接");
                        }
                    }
                    else if (Online == true && fail >= Debounce)
                    {
                        int judge = (int)(DateTime.Now - _failAt).TotalMilliseconds;
                        int sinceOk = _lastOkAt == DateTime.MinValue ? -1 : (int)(DateTime.Now - _lastOkAt).TotalMilliseconds;
                        Online = false; _onlinePending = false;
                        BatteryQuerying = false;
                        Log("检测到耳机断开（判定 " + judge + " ms，距最后一次应答 " + sinceOk + " ms）");
                        Fire(); ApplyOffline("断连");
                    }
                    else if (Online == false && ok >= Debounce)
                    {
                        Online = true; forceBatt = true; Log("检测到耳机已连上（判定耗时 " + (int)(DateTime.Now - _okAt).TotalMilliseconds + " ms）"); Fire();
                        if (!ApplyOnline("重连")) ScheduleOnlineRetry();
                    }

                    TickOnlineRetry();

                    // 设置变更（例如刚打开麦克风联动）后立即按当前在线状态重新应用一次
                    if (Interlocked.Exchange(ref _onlineRecheck, 0) != 0 && Online == true && !Prefs.PauseMonitor)
                    {
                        if (!ApplyOnline("设置变更")) ScheduleOnlineRetry();
                    }

                    // ---- 电量轮询（串行复用探针句柄；失败/超时绝不影响断连判定）----
                    int battMin = Prefs.BatteryPollMin;
                    if (battMin != lastBattMin) { lastBattMin = battMin; lastBattTry = 0; }
                    bool manualBatt = Interlocked.Exchange(ref _batteryReq, 0) != 0;
                    if (manualBatt)
                    {
                        if (_probe <= 0) { BatteryQuerying = false; BatteryError = BattErrNoReply; Fire(); }
                        else if (!_batterySupported) { BatteryQuerying = false; BatteryError = BattErrUnsupported; Fire(); }
                        else if (Online != true) { BatteryQuerying = false; BatteryError = BattErrOffline; Fire(); }
                        else
                        {
                            lastBattTry = DateTime.UtcNow.Ticks;
                            forceBatt = false;
                            QueryBattery();
                        }
                    }
                    else if (battMin > 0 && Online == true && _probe > 0)
                    {
                        bool due = forceBatt || lastBattTry == 0 ||
                            (DateTime.UtcNow.Ticks - lastBattTry >= TimeSpan.FromMinutes(battMin).Ticks);
                        if (due)
                        {
                            forceBatt = false;
                            lastBattTry = DateTime.UtcNow.Ticks;
                            if (!_batterySupported)
                            {
                                BatteryQuerying = false;
                                BatteryError = BattErrUnsupported;
                                Fire();
                            }
                            else QueryBattery();
                        }
                    }

                    // 没应答就立刻复查，别空等一整轮；刚恢复应答时也尽快确认连上
                    if (!answered) sleepMs = 0;
                    else if (answered != wasOnline || Online == null) sleepMs = 40;

                    // 每约 60 秒留一行心跳，确认监控线程真的在跑（排查「日志一片空白」用）
                    if (++beat >= 400)
                    {
                        beat = 0;
                        Log("[心跳] " + (Online == true ? "判定在线" : "判定离线") + "，本次应答=" + (answered ? "有" : "无"));
                    }
                }
                catch (Exception ex)
                {
                    Log("监控异常: " + ex.Message);
                    if (_probe > 0) { Hid.Close(_probe); _probe = 0; }
                    Thread.Sleep(800);
                    continue;
                }
                Thread.Sleep(sleepMs);
            }
            if (_probe > 0) { Hid.Close(_probe); _probe = 0; }
            Log("监控线程结束");
        }

        private void ApplyOffline(string reason)
        {
            _tJudge = DateTime.Now;
            _phone.SetHeadsetReady(false);
            ApplyOfflinePlayback(reason);
            ApplyOfflineMic();
        }

        // 退出程序时恢复设备：仅当当前默认仍是耳机扬声器/耳机麦克风时才恢复
        public void RestoreDevices(string reason)
        {
            _tJudge = DateTime.Now;
            ApplyOfflinePlayback(reason);
            ApplyOfflineMic();
        }

        private string PickOfflineSpeakerTarget(out bool hadRestore)
        {
            hadRestore = !string.IsNullOrEmpty(Prefs.SpeakerRestoreId);
            if (hadRestore && Audio.IsActiveRender(Prefs.SpeakerRestoreId)) return Prefs.SpeakerRestoreId;
            if (!string.IsNullOrEmpty(Prefs.OfflineId) && Audio.IsActiveRender(Prefs.OfflineId)) return Prefs.OfflineId;
            Endpoint auto = Audio.PickDefaultOffline();
            if (auto != null) return auto.Id;
            if (!string.IsNullOrEmpty(Prefs.OfflineId)) return Prefs.OfflineId;
            return "";
        }

        private void ApplyOfflinePlayback(string reason)
        {
            bool hadRestore;
            string target = PickOfflineSpeakerTarget(out hadRestore);
            if (string.IsNullOrEmpty(target)) { Log("未设置「兜底输出设备」且找不到可用扬声器，跳过"); return; }
            string cur = Audio.GetDefaultId();
            if (cur == target) { Log("当前已是目标设备，无需切换"); return; }
            if (!Audio.IsHeadset(cur)) { Log("当前默认不是耳机（" + Audio.NameOf(cur) + "），不抢"); return; }
            if (hadRestore && target != Prefs.SpeakerRestoreId)
                Log("原扬声器不可用，改用兜底设备：" + Audio.NameOf(target));
            SwitchTo(target, reason);
        }

        // 从当前默认麦克风恢复：优先恢复连上耳机前的麦克风，否则回退内置麦克风。
        // 只在当前默认确实是耳机麦克风时才恢复，用户手选的其它麦克风不抢。
        private void ApplyOfflineMic()
        {
            string cur = Audio.GetDefaultCaptureId();
            if (!Audio.IsAnyMchoseCapture(cur)) return;
            string target = "";
            bool hadRestore = !string.IsNullOrEmpty(Prefs.MicRestoreId);
            if (hadRestore && Audio.IsActiveCapture(Prefs.MicRestoreId) && !Audio.IsAnyMchoseCapture(Prefs.MicRestoreId))
                target = Prefs.MicRestoreId;
            if (string.IsNullOrEmpty(target))
            {
                Endpoint fb = Audio.PickDefaultMic();
                if (fb != null) target = fb.Id;
            }
            if (string.IsNullOrEmpty(target)) { Log("[麦克风] 找不到可恢复的默认麦克风，跳过"); return; }
            if (hadRestore && target != Prefs.MicRestoreId)
                Log("[麦克风] 原默认麦克风不可用，回退到：" + Audio.NameOfCapture(target));
            string res = Audio.SetDefault(target);
            Thread.Sleep(60);
            string now = Audio.GetDefaultCaptureId();
            bool ok = (now == target);
            Log("[麦克风] 恢复默认麦克风 -> " + Audio.NameOfCapture(target) + " : " + res
                + " ; 生效=" + (ok ? "是" : "否(" + Audio.NameOfCapture(now) + ")"));
        }

        private bool ApplyOnlinePlayback(string reason, bool quiet)
        {
            string target = Prefs.OnlineId;
            if (string.IsNullOrEmpty(target)) target = Audio.FindHeadsetId();
            if (string.IsNullOrEmpty(target))
            {
                if (!quiet) Log("没找到耳机的输出端点，稍后重试");
                return false;
            }
            string cur = Audio.GetDefaultId();
            if (cur == target)
            {
                if (!quiet) Log("当前已是耳机，无需切换");
                return true;
            }
            bool okToTake = false;
            if (cur == "") okToTake = true;
            else if (!Audio.IsHeadset(cur) && (cur == Prefs.SpeakerRestoreId || cur == Prefs.OfflineId)) okToTake = true;
            if (!okToTake)
            {
                if (!quiet) Log("当前默认是别的设备（" + Audio.NameOf(cur) + "），不抢");
                return true;
            }
            if (cur != "" && !Audio.IsHeadset(cur))
            {
                if (Prefs.SpeakerRestoreId != cur)
                {
                    Prefs.SpeakerRestoreId = cur;
                    Prefs.SpeakerRestoreName = Audio.NameOf(cur);
                    Prefs.Save();
                    Log("已记住原扬声器：" + Prefs.SpeakerRestoreName);
                }
            }
            return SwitchTo(target, reason, quiet);
        }

        private bool ApplyOnlineMic(bool quiet)
        {
            if (!Prefs.MicAutoSwitch) return true;
            string target = Audio.FindHeadsetMicId();
            if (string.IsNullOrEmpty(target))
            {
                if (!quiet) Log("[麦克风] 没找到耳机的麦克风端点，稍后重试");
                return false;
            }
            string cur = Audio.GetDefaultCaptureId();
            if (cur != target)
            {
                if (!string.IsNullOrEmpty(cur) && !Audio.IsAnyMchoseCapture(cur))
                {
                    if (Prefs.MicRestoreId != cur)
                    {
                        Prefs.MicRestoreId = cur;
                        Prefs.MicRestoreName = Audio.NameOfCapture(cur);
                        Prefs.Save();
                        Log("[麦克风] 已记住原默认麦克风：" + Prefs.MicRestoreName);
                    }
                }
                DateTime t0 = DateTime.Now;
                string res = Audio.SetDefault(target);
                int callMs = (int)(DateTime.Now - t0).TotalMilliseconds;
                Thread.Sleep(60);
                string now = Audio.GetDefaultCaptureId();
                bool ok = (now == target);
                if (!quiet || ok)
                    Log("[麦克风] 切换 -> " + Audio.NameOfCapture(target) + " : " + res
                        + " ; 生效=" + (ok ? "是" : "否(" + Audio.NameOfCapture(now) + ")") + " ; 调用 " + callMs + " ms");
                if (!ok) return false;
            }
            else
            {
                if (!quiet) Log("[麦克风] 当前已是耳机麦克风，无需切换");
            }
            string mr = Audio.EnsureMicUnmuted(target);
            if (mr == "unmuted") Log("[麦克风] 已取消静音（原为静音）");
            else if (mr == "already") { if (!quiet) Log("[麦克风] 麦克风已处于开启状态"); }
            else Log("[麦克风] " + mr);
            return true;
        }

        // 返回 true 表示已处理完（已切换 / 已是耳机 / 用户选了别的设备不抢）；
        // false 表示需要重试（音频端点还没注册出来，或切换调用暂时没生效）。
        private bool ApplyOnline(string reason, bool quiet = false)
        {
            _tJudge = DateTime.Now;
            bool playDone = ApplyOnlinePlayback(reason, quiet);
            if (playDone) _phone.SetHeadsetReady(true);
            bool micDone = ApplyOnlineMic(quiet);
            return playDone && micDone;
        }

        private void ScheduleOnlineRetry()
        {
            _onlinePending = true;
            DateTime now = DateTime.Now;
            _onlineRetryAt = now.AddMilliseconds(OnlineRetryStepMs);
            _onlineRetryUntil = now.AddMilliseconds(OnlineRetryMs);
        }

        private void TickOnlineRetry()
        {
            if (!_onlinePending) return;
            if (Online != true) { _onlinePending = false; return; }
            DateTime now = DateTime.Now;
            if (now < _onlineRetryAt) return;
            if (ApplyOnline("重连重试", true))
            {
                _onlinePending = false;
                return;
            }
            if (now >= _onlineRetryUntil)
            {
                _onlinePending = false;
                string t = Prefs.OnlineId;
                if (string.IsNullOrEmpty(t)) t = Audio.FindHeadsetId();
                bool micMissing = Prefs.MicAutoSwitch && string.IsNullOrEmpty(Audio.FindHeadsetMicId());
                if (string.IsNullOrEmpty(t)) Log("重试超时，仍未找到耳机的输出端点，放弃切换");
                else if (micMissing) Log("重试超时，仍未找到耳机的麦克风端点，放弃麦克风切换");
                else Log("重试超时，切换到耳机未生效，放弃");
            }
            else
            {
                _onlineRetryAt = now.AddMilliseconds(OnlineRetryStepMs);
            }
        }

        public bool SwitchTo(string target, string reason, bool quiet = false)
        {
            DateTime t0 = DateTime.Now;
            int prep = _tJudge == DateTime.MinValue ? -1 : (int)(t0 - _tJudge).TotalMilliseconds;
            string res = Audio.SetDefault(target);
            int callMs = (int)(DateTime.Now - t0).TotalMilliseconds;
            Thread.Sleep(60);
            string now = Audio.GetDefaultId();
            string nm = Audio.NameOf(target);
            bool ok = (now == target);
            if (!quiet || ok)
                Log("切换(" + reason + ") -> " + nm + " : " + res + " ; 生效=" + (ok ? "是" : "否(" + Audio.NameOf(now) + ")") + " ; 判定→调用 " + prep + " ms, 调用 " + callMs + " ms");
            LastSwitchTo = nm;
            if (ok)
            {
                // 目标端点空闲时会被 Windows 挂起，切换后要重新唤醒才能出声。
                // 播一段静音把音频引擎叫起来，能明显缩短「切完到真的听得到声音」的间隔。
                Wake.Warm();
                if (OnSwitched != null) OnSwitched(nm);
            }
            return ok;
        }
    }

    // ========================= 唤醒音频引擎 =========================
    internal static class Wake
    {
        [DllImport("winmm.dll", SetLastError = true)]
        private static extern bool PlaySound(IntPtr data, IntPtr hmod, uint flags);

        private static byte[] _wav;
        private static GCHandle _pin;

        private static byte[] BuildWave(int ms, int rate)
        {
            int samples = rate * ms / 1000;
            int dataLen = samples;
            using (MemoryStream ms2 = new MemoryStream())
            {
                BinaryWriter w = new BinaryWriter(ms2);
                w.Write(new char[] { 'R', 'I', 'F', 'F' });
                w.Write(36 + dataLen);
                w.Write(new char[] { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' });
                w.Write(16);
                w.Write((short)1);          // PCM
                w.Write((short)1);          // 单声道
                w.Write(rate);
                w.Write(rate);              // byte rate = rate * 1ch * 1byte
                w.Write((short)1);          // block align
                w.Write((short)8);          // 8 bit
                w.Write(new char[] { 'd', 'a', 't', 'a' });
                w.Write(dataLen);
                for (int i = 0; i < dataLen; i++) w.Write((byte)0x80);  // 8bit 静音中点
                w.Flush();
                return ms2.ToArray();
            }
        }

        public static void Warm()
        {
            try
            {
                if (_wav == null)
                {
                    _wav = BuildWave(120, 8000);
                    _pin = GCHandle.Alloc(_wav, GCHandleType.Pinned);
                }
                // SND_MEMORY | SND_ASYNC | SND_NODEFAULT
                PlaySound(_pin.AddrOfPinnedObject(), IntPtr.Zero, 0x0004 | 0x0001 | 0x0002);
            }
            catch { }
        }
    }

    // 主界面（MainForm）已移到 ui.cs，与 Dpi/圆角控件放在一起


    // ========================= 内存回收 =========================
    internal static class Mem
    {
        [DllImport("kernel32.dll")]
        private static extern IntPtr GetCurrentProcess();
        [DllImport("psapi.dll")]
        private static extern bool EmptyWorkingSet(IntPtr h);

        public static void Trim()
        {
            try
            {
                // 强制一次阻塞式全量回收（含大对象堆），再等终结器跑完，再收一次
                GC.Collect(2, GCCollectionMode.Forced, true, true);
                GC.WaitForPendingFinalizers();
                GC.Collect(2, GCCollectionMode.Forced, true, true);
                EmptyWorkingSet(GetCurrentProcess());
            }
            catch { }
        }
    }

    // 第二个托盘图标：圆角方块里画电量数字/--/?，参考 mchose-v9-pro-battery-tray 的思路
    internal static class BatteryTrayIcon
    {
        [DllImport("user32.dll")]
        private static extern bool DestroyIcon(IntPtr hIcon);

        public static Icon Create(int percent, bool dongleMissing, int side)
        {
            int s = side > 0 ? side : 16;
            string text = dongleMissing ? "?" : (percent >= 0 ? percent.ToString() : "--");
            Color bg;
            if (percent >= 0)
            {
                if (percent <= 20) bg = Color.FromArgb(0xD1, 0x34, 0x38);
                else if (percent <= 40) bg = Color.FromArgb(0xC9, 0x7A, 0x16);
                else bg = Color.FromArgb(0x10, 0x80, 0x5A);
            }
            else bg = Color.FromArgb(0x6E, 0x77, 0x85);

            try
            {
                using (Bitmap bmp = new Bitmap(s, s, System.Drawing.Imaging.PixelFormat.Format32bppArgb))
                {
                    using (Graphics g = Graphics.FromImage(bmp))
                    {
                        g.Clear(Color.Transparent);
                        g.SmoothingMode = SmoothingMode.AntiAlias;
                        g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
                        float bs = s;
                        float rad = Math.Max(2f, bs * 0.22f);
                        using (GraphicsPath p = new GraphicsPath())
                        {
                            float d = rad * 2f;
                            RectangleF rf = new RectangleF(0.5f, 0.5f, bs - 1f, bs - 1f);
                            if (d > rf.Width) d = rf.Width;
                            if (d > rf.Height) d = rf.Height;
                            p.AddArc(rf.X, rf.Y, d, d, 180, 90);
                            p.AddArc(rf.X + rf.Width - d, rf.Y, d, d, 270, 90);
                            p.AddArc(rf.X + rf.Width - d, rf.Y + rf.Height - d, d, d, 0, 90);
                            p.AddArc(rf.X, rf.Y + rf.Height - d, d, d, 90, 90);
                            p.CloseFigure();
                            using (SolidBrush b = new SolidBrush(bg)) g.FillPath(b, p);
                        }
                        float em = bs * (text.Length >= 3 ? 0.53f : (text.Length == 2 ? 0.66f : 0.76f));
                        FontFamily family = null;
                        try { family = new FontFamily("Bahnschrift"); }
                        catch { family = new FontFamily("Segoe UI"); }
                        using (family)
                        using (Font f = new Font(family, em, FontStyle.Bold, GraphicsUnit.Pixel))
                        using (SolidBrush tb = new SolidBrush(Color.White))
                        using (StringFormat sf = (StringFormat)StringFormat.GenericTypographic.Clone())
                        {
                            sf.Alignment = StringAlignment.Center;
                            sf.LineAlignment = StringAlignment.Center;
                            sf.FormatFlags = StringFormatFlags.NoWrap;
                            g.DrawString(text, f, tb, new PointF(bs * 0.5f, bs * 0.5f - bs * 0.01f), sf);
                        }
                    }
                    IntPtr hi = bmp.GetHicon();
                    try
                    {
                        using (Icon tmp = Icon.FromHandle(hi)) return (Icon)tmp.Clone();
                    }
                    finally { DestroyIcon(hi); }
                }
            }
            catch { return null; }
        }
    }

    // ========================= 诊断包导出 =========================
    // 一次性把日志、脱敏配置、系统/音频诊断写入桌面 zip；不联网上传、不录音频内容。
    internal static class Diagnostics
    {
        private static string RedactPhone(string s)
        {
            if (string.IsNullOrEmpty(s)) return s;
            string pn = Prefs.PhoneAudioDeviceName;
            string pi = Prefs.PhoneAudioDeviceId;
            if (pn != null && pn.Length > 0) s = s.Replace(pn, "<已脱敏>");
            if (pi != null && pi.Length > 0) s = s.Replace(pi, "<已脱敏>");
            return s;
        }

        public static string Export(Engine engine)
        {
            string tmp = Path.Combine(Path.GetTempPath(), "MCHOSE-Diag-" + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(tmp);
            try
            {
                // 日志（含轮转的旧日志）；手机设备名称 / ID 同样做脱敏替换
                CopyShared(Prefs.LogPath, Path.Combine(tmp, "app.log"));
                CopyShared(Prefs.LogPath + ".1", Path.Combine(tmp, "app.log.1"));
                for (int li = 0; li < 2; li++)
                {
                    string lf = Path.Combine(tmp, li == 0 ? "app.log" : "app.log.1");
                    try
                    {
                        if (!File.Exists(lf)) continue;
                        string lt = File.ReadAllText(lf, Encoding.UTF8);
                        if (Prefs.PhoneAudioDeviceName.Length > 0) lt = lt.Replace(Prefs.PhoneAudioDeviceName, "<已脱敏>");
                        if (Prefs.PhoneAudioDeviceId.Length > 0) lt = lt.Replace(Prefs.PhoneAudioDeviceId, "<已脱敏>");
                        File.WriteAllText(lf, lt, new UTF8Encoding(false));
                    }
                    catch { }
                }

                // 脱敏配置：手机设备 ID / 名称不导出
                StringBuilder cfg = new StringBuilder();
                cfg.AppendLine("# MCHOSE-AutoSwitch 配置（敏感字段已脱敏）");
                try
                {
                    if (File.Exists(Prefs.IniPath))
                    {
                        foreach (string raw in File.ReadAllLines(Prefs.IniPath, Encoding.UTF8))
                        {
                            string line = raw;
                            int eq = line.IndexOf('=');
                            if (eq > 0)
                            {
                                string k = line.Substring(0, eq).Trim();
                                if (k == "PhoneAudioDeviceId" || k == "PhoneAudioDeviceName")
                                    line = k + "=<已脱敏>";
                            }
                            cfg.AppendLine(line);
                        }
                    }
                }
                catch (Exception ex) { cfg.AppendLine("# 读取配置失败: " + ex.Message); }
                File.WriteAllText(Path.Combine(tmp, "settings-redacted.ini"), cfg.ToString(), new UTF8Encoding(true));

                // 系统信息
                StringBuilder sys = new StringBuilder();
                sys.AppendLine("导出时间: " + DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss"));
                sys.AppendLine("程序版本: " + AppInfo.Version + " (C# WinForms 版)");
                sys.AppendLine("系统: " + OsDescription());
                sys.AppendLine("64位系统: " + Environment.Is64BitOperatingSystem + " / 64位进程: " + Environment.Is64BitProcess);
                sys.AppendLine("区域: " + System.Globalization.CultureInfo.CurrentCulture.Name);
                File.WriteAllText(Path.Combine(tmp, "system.txt"), sys.ToString(), new UTF8Encoding(true));

                // 音频与运行状态
                StringBuilder au = new StringBuilder();
                string defOut = Audio.GetDefaultId();
                string defCap = Audio.GetDefaultCaptureId();
                au.AppendLine("== 默认设备 ==");
                au.AppendLine("默认播放: " + RedactPhone(Audio.NameOf(defOut)));
                au.AppendLine("  端点ID: " + defOut);
                au.AppendLine("默认录音: " + RedactPhone(Audio.NameOfCapture(defCap)));
                au.AppendLine("  端点ID: " + defCap);
                au.AppendLine("默认播放是 MCHOSE 耳机: " + Audio.IsHeadset(defOut));
                au.AppendLine("默认录音是 MCHOSE 2.4G 麦克风: " + Audio.IsHeadsetMic(defCap));
                au.AppendLine("默认录音是任一 MCHOSE 录音端点: " + Audio.IsAnyMchoseCapture(defCap));
                string hsOut = Audio.FindHeadsetId();
                string hsMic = Audio.FindHeadsetMicId();
                au.AppendLine("自动识别耳机输出端点: " + (string.IsNullOrEmpty(hsOut) ? "(未找到)" : RedactPhone(Audio.NameOf(hsOut)) + "  " + hsOut));
                au.AppendLine("自动识别耳机麦克风端点: " + (string.IsNullOrEmpty(hsMic) ? "(未找到)" : RedactPhone(Audio.NameOfCapture(hsMic)) + "  " + hsMic));
                if (!string.IsNullOrEmpty(defCap))
                {
                    bool muted;
                    int hm = Audio.GetMicMute(defCap, out muted);
                    int mv; int vhr = Audio.GetMicVolumePercent(defCap, out mv);
                    au.AppendLine("默认录音静音状态: " + (hm == 0 ? (muted ? "已静音" : "已开启") : "读取失败(0x" + hm.ToString("X8") + ")"));
                    au.AppendLine("默认录音音量: " + (vhr == 0 ? mv + "%" : "读取失败(0x" + vhr.ToString("X8") + ")"));
                }
                au.AppendLine();
                au.AppendLine("== 枚举到的播放端点 ==");
                foreach (Endpoint ep in Audio.ListRender())
                    au.AppendLine((ep.Active ? "[活动] " : "[停用] ") + RedactPhone(ep.Name) + "  " + ep.Id);
                au.AppendLine();
                au.AppendLine("== 枚举到的录音端点 ==");
                foreach (Endpoint ep in Audio.ListCapture())
                    au.AppendLine((ep.Active ? "[活动] " : "[停用] ") + RedactPhone(ep.Name) + "  " + ep.Id);
                au.AppendLine();
                au.AppendLine("== 运行状态 ==");
                au.AppendLine("耳机: " + (engine == null ? "?" : (engine.Online == true ? "已连接" : (engine.Online == false ? "已断开" : "检测中"))));
                au.AppendLine("接收器: " + (engine == null ? "?" : (engine.ReceiverOnline == true ? "已连接" : (engine.ReceiverOnline == false ? "未检测到" : "检测中"))));
                au.AppendLine("监控暂停: " + Prefs.PauseMonitor);
                if (engine != null)
                {
                    au.AppendLine("电量: " + (engine.BatteryPercent >= 0 ? engine.BatteryPercent + "% 状态=" + engine.BatteryStatus + " " + Engine.BatteryStatusName(engine.BatteryStatus) : "暂无") +
                        (engine.BatteryError == Engine.BattErrUnsupported ? "（不支持）" : ""));
                    au.AppendLine("手机音频状态: " + (engine.Phone == null ? "?" : engine.Phone.Status + " " + RedactPhone(engine.Phone.Detail ?? "") + " 设备=" + (Prefs.PhoneAudioDeviceName.Length > 0 ? "<已脱敏>" : "")));
                }
                au.AppendLine("麦克风联动: " + Prefs.MicAutoSwitch + " / 手机音频自动连接: " + Prefs.PhoneAudioAuto +
                    " / 耳机关机断开手机音频: " + Prefs.PhoneAudioDisconnectOffline +
                    " / 手机首次连接后自动重连: " + Prefs.PhoneAudioReconnectOnce +
                    " / 手机蓝牙检测自动连接: 随自动连接启用 / 自动更新检查: " + Prefs.AutoUpdateCheck);
                au.AppendLine("检测间隔: " + Prefs.PollMs + " ms / 电量间隔: " + Prefs.BatteryPollMin + " 分钟");
                File.WriteAllText(Path.Combine(tmp, "audio.txt"), au.ToString(), new UTF8Encoding(true));

                string desktop = "";
                try { desktop = Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory); } catch { }
                if (string.IsNullOrEmpty(desktop) || !Directory.Exists(desktop)) desktop = Prefs.Dir;
                if (!Directory.Exists(desktop)) Directory.CreateDirectory(desktop);
                string stamp = DateTime.Now.ToString("yyyyMMdd-HHmmss");
                string zip = Path.Combine(desktop, "MCHOSE-Diag-" + stamp + ".zip");
                int n = 2;
                while (File.Exists(zip))
                {
                    zip = Path.Combine(desktop, "MCHOSE-Diag-" + stamp + "-" + n + ".zip");
                    n++;
                }
                System.IO.Compression.ZipFile.CreateFromDirectory(tmp, zip);
                Prefs.Log("诊断包已导出：" + zip);
                return zip;
            }
            finally
            {
                try { if (Directory.Exists(tmp)) Directory.Delete(tmp, true); } catch { }
            }
        }

        private static string OsDescription()
        {
            try
            {
                using (RegistryKey k = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Microsoft\Windows NT\CurrentVersion", false))
                {
                    if (k != null)
                    {
                        object p = k.GetValue("ProductName");
                        object dv = k.GetValue("DisplayVersion");
                        object b = k.GetValue("CurrentBuildNumber");
                        object ubr = k.GetValue("UBR");
                        return (p == null ? "Windows" : p.ToString())
                            + (dv == null ? "" : " " + dv)
                            + (b == null ? "" : " (Build " + b + (ubr == null ? "" : "." + ubr) + ")");
                    }
                }
            }
            catch { }
            return Environment.OSVersion.VersionString;
        }

        private static void CopyShared(string src, string dst)
        {
            if (!File.Exists(src)) return;
            try
            {
                using (FileStream fs = new FileStream(src, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                using (FileStream fo = new FileStream(dst, FileMode.Create, FileAccess.Write, FileShare.None))
                {
                    byte[] buf = new byte[81920];
                    int n;
                    while ((n = fs.Read(buf, 0, buf.Length)) > 0) fo.Write(buf, 0, n);
                }
            }
            catch { }
        }
    }

    internal sealed class UpdateInfo
    {
        public string Tag = "";
        public string Error = null;
        public bool Silent = false;
        public Dictionary<string, string> Assets = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
    }

    // ========================= 托盘 =========================
    internal class TrayApp : ApplicationContext
    {
        private readonly NotifyIcon _ni;
        private readonly NotifyIcon _niBattery;
        private readonly Engine _engine;
        private readonly ContextMenuStrip _menu;
        private MainForm _form;
        private System.Windows.Forms.Timer _showTimer;   // 必须用字段持有，局部变量在 Release 下可能被 GC 掉导致轮询停止
        private readonly ToolStripMenuItem _miPause;
        private readonly ToolStripMenuItem _miAutoStart;
        private readonly ToolStripMenuItem _miBatteryStatus;
        private readonly ToolStripMenuItem _miBatteryNow;
        private readonly ToolStripMenuItem _miBatteryTray;
        private readonly ToolStripMenuItem _miLowBattery;
        private readonly ToolStripMenuItem _miPhoneToggle;
        private Icon _baseIcon;
        private Icon _curIcon;
        private IntPtr _curIconHandle = IntPtr.Zero;
        private int _iconState = -1;
        private Icon _battIcon;
        private string _battIconKey = "";
        private bool _warned20, _warned10;
        private int _updateChecking = 0;
        private int _updateDownloading = 0;

        [DllImport("user32.dll")]
        private static extern bool DestroyIcon(IntPtr hIcon);

        [DllImport("user32.dll")]
        private static extern bool DrawIconEx(IntPtr hdc, int xLeft, int yTop, IntPtr hIcon, int cxWidth, int cyWidth, int istepIfAniCur, IntPtr hbrFlickerFreeDraw, int diFlags);

        public TrayApp()
        {
            _engine = new Engine();

            _menu = new ContextMenuStrip();
            ContextMenuStrip menu = _menu;
            menu.Font = new Font("Microsoft YaHei UI", 9f);
            menu.Opening += delegate { SyncTrayMenu(); };

            _miBatteryStatus = new ToolStripMenuItem("V9 PRO 电量：--");
            _miBatteryStatus.Enabled = false;
            menu.Items.Add(_miBatteryStatus);
            menu.Items.Add(new ToolStripSeparator());

            ToolStripMenuItem miOpen = new ToolStripMenuItem("打开主界面");
            miOpen.Font = new Font("Microsoft YaHei UI", 9f, FontStyle.Bold);
            miOpen.Click += delegate { ShowForm(); };
            menu.Items.Add(miOpen);
            menu.Items.Add(new ToolStripSeparator());

            _miPause = new ToolStripMenuItem("暂停监控");
            _miPause.Click += delegate
            {
                Prefs.PauseMonitor = !Prefs.PauseMonitor;
                Prefs.Save();
                _miPause.Checked = Prefs.PauseMonitor;
                Prefs.Log("暂停监控 = " + (Prefs.PauseMonitor ? "是" : "否"));
                _engine.RefreshPhoneAudio();
                UpdateTip();
                if (_form != null && !_form.IsDisposed) _form.UpdateLabels();
            };
            menu.Items.Add(_miPause);

            _miAutoStart = new ToolStripMenuItem("开机自动启动");
            _miAutoStart.Click += delegate
            {
                bool target = !Prefs.GetAutoStart();
                Prefs.SetAutoStart(target);
                _miAutoStart.Checked = target;
                Prefs.Log("开机自启 = " + (target ? "开" : "关"));
            };
            menu.Items.Add(_miAutoStart);

            menu.Items.Add(new ToolStripSeparator());
            _miBatteryNow = new ToolStripMenuItem("立即获取电量");
            _miBatteryNow.Click += delegate { _engine.RequestBattery(); };
            menu.Items.Add(_miBatteryNow);

            _miBatteryTray = new ToolStripMenuItem("托盘显示电量图标");
            _miBatteryTray.Click += delegate
            {
                Prefs.ShowBatteryTray = !Prefs.ShowBatteryTray;
                Prefs.Save();
                _miBatteryTray.Checked = Prefs.ShowBatteryTray;
                Prefs.Log("托盘电量图标 = " + (Prefs.ShowBatteryTray ? "开" : "关"));
                SyncFormToggles();
                UpdateTip();
            };
            menu.Items.Add(_miBatteryTray);

            _miLowBattery = new ToolStripMenuItem("低电量提醒（20%/10%）");
            _miLowBattery.Click += delegate
            {
                Prefs.LowBatteryNotify = !Prefs.LowBatteryNotify;
                Prefs.Save();
                _miLowBattery.Checked = Prefs.LowBatteryNotify;
                Prefs.Log("低电量提醒 = " + (Prefs.LowBatteryNotify ? "开" : "关"));
                SyncFormToggles();
            };
            menu.Items.Add(_miLowBattery);

            _miPhoneToggle = new ToolStripMenuItem("连接手机蓝牙音频");
            _miPhoneToggle.Click += delegate
            {
                if (_engine.Phone.Status == PhoneAudio.StConnected || _engine.Phone.Status == PhoneAudio.StConnecting)
                    _engine.RequestPhoneDisconnect();
                else
                    _engine.RequestPhoneConnect();
                UpdateTip();
            };
            menu.Items.Add(_miPhoneToggle);

            menu.Items.Add(new ToolStripSeparator());
            ToolStripMenuItem miUpdate = new ToolStripMenuItem("检查更新");
            miUpdate.Click += delegate { CheckUpdate(); };
            menu.Items.Add(miUpdate);

            menu.Items.Add(new ToolStripSeparator());
            ToolStripMenuItem miExit = new ToolStripMenuItem("退出");
            miExit.Click += delegate
            {
                Prefs.Log("用户退出程序");
                ExitApplication();
            };
            menu.Items.Add(miExit);

            try { _baseIcon = new Icon(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "app.ico"), SystemInformation.SmallIconSize); }
            catch { _baseIcon = SystemIcons.Application; }

            _ni = new NotifyIcon();
            _ni.Icon = _baseIcon;
            _ni.Text = "MCHOSE 耳机自动切换";
            _ni.Visible = true;
            _ni.ContextMenuStrip = menu;
            _ni.DoubleClick += delegate { ShowForm(); };

            _niBattery = new NotifyIcon();
            _niBattery.ContextMenuStrip = menu;
            _niBattery.DoubleClick += delegate { ShowForm(); };

            _miPause.Checked = Prefs.PauseMonitor;
            _miAutoStart.Checked = Prefs.GetAutoStart();
            _miBatteryTray.Checked = Prefs.ShowBatteryTray;
            _miLowBattery.Checked = Prefs.LowBatteryNotify;

            _engine.OnState += delegate { UpdateTipSafe(); };
            _engine.OnSwitched += delegate (string name)
            {
                if (_ni.Visible)
                {
                    try { _ni.ShowBalloonTip(1500, "已切换播放设备", name, ToolTipIcon.Info); } catch { }
                }
                UpdateTipSafe();
            };
            _engine.Start();

            Prefs.Log("程序启动，耳机端点=" + (Audio.FindHeadsetId() == null ? "(未找到)" : Audio.NameOf(Audio.FindHeadsetId())));
            UpdateTip();
            StartShowListener();

            // 启动后延迟 6 秒，每天检查一次更新（只检查并询问，不自动安装）
            System.Windows.Forms.Timer dailyUpd = new System.Windows.Forms.Timer();
            dailyUpd.Interval = 6000;
            dailyUpd.Tick += delegate
            {
                dailyUpd.Stop();
                dailyUpd.Dispose();
                try
                {
                    if (!Prefs.AutoUpdateCheck) return;
                    string today = DateTime.Now.ToString("yyyy-MM-dd");
                    if (Prefs.LastUpdateCheck == today) return;
                    Prefs.LastUpdateCheck = today;
                    Prefs.Save();
                    CheckUpdate(true);
                }
                catch { }
            };
            dailyUpd.Start();
        }

        private void ExitApplication()
        {
            try { _engine.Stop(); } catch { }
            try
            {
                _ni.Visible = false;
                _ni.Icon = null;
                if (_niBattery != null) { _niBattery.Visible = false; _niBattery.Dispose(); }
                if (_curIcon != null) { _curIcon.Dispose(); _curIcon = null; }
                if (_curIconHandle != IntPtr.Zero) { DestroyIcon(_curIconHandle); _curIconHandle = IntPtr.Zero; }
                if (_battIcon != null) { _battIcon.Dispose(); _battIcon = null; }
            }
            catch { }
            ExitThread();
        }

        private void UpdateTipSafe()
        {
            try
            {
                if (_ni.ContextMenuStrip != null && _ni.ContextMenuStrip.InvokeRequired)
                    _ni.ContextMenuStrip.BeginInvoke(new Action(UpdateTip));
                else UpdateTip();
            }
            catch { }
        }

        private void UpdateTip()
        {
            string s;
            int state;
            if (Prefs.PauseMonitor) { s = "MCHOSE 自动切换 · 已暂停"; state = 2; }
            else if (_engine.ReceiverOnline == false) { s = "MCHOSE 接收器：未检测到"; state = 3; }
            else if (_engine.ReceiverOnline == null) { s = "MCHOSE 接收器：检测中"; state = 3; }
            else if (_engine.Online == true)
            {
                s = "MCHOSE 耳机：已连接";
                if (_engine.BatteryPercent >= 0 && _engine.BatteryStatus != 26) s += " · " + _engine.BatteryPercent + "%";
                state = 0;
            }
            else if (_engine.Online == false) { s = "MCHOSE 耳机：已断开"; state = 1; }
            else { s = "MCHOSE 耳机：检测中"; state = 3; }
            if (s.Length > 60) s = s.Substring(0, 60);
            try { _ni.Text = s; } catch { }
            ApplyTrayIcon(state);
            UpdateBatteryTray();
            MaybeLowBatteryNotify();
            SyncTrayMenu();
        }

        private void SyncFormToggles()
        {
            try { if (_form != null && !_form.IsDisposed) _form.SyncBatteryToggles(); } catch { }
        }

        private void SyncTrayMenu()
        {
            try
            {
                _miPause.Checked = Prefs.PauseMonitor;
                _miBatteryTray.Checked = Prefs.ShowBatteryTray;
                _miLowBattery.Checked = Prefs.LowBatteryNotify;
                _miBatteryStatus.Text = "V9 PRO 电量：" + BatteryShortText();

                int pst = _engine.Phone.Status;
                bool pconn = pst == PhoneAudio.StConnected || pst == PhoneAudio.StConnecting;
                string pdev = Prefs.PhoneAudioDeviceName;
                _miPhoneToggle.Text = pconn ? ("断开手机音频" + (pdev.Length > 0 ? "（" + pdev + "）" : ""))
                    : ("连接手机音频" + (pdev.Length > 0 ? "（" + pdev + "）" : ""));
                bool pDevOk = !string.IsNullOrEmpty(Prefs.PhoneAudioDeviceId);
                _miPhoneToggle.Enabled = WinRtPhone.Supported() && pDevOk && (pconn || (_engine.Online == true && !Prefs.PauseMonitor));
            }
            catch { }
        }

        private string BatteryShortText()
        {
            if (Prefs.PauseMonitor) return "监控已暂停";
            if (_engine.ReceiverOnline == false) return "接收器未连接";
            if (_engine.Online != true) return "耳机未连接";
            int pct = _engine.BatteryPercent;
            int st = _engine.BatteryStatus;
            if (pct >= 0 && st != 26)
            {
                string sn = Engine.BatteryStatusName(st);
                return pct + "%" + (sn.Length > 0 ? " · " + sn : "");
            }
            if (_engine.BatteryQuerying) return "获取中…";
            if (st == 26) return "休眠";
            if (_engine.BatteryError == Engine.BattErrUnsupported) return "接收器不支持";
            if (_engine.BatteryError == Engine.BattErrNoReply) return "无应答";
            return "暂无";
        }

        private void UpdateBatteryTray()
        {
            try
            {
                bool show = Prefs.ShowBatteryTray;
                if (_niBattery.Visible != show) _niBattery.Visible = show;
                if (!show) return;

                int pct = -1;
                bool dongleMissing = false;
                string tip;
                if (_engine.ReceiverOnline == false) { dongleMissing = true; tip = "MCHOSE 电量：接收器未连接"; }
                else if (Prefs.PauseMonitor) tip = "MCHOSE 电量：监控已暂停";
                else if (_engine.Online != true) tip = "MCHOSE 电量：耳机未连接";
                else if (_engine.BatteryPercent >= 0 && _engine.BatteryStatus != 26)
                {
                    pct = _engine.BatteryPercent;
                    string sn = Engine.BatteryStatusName(_engine.BatteryStatus);
                    tip = "MCHOSE 电量：" + pct + "%" + (sn.Length > 0 ? " · " + sn : "");
                }
                else if (_engine.BatteryQuerying) tip = "MCHOSE 电量：获取中…";
                else tip = "MCHOSE 电量：暂无电量信息";

                Size sz = SystemInformation.SmallIconSize;
                string key = pct + "|" + (dongleMissing ? "1" : "0") + "|" + sz.Width + "x" + sz.Height;
                if (key != _battIconKey || _battIcon == null)
                {
                    Icon ni = BatteryTrayIcon.Create(pct, dongleMissing, Math.Min(sz.Width, sz.Height));
                    if (ni != null)
                    {
                        Icon old = _battIcon;
                        _battIcon = ni;
                        _battIconKey = key;
                        _niBattery.Icon = ni;
                        if (old != null) old.Dispose();
                    }
                }
                if (tip.Length > 60) tip = tip.Substring(0, 60);
                _niBattery.Text = tip;
            }
            catch { }
        }

        private void MaybeLowBatteryNotify()
        {
            try
            {
                if (!Prefs.LowBatteryNotify || Prefs.PauseMonitor || _engine.Online != true) return;
                int pct = _engine.BatteryPercent;
                int st = _engine.BatteryStatus;
                if (pct < 0 || st == 26) return;
                if (st == 3 || st == 4) { _warned20 = false; _warned10 = false; return; }
                if (pct >= 25) { _warned20 = false; _warned10 = false; return; }
                if (pct <= 10)
                {
                    if (!_warned10)
                    {
                        _warned10 = true; _warned20 = true;
                        if (_ni.Visible) _ni.ShowBalloonTip(2500, "耳机电量很低", "当前电量约 " + pct + "%，请尽快充电。", ToolTipIcon.Warning);
                    }
                }
                else if (pct <= 20)
                {
                    if (!_warned20)
                    {
                        _warned20 = true;
                        if (_ni.Visible) _ni.ShowBalloonTip(2000, "耳机电量偏低", "当前电量约 " + pct + "%。", ToolTipIcon.Info);
                    }
                }
            }
            catch { }
        }

        // 托盘图标右下角加状态小圆点：绿=在线 / 红=断开 / 橙=暂停 / 灰=检测中
        private void ApplyTrayIcon(int state)
        {
            if (state == _iconState) return;
            _iconState = state;
            try
            {
                Size sz = SystemInformation.SmallIconSize;
                int w = sz.Width, h = sz.Height;
                using (Bitmap bmp = new Bitmap(w, h, System.Drawing.Imaging.PixelFormat.Format32bppArgb))
                {
                    using (Graphics g = Graphics.FromImage(bmp))
                    {
                        g.Clear(Color.Transparent);
                        g.SmoothingMode = SmoothingMode.AntiAlias;
                        // 不要用 g.DrawIcon：WinForms 的 Graphics.DrawIcon 在 150% DPI（24px 图标）下会把
                        // 32bpp 多尺寸 ICO 渲染成花屏噪点。直接调 Win32 DrawIconEx 画到 HDC 才正常。
                        if (_baseIcon != null)
                        {
                            IntPtr hdc = g.GetHdc();
                            try { DrawIconEx(hdc, 0, 0, _baseIcon.Handle, w, h, 0, IntPtr.Zero, 0x0003); }
                            finally { g.ReleaseHdc(hdc); }
                        }
                        Color c;
                        if (state == 0) c = Color.FromArgb(0x10, 0x98, 0x6A);
                        else if (state == 1) c = Color.FromArgb(0xE0, 0x53, 0x3C);
                        else if (state == 2) c = Color.FromArgb(0xD9, 0x9A, 0x2B);
                        else c = Color.FromArgb(0x8A, 0x94, 0xA6);
                        float bs = Math.Min(w, h);
                        float cx = w - bs * 0.24f;
                        float cy = h - bs * 0.24f;
                        float rDot = bs * 0.21f;
                        float rRing = bs * 0.30f;
                        using (SolidBrush ring = new SolidBrush(Color.White)) g.FillEllipse(ring, cx - rRing, cy - rRing, rRing * 2, rRing * 2);
                        using (SolidBrush dot = new SolidBrush(c)) g.FillEllipse(dot, cx - rDot, cy - rDot, rDot * 2, rDot * 2);
                    }
                    IntPtr hIcon = bmp.GetHicon();
                    Icon newIcon = Icon.FromHandle(hIcon);
                    Icon oldIcon = _curIcon;
                    IntPtr oldHandle = _curIconHandle;
                    _curIcon = newIcon;
                    _curIconHandle = hIcon;
                    _ni.Icon = newIcon;
                    try
                    {
                        if (oldIcon != null && oldHandle != IntPtr.Zero)
                        {
                            oldIcon.Dispose();
                            DestroyIcon(oldHandle);
                        }
                    }
                    catch { }
                }
            }
            catch { }
        }

        // 手动/自动检查更新（GitHub Release）
        private void CheckUpdate()
        {
            CheckUpdate(false);
        }

        private void CheckUpdate(bool silent)
        {
            if (Interlocked.CompareExchange(ref _updateChecking, 1, 0) != 0) return;
            if (!silent) Prefs.Log("检查更新");
            Thread t = new Thread(delegate()
            {
                UpdateInfo info = new UpdateInfo();
                info.Silent = silent;
                try
                {
                    try { ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072; } catch { }
                    HttpWebRequest req = (HttpWebRequest)WebRequest.Create(AppInfo.LatestApi);
                    req.UserAgent = "MCHOSE-AutoSwitch/" + AppInfo.Version;
                    req.Accept = "application/vnd.github+json";
                    req.Timeout = 8000;
                    req.ReadWriteTimeout = 8000;
                    using (WebResponse resp = req.GetResponse())
                    using (StreamReader sr = new StreamReader(resp.GetResponseStream(), Encoding.UTF8))
                    {
                        string json = sr.ReadToEnd();
                        info.Tag = JsonStringValue(json, "\"tag_name\"");
                        ParseAssets(json, info.Assets);
                    }
                    if (string.IsNullOrEmpty(info.Tag)) info.Error = "返回内容无法解析";
                }
                catch (Exception ex) { info.Error = ex.Message; }

                Action show = delegate
                {
                    Interlocked.Exchange(ref _updateChecking, 0);
                    ShowUpdateResult(info);
                };
                try
                {
                    if (_ni.ContextMenuStrip != null && _ni.ContextMenuStrip.InvokeRequired)
                        _ni.ContextMenuStrip.BeginInvoke(show);
                    else show();
                }
                catch { Interlocked.Exchange(ref _updateChecking, 0); }
            });
            t.IsBackground = true;
            t.Start();
        }

        private static string JsonStringValue(string json, string quotedKey)
        {
            int p = json.IndexOf(quotedKey);
            if (p < 0) return null;
            return JsonStringValueAt(json, p + quotedKey.Length);
        }

        private static string JsonStringValueAt(string json, int from)
        {
            int c = json.IndexOf(':', from);
            if (c < 0) return null;
            int q1 = json.IndexOf('"', c + 1);
            if (q1 < 0) return null;
            StringBuilder sb = new StringBuilder();
            for (int i = q1 + 1; i < json.Length; i++)
            {
                char ch = json[i];
                if (ch == '\\' && i + 1 < json.Length)
                {
                    char n = json[i + 1];
                    if (n == 'n') sb.Append('\n');
                    else if (n == 'r') sb.Append('\r');
                    else if (n == 't') sb.Append('\t');
                    else if (n == 'u' && i + 5 < json.Length)
                    {
                        int code;
                        if (int.TryParse(json.Substring(i + 2, 4), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out code))
                        {
                            sb.Append((char)code);
                            i += 4;
                        }
                    }
                    else sb.Append(n);
                    i++;
                }
                else if (ch == '"') break;
                else sb.Append(ch);
            }
            return sb.ToString();
        }

        private static void ParseAssets(string json, Dictionary<string, string> map)
        {
            int pos = 0;
            while (true)
            {
                int pu = json.IndexOf("\"browser_download_url\"", pos);
                if (pu < 0) break;
                int pn = json.LastIndexOf("\"name\"", pu);
                if (pn >= 0)
                {
                    string nm = JsonStringValueAt(json, pn + 6);
                    string url = JsonStringValueAt(json, pu + 22);
                    if (!string.IsNullOrEmpty(nm) && !string.IsNullOrEmpty(url) && !map.ContainsKey(nm))
                        map[nm] = url;
                }
                pos = pu + 22;
            }
        }

        private void ShowUpdateResult(UpdateInfo info)
        {
            if (info.Error != null || string.IsNullOrEmpty(info.Tag))
            {
                string e = info.Error == null ? "返回内容无法解析" : info.Error;
                Prefs.Log("检查更新失败: " + e);
                if (!info.Silent)
                    MessageBox.Show("检查更新失败：" + e + "\n请检查网络后重试。",
                        "检查更新", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            Prefs.Log("最新版本 = " + info.Tag);
            if (!AppInfo.IsNewer(info.Tag, AppInfo.Version))
            {
                if (!info.Silent)
                    MessageBox.Show("当前已是最新版本（" + AppInfo.Version + "）。", "检查更新",
                        MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            string assetName = "MCHOSE-AutoSwitch.exe";
            string shaName = "MCHOSE-AutoSwitch.exe.sha256";
            string exeUrl = null;
            string shaUrl = null;
            info.Assets.TryGetValue(assetName, out exeUrl);
            info.Assets.TryGetValue(shaName, out shaUrl);
            if (string.IsNullOrEmpty(exeUrl) || string.IsNullOrEmpty(shaUrl))
            {
                DialogResult rr = MessageBox.Show(
                    "发现新版本 " + info.Tag + "（当前 " + AppInfo.Version + "）。\n\n"
                    + "该版本暂未提供在线更新校验文件，是否打开下载页面？",
                    "检查更新", MessageBoxButtons.YesNo, MessageBoxIcon.Information);
                if (rr == DialogResult.Yes)
                {
                    try { System.Diagnostics.Process.Start(AppInfo.ReleaseUrl); } catch { }
                }
                return;
            }

            DialogResult r = MessageBox.Show(
                "发现新版本 " + info.Tag + "（当前 " + AppInfo.Version + "）。\n\n"
                + "是否下载并自动安装更新？\n"
                + "下载后会校验 SHA-256；安装时程序会短暂退出，替换完成后自动重启。",
                "检查更新", MessageBoxButtons.YesNo, MessageBoxIcon.Information);
            if (r != DialogResult.Yes) return;
            StartDownloadInstall(info, exeUrl, shaUrl);
        }

        private void StartDownloadInstall(UpdateInfo info, string exeUrl, string shaUrl)
        {
            if (Interlocked.Exchange(ref _updateDownloading, 1) != 0) return;
            Prefs.Log("开始下载更新 " + info.Tag);
            string tempDir = Path.Combine(Path.GetTempPath(), "MCHOSE-Update-" + System.Diagnostics.Process.GetCurrentProcess().Id);
            Thread t = new Thread(delegate()
            {
                string err = null;
                string newFile = Path.Combine(tempDir, "MCHOSE-AutoSwitch.exe");
                try
                {
                    if (Directory.Exists(tempDir)) Directory.Delete(tempDir, true);
                    Directory.CreateDirectory(tempDir);
                    DownloadFile(exeUrl, newFile);
                    string shaText = DownloadText(shaUrl);
                    string expected = ExtractSha256(shaText);
                    if (expected.Length != 64) throw new Exception("校验文件格式无效");
                    string actual = ComputeSha256(newFile);
                    if (string.Compare(expected, actual, StringComparison.OrdinalIgnoreCase) != 0)
                        throw new Exception("SHA-256 校验不一致，已中止更新");
                    Prefs.Log("更新下载完成，SHA-256 校验通过");
                }
                catch (Exception ex) { err = ex.Message; }

                Action done = delegate
                {
                    Interlocked.Exchange(ref _updateDownloading, 0);
                    if (err != null)
                    {
                        try { if (Directory.Exists(tempDir)) Directory.Delete(tempDir, true); } catch { }
                        Prefs.Log("自动更新失败: " + err);
                        MessageBox.Show("自动更新失败：" + err + "\n\n程序保持当前版本。",
                            "检查更新", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    }
                    else StartUpdateHelperAndExit(tempDir, newFile);
                };
                try
                {
                    if (_ni.ContextMenuStrip != null && _ni.ContextMenuStrip.InvokeRequired)
                        _ni.ContextMenuStrip.BeginInvoke(done);
                    else done();
                }
                catch { Interlocked.Exchange(ref _updateDownloading, 0); }
            });
            t.IsBackground = true;
            t.Start();
        }

        private static HttpWebRequest MakeUpdateRequest(string url)
        {
            try { ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072; } catch { }
            HttpWebRequest req = (HttpWebRequest)WebRequest.Create(url);
            req.UserAgent = "MCHOSE-AutoSwitch/" + AppInfo.Version;
            req.Timeout = 20000;
            req.ReadWriteTimeout = 20000;
            req.AllowAutoRedirect = true;
            return req;
        }

        private static string DownloadText(string url)
        {
            HttpWebRequest req = MakeUpdateRequest(url);
            using (WebResponse resp = req.GetResponse())
            using (Stream s = resp.GetResponseStream())
            using (MemoryStream ms = new MemoryStream())
            {
                byte[] buf = new byte[8192];
                int n;
                while ((n = s.Read(buf, 0, buf.Length)) > 0)
                {
                    ms.Write(buf, 0, n);
                    if (ms.Length > 1024 * 1024) throw new Exception("校验文件过大");
                }
                return Encoding.UTF8.GetString(ms.ToArray());
            }
        }

        private static void DownloadFile(string url, string dst)
        {
            HttpWebRequest req = MakeUpdateRequest(url);
            string part = dst + ".part";
            using (WebResponse resp = req.GetResponse())
            using (Stream s = resp.GetResponseStream())
            using (FileStream fs = new FileStream(part, FileMode.Create, FileAccess.Write, FileShare.None))
            {
                byte[] buf = new byte[65536];
                int n;
                long total = 0;
                while ((n = s.Read(buf, 0, buf.Length)) > 0)
                {
                    total += n;
                    if (total > 20 * 1024 * 1024) throw new Exception("更新文件过大");
                    fs.Write(buf, 0, n);
                }
            }
            if (File.Exists(dst)) File.Delete(dst);
            File.Move(part, dst);
        }

        private static string ExtractSha256(string text)
        {
            if (text == null) return "";
            StringBuilder hex = new StringBuilder();
            for (int i = 0; i < text.Length; i++)
            {
                char c = text[i];
                bool isHex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
                if (isHex)
                {
                    hex.Append(c);
                    if (hex.Length == 64) return hex.ToString();
                }
                else if (hex.Length > 0) hex.Length = 0;
            }
            return "";
        }

        private static string ComputeSha256(string path)
        {
            using (FileStream fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read))
            using (SHA256 sha = SHA256.Create())
            {
                byte[] h = sha.ComputeHash(fs);
                StringBuilder sb = new StringBuilder();
                for (int i = 0; i < h.Length; i++) sb.Append(h[i].ToString("x2"));
                return sb.ToString();
            }
        }

        private static string PsQuote(string s)
        {
            return "'" + (s == null ? "" : s.Replace("'", "''")) + "'";
        }

        private void StartUpdateHelperAndExit(string tempDir, string newFile)
        {
            string target = Application.ExecutablePath;
            string script = Path.Combine(tempDir, "apply-update.ps1");
            string failMarker = Path.Combine(Prefs.Dir, "update-failed.txt");
            try
            {
                StringBuilder sb = new StringBuilder();
                sb.AppendLine("$ErrorActionPreference = 'Stop'");
                sb.AppendLine("$pidToWait = " + System.Diagnostics.Process.GetCurrentProcess().Id);
                sb.AppendLine("$newFile = " + PsQuote(newFile));
                sb.AppendLine("$target = " + PsQuote(target));
                sb.AppendLine("$backup = \"$target.old\"");
                sb.AppendLine("$fail = " + PsQuote(failMarker));
                sb.AppendLine("for ($i = 0; $i -lt 120; $i++) {");
                sb.AppendLine("  if (-not (Get-Process -Id $pidToWait -ErrorAction SilentlyContinue)) { break }");
                sb.AppendLine("  Start-Sleep -Milliseconds 500");
                sb.AppendLine("}");
                sb.AppendLine("Start-Sleep -Milliseconds 600");
                sb.AppendLine("try {");
                sb.AppendLine("  if (Test-Path -LiteralPath $backup) { Remove-Item -LiteralPath $backup -Force -ErrorAction SilentlyContinue }");
                sb.AppendLine("  Move-Item -LiteralPath $target -Destination $backup -Force");
                sb.AppendLine("  try {");
                sb.AppendLine("    Copy-Item -LiteralPath $newFile -Destination $target -Force");
                sb.AppendLine("    Start-Process -FilePath $target");
                sb.AppendLine("    Start-Sleep -Milliseconds 1200");
                sb.AppendLine("  } catch {");
                sb.AppendLine("    if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Force -ErrorAction SilentlyContinue }");
                sb.AppendLine("    Move-Item -LiteralPath $backup -Destination $target -Force");
                sb.AppendLine("    throw");
                sb.AppendLine("  }");
                sb.AppendLine("  Remove-Item -LiteralPath $backup -Force -ErrorAction SilentlyContinue");
                sb.AppendLine("  Remove-Item -LiteralPath $newFile -Force -ErrorAction SilentlyContinue");
                sb.AppendLine("  $tmpDir = Split-Path -Parent $newFile");
                sb.AppendLine("  Remove-Item -LiteralPath $tmpDir -Recurse -Force -ErrorAction SilentlyContinue");
                sb.AppendLine("} catch {");
                sb.AppendLine("  $err = $_.Exception.Message");
                sb.AppendLine("  try {");
                sb.AppendLine("    if (Test-Path -LiteralPath $backup) {");
                sb.AppendLine("      if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Force -ErrorAction SilentlyContinue }");
                sb.AppendLine("      Move-Item -LiteralPath $backup -Destination $target -Force");
                sb.AppendLine("    }");
                sb.AppendLine("  } catch {}");
                sb.AppendLine("  try { Set-Content -LiteralPath $fail -Value $err -Encoding UTF8 } catch {}");
                sb.AppendLine("  if (Test-Path -LiteralPath $target) { Start-Process -FilePath $target }");
                sb.AppendLine("}");
                sb.AppendLine("try { Remove-Item -LiteralPath $PSCommandPath -Force -ErrorAction SilentlyContinue } catch {}");
                File.WriteAllText(script, sb.ToString(), new UTF8Encoding(true));

                System.Diagnostics.ProcessStartInfo psi = new System.Diagnostics.ProcessStartInfo(
                    "powershell.exe",
                    "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + script + "\"");
                psi.UseShellExecute = false;
                psi.CreateNoWindow = true;
                psi.WindowStyle = System.Diagnostics.ProcessWindowStyle.Hidden;
                System.Diagnostics.Process.Start(psi);
                Prefs.Log("更新助手已启动，程序退出以完成替换");
                ExitApplication();
            }
            catch (Exception ex)
            {
                try { if (Directory.Exists(tempDir)) Directory.Delete(tempDir, true); } catch { }
                Prefs.Log("启动更新助手失败: " + ex.Message);
                MessageBox.Show("启动更新助手失败：" + ex.Message + "\n\n程序保持当前版本。",
                    "检查更新", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }
        }

        private void ShowForm()
        {
            if (_form == null || _form.IsDisposed)
            {
                _form = new MainForm(_engine);
                _form.FormClosed += OnMainFormClosed;
            }
            _form.Show();
            if (_form.WindowState == FormWindowState.Minimized) _form.WindowState = FormWindowState.Normal;
            _form.Activate();
            _form.BringToFront();
        }

        // 关闭主界面后必须把字段引用清掉，否则整个窗体+控件树一直被 _form 挂着，GC 回收不了
        private void OnMainFormClosed(object sender, FormClosedEventArgs e)
        {
            MainForm f = sender as MainForm;
            try
            {
                if (f != null) { f.FormClosed -= OnMainFormClosed; f.Dispose(); }
            }
            catch { }
            if (object.ReferenceEquals(_form, f)) _form = null;
            Mem.Trim();
            // 关闭瞬间可能还有待处理的窗口消息/终结器，300ms 后再收一次更干净
            System.Windows.Forms.Timer t = new System.Windows.Forms.Timer();
            t.Interval = 300;
            t.Tick += delegate
            {
                t.Stop();
                t.Dispose();
                Mem.Trim();
            };
            t.Start();
        }

        // 监听「再次启动程序」的唤醒请求（UI 线程 Timer 轮询请求文件，最可靠）
        public void StartShowListener()
        {
            string flag = Path.Combine(Prefs.Dir, "show.request");
            try { if (File.Exists(flag)) File.Delete(flag); } catch { }
            System.Windows.Forms.Timer tm = new System.Windows.Forms.Timer();
            _showTimer = tm;
            tm.Interval = 500;
            tm.Tick += delegate
            {
                try
                {
                    if (File.Exists(flag))
                    {
                        try { File.Delete(flag); } catch { }
                        ShowForm();
                    }
                }
                catch (Exception ex) { try { Prefs.Log("打开主界面失败: " + ex); } catch { } }
            };
            tm.Start();
        }
    }

    // ========================= 双版本互斥 =========================
    // C# 版和 C++ 版抢同一个 HID 通道和同一个默认播放设备，所以只允许一个生效。
    // 用命名互斥量做判断：一次内核调用，进程只多 1 个句柄，几乎不占资源。
    internal static class Guard
    {
        public const string MutexCommon = "Global\\MCHOSE-AutoSwitch-Common-v1";
        public const string MutexCSharp = "Global\\MCHOSE-AutoSwitch-Exe-v1";
        public const string MutexCpp = "Global\\MCHOSE-AutoSwitch-Cpp-v1";

        private const string RegPath = "Software\\MCHOSE-AutoSwitch";
        private const string RegValue = "RunningVersion";

        // 试探另一个版本的互斥量是否被占用，不做任何进程枚举
        public static bool OtherRunning(bool selfIsCSharp)
        {
            try
            {
                using (Mutex m = Mutex.OpenExisting(selfIsCSharp ? MutexCpp : MutexCSharp)) { return true; }
            }
            catch { return false; }
        }

        public static void SetRunningMark(string who)
        {
            try
            {
                Microsoft.Win32.RegistryKey k = Microsoft.Win32.Registry.CurrentUser.CreateSubKey(RegPath);
                if (k != null) { k.SetValue(RegValue, who); k.Close(); }
            }
            catch { }
        }

        public static string GetRunningMark()
        {
            try
            {
                Microsoft.Win32.RegistryKey k = Microsoft.Win32.Registry.CurrentUser.OpenSubKey(RegPath);
                if (k == null) return "";
                object v = k.GetValue(RegValue);
                k.Close();
                return v == null ? "" : v.ToString();
            }
            catch { return ""; }
        }
    }

    // ========================= 入口 =========================
    internal static class Program
    {
        private static Mutex _mutex;
        // 共享互斥量必须用静态字段一直持有，否则被 GC 终结就等于放弃防呆
        private static Mutex _mutexCommon;

        [DllImport("kernel32.dll")]
        private static extern bool AttachConsole(int processId);

        private static void Diag(string msg)
        {
            Prefs.Log(msg);
            try { Console.WriteLine(msg); } catch { }
        }

        // --probe-battery：只读探测一次 V9 PRO 电量，不启动监控、不改任何配置
        private static int RunProbeBattery()
        {
            Prefs.Init();
            try { AttachConsole(-1); } catch { }
            try { Console.OutputEncoding = Encoding.UTF8; } catch { }
            Diag("[诊断] 电量探测开始（如果主程序正在运行，请先退出，避免抢同一个 HID 集合）");
            bool found = false;
            foreach (string p in Hid.Paths())
            {
                if (!p.ToLower().Contains("pid_385d")) continue;
                long h = Hid.Open(p);
                if (h <= 0) continue;
                if (!Hid.Caps(h).Contains("FF90")) { Hid.Close(h); continue; }
                found = true;
                Diag("[诊断] 找到 MCHOSE V9 PRO 接收器: " + p);
                bool wrote = Hid.WriteCmd(h, Hid.BatteryCmd, 300);
                string raw = Hid.ReadBattery(h, 800);
                int pct, st;
                bool ok = Hid.TryParseBattery(raw, out pct, out st);
                Diag("[诊断] 发送 55 65 01，写入=" + (wrote ? "成功" : "失败") + "，原始回复=" + raw);
                if (ok)
                {
                    string sn = Engine.BatteryStatusName(st);
                    Diag("[诊断] 电量=" + pct + "%，状态字节=0x" + st.ToString("X2")
                        + (sn.Length > 0 ? "（" + sn + "）" : ""));
                }
                else Diag("[诊断] 未收到有效电量回复（可能固件不支持、耳机休眠，或 MCHOSE HUB 占用）");
                Hid.Close(h);
                return ok ? 0 : 3;
            }
            if (!found) Diag("[诊断] 未找到 V9 PRO 接收器（USB\\VID_291D&PID_385D，UsagePage 0xFF90）");
            return 2;
        }

        [STAThread]
        private static void Main(string[] args)
        {
            // 必须先声明 DPI 感知，再创建任何窗口，否则 150% 缩放下整窗会被位图拉伸、字体发虚
            Dpi.Init();

            if (args != null && args.Length > 0 && args[0] == "--probe-battery")
            {
                Environment.Exit(RunProbeBattery());
            }

            // 命令行自检：--test-switch 立即切到配置的目标设备后退出
            if (args != null && args.Length > 0 && args[0] == "--test-switch")
            {
                Prefs.Init();
                string target = Prefs.OfflineId;
                if (string.IsNullOrEmpty(target))
                {
                    Endpoint d = Audio.PickDefaultOffline();
                    if (d != null) target = d.Id;
                }
                Prefs.Log("[自检] 目标=" + Audio.NameOf(target) + " 当前=" + Audio.NameOf(Audio.GetDefaultId()));
                string res = Audio.SetDefault(target);
                Thread.Sleep(200);
                bool ok = Audio.GetDefaultId() == target;
                Prefs.Log("[自检] SetDefault 返回 " + res + " 生效=" + (ok ? "是" : "否"));
                Environment.Exit(ok ? 0 : 2);
            }

            bool created;
            _mutex = new Mutex(true, "Global\\MCHOSE-AutoSwitch-Exe-v1", out created);
            if (!created)
            {
                // 已经在运行：写请求文件让它把主界面弹出来，然后退出
                try
                {
                    Prefs.Init();
                    File.WriteAllText(Path.Combine(Prefs.Dir, "show.request"), DateTime.Now.ToString("O"));
                }
                catch
                {
                    MessageBox.Show("MCHOSE 自动切换已经在运行了，请查看任务栏右下角的托盘图标。",
                        "MCHOSE 自动切换", MessageBoxButtons.OK, MessageBoxIcon.Information);
                }
                return;
            }

            // 再抢两版共享的互斥量：抢不到说明另一个版本已经在管设备了
            bool createdCommon;
            _mutexCommon = new Mutex(true, Guard.MutexCommon, out createdCommon);
            if (!createdCommon)
            {
                string who = Guard.GetRunningMark();
                string other = who == "C++"
                    ? "C++ 版（MCHOSE-AutoSwitch-Cpp.exe）"
                    : (who == "C#" ? "C# 版（MCHOSE-AutoSwitch.exe）" : "另一个版本");
                MessageBox.Show(
                    "检测到 " + other + " 已经在运行。\n\n"
                    + "两个版本会抢同一个耳机接收器通道，只能有一个生效。\n"
                    + "本程序（C# 版）现在退出，不会接管设备。\n\n"
                    + "想换用本版本的话，请先在托盘退出另一个版本，再启动本程序。",
                    "MCHOSE 耳机自动切换", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            Guard.SetRunningMark("C#");

            Prefs.Init();

            // 若上次自动更新替换失败，旧进程会被助手重新拉起；这里把失败原因提示出来
            try
            {
                string failMarker = Path.Combine(Prefs.Dir, "update-failed.txt");
                if (File.Exists(failMarker))
                {
                    string failMsg = File.ReadAllText(failMarker, Encoding.UTF8).Trim();
                    try { File.Delete(failMarker); } catch { }
                    MessageBox.Show("上次自动更新失败，已恢复旧版本：" + (failMsg.Length > 0 ? "\n" + failMsg : ""),
                        "MCHOSE 自动切换", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                }
            }
            catch { }

            // 首次运行：自动选一个合理的默认目标扬声器
            if (string.IsNullOrEmpty(Prefs.OfflineId))
            {
                Endpoint def = Audio.PickDefaultOffline();
                if (def != null)
                {
                    Prefs.OfflineId = def.Id;
                    Prefs.OfflineName = def.Name;
                    Prefs.Save();
                    Prefs.Log("首次运行，默认「断开后切换到」=" + def.Name);
                }
                else Prefs.Log("首次运行但没找到可用的输出设备");
            }

            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.ThreadException += delegate (object s, ThreadExceptionEventArgs e)
            {
                Prefs.Log("未处理异常: " + e.Exception.Message);
            };
            AppDomain.CurrentDomain.UnhandledException += delegate (object s, UnhandledExceptionEventArgs e)
            {
                Prefs.Log("致命异常: " + e.ExceptionObject);
            };
            Application.Run(new TrayApp());
        }
    }
}

