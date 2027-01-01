using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;
using System.Windows.Threading;
using System.Xml;
using Microsoft.Win32;

namespace MCHoseUi
{
    public class MainWindow
    {
        private Window _w;
        private EngineClient _client;
        private Action<Action> _dispatch;

        // 控件
        private Ellipse _dotConn;
        private TextBlock _txtConnState, _txtReceiver, _txtBattery, _txtDefault, _txtTarget, _txtPhoneState, _txtPhoneDetail, _txtPhoneHint, _txtVersion;
        private Border _pauseBadge;
        private Button _btnPause, _btnBatteryNow, _btnTestSwitch, _btnRefreshDevices, _btnPhoneRefresh, _btnPhoneToggle;
        private Button _btnMicMute, _btnSave, _btnCopyLog, _btnOpenDir, _btnDiag, _btnClassic, _btnCheckUpdate, _btnLogToggle;
        private Button _btnPollMinus, _btnPollPlus, _btnBattMinus, _btnBattPlus;
        private TextBox _txtPollValue, _txtBattValue, _txtLog;
        private TextBlock _txtDirty, _txtToast, _txtMicName, _txtMicLevel, _txtMicVolPct, _txtMicBadge;
        private ComboBox _cmbTheme, _cmbOffline, _cmbOnline, _cmbPhone;
        private CheckBox _chkMicAuto, _chkPhoneAuto, _chkPhoneOffline, _chkPhoneReconnect, _chkAutoStart, _chkTrayBattery, _chkLowBattery, _chkAutoUpdate;
        private Slider _sldMicVol;
        private Grid _micLevelTrack;
        private Border _micLevelFill;
        private Border _logPanel;

        // 状态缓存
        private bool _connected;
        private bool _paused;
        private int _online = -1;
        private int _receiver = -1;
        private bool _conflict;
        private bool _saving;
        private bool _dirty;
        private bool _syncing;
        private bool _closing;
        private string _srvOfflineId = "";
        private string _srvOnlineId = "";
        private string _srvPhoneId = "";
        private string _srvPhoneName = "";
        private int _srvPollMs = 100;
        private int _srvBattMin = 15;
        private bool _srvPhoneConnected;
        private bool _srvPhoneConnectable;
        private string _phoneSelectedId = "";
        private string _endpointSig = null;
        private string _pendingEndpointSig = null;
        private List<ComboItem> _offlineItems = new List<ComboItem>();
        private List<ComboItem> _onlineItems = new List<ComboItem>();
        private List<ComboItem> _phoneItems = new List<ComboItem>();
        private List<ComboItem> _pendingEndpoints = null;
        private string _phoneSig = "";
        private string _pendingPhoneSig = null;
        private List<ComboItem> _pendingPhoneItems = null;
        private bool _pendingPhoneEnabled = true;
        private bool _logOpen;
        private int _lastLogSeq = -1;
        private bool _logPending;
        private bool _volSyncing;
        private long _volHoldUntil = 0;
        private int _pendingVol = -1;
        private DispatcherTimer _volTimer;
        private DispatcherTimer _toastTimer;
        private bool _micTargetOk = false;
        private bool _micMuted = false;
        private int _micVol = 100;
        private int _micLevel = 0;
        private string _micName = "";
        private bool _micMonitorWanted = false;

        // 主题
        private string _themeMode = "system";
        private bool _dark = false;
        private Dictionary<string, string> _palette = new Dictionary<string, string>();
        private HwndSource _hwndSource;
        private string _uiIniPath;
        private bool _prefLogOpen = false;
        private double _prefW = 960, _prefH = 680, _prefL = double.NaN, _prefT = double.NaN;
        private string[] _themeKeys = new string[] { "system", "light", "dark" };

        private const int DwmwaUseImmersiveDarkMode = 20;
        private const int DwmwaUseImmersiveDarkModeOld = 19;
        private const int DwmwaCaptionColor = 35;
        private const int DwmwaTextColor = 36;

        [DllImport("dwmapi.dll")]
        private static extern int DwmSetWindowAttribute(IntPtr hwnd, int attr, ref int val, int size);

        public class ComboItem
        {
            public string Id;
            public string Name;
            public ComboItem(string id, string name) { Id = id; Name = name; }
            public override string ToString() { return Name; }
        }

        public MainWindow()
        {
            _dispatch = delegate(Action a)
            {
                if (_w != null && !_closing) _w.Dispatcher.BeginInvoke(a);
            };
            _w = LoadWindow();
            LoadUiPrefs();
            Bind();
            ApplyInitialPrefs();
            WireEvents();
            _w.Loaded += OnLoaded;
            _w.Closing += OnClosing;
            _w.SourceInitialized += OnSourceInitialized;
            _w.StateChanged += OnWindowStateChanged;
            _w.IsVisibleChanged += OnVisibleChanged;

            _volTimer = new DispatcherTimer();
            _volTimer.Interval = TimeSpan.FromMilliseconds(55);
            _volTimer.Tick += OnVolTimerTick;
            _toastTimer = new DispatcherTimer();
            _toastTimer.Interval = TimeSpan.FromSeconds(4.5);
            _toastTimer.Tick += OnToastTimerTick;

            _client = new EngineClient(_dispatch);
            _client.ConnectionChanged = OnConnectionChanged;
            _client.StateReceived = OnStateReceived;
            _client.MicReceived = OnMicReceived;
            _client.LogReceived = OnLogReceived;
        }

        public Window Window { get { return _w; } }

        private static Window LoadWindow()
        {
            Assembly asm = Assembly.GetExecutingAssembly();
            using (Stream s = asm.GetManifestResourceStream("MainWindow.xaml"))
            {
                if (s == null) throw new Exception("缺少界面资源 MainWindow.xaml");
                using (XmlReader xr = XmlReader.Create(s))
                {
                    return (Window)XamlReader.Load(xr);
                }
            }
        }

        private T F<T>(string name) where T : class
        {
            object o = _w.FindName(name);
            return o as T;
        }

        private void Bind()
        {
            _dotConn = F<Ellipse>("DotConn");
            _txtConnState = F<TextBlock>("TxtConnState");
            _txtVersion = F<TextBlock>("TxtVersion");
            _txtReceiver = F<TextBlock>("TxtReceiver");
            _txtBattery = F<TextBlock>("TxtBattery");
            _txtDefault = F<TextBlock>("TxtDefault");
            _txtTarget = F<TextBlock>("TxtTarget");
            _pauseBadge = F<Border>("PauseBadge");
            _btnPause = F<Button>("BtnPause");
            _btnBatteryNow = F<Button>("BtnBatteryNow");
            _btnTestSwitch = F<Button>("BtnTestSwitch");
            _cmbTheme = F<ComboBox>("CmbTheme");
            _cmbOffline = F<ComboBox>("CmbOffline");
            _cmbOnline = F<ComboBox>("CmbOnline");
            _btnRefreshDevices = F<Button>("BtnRefreshDevices");
            _chkMicAuto = F<CheckBox>("ChkMicAuto");
            _txtMicBadge = F<TextBlock>("TxtMicBadge");
            _txtMicName = F<TextBlock>("TxtMicName");
            _micLevelTrack = F<Grid>("MicLevelTrack");
            _micLevelFill = F<Border>("MicLevelFill");
            _txtMicLevel = F<TextBlock>("TxtMicLevel");
            _sldMicVol = F<Slider>("SldMicVol");
            _txtMicVolPct = F<TextBlock>("TxtMicVolPct");
            _btnMicMute = F<Button>("BtnMicMute");
            _txtPhoneState = F<TextBlock>("TxtPhoneState");
            _txtPhoneDetail = F<TextBlock>("TxtPhoneDetail");
            _txtPhoneHint = F<TextBlock>("TxtPhoneHint");
            _cmbPhone = F<ComboBox>("CmbPhone");
            _btnPhoneRefresh = F<Button>("BtnPhoneRefresh");
            _btnPhoneToggle = F<Button>("BtnPhoneToggle");
            _chkPhoneAuto = F<CheckBox>("ChkPhoneAuto");
            _chkPhoneOffline = F<CheckBox>("ChkPhoneOffline");
            _chkPhoneReconnect = F<CheckBox>("ChkPhoneReconnect");
            _txtPollValue = F<TextBox>("TxtPollValue");
            _btnPollMinus = F<Button>("BtnPollMinus");
            _btnPollPlus = F<Button>("BtnPollPlus");
            _txtBattValue = F<TextBox>("TxtBattValue");
            _btnBattMinus = F<Button>("BtnBattMinus");
            _btnBattPlus = F<Button>("BtnBattPlus");
            _chkAutoStart = F<CheckBox>("ChkAutoStart");
            _chkTrayBattery = F<CheckBox>("ChkTrayBattery");
            _chkLowBattery = F<CheckBox>("ChkLowBattery");
            _chkAutoUpdate = F<CheckBox>("ChkAutoUpdate");
            _btnClassic = F<Button>("BtnClassic");
            _btnCheckUpdate = F<Button>("BtnCheckUpdate");
            _btnSave = F<Button>("BtnSave");
            _txtDirty = F<TextBlock>("TxtDirty");
            _txtToast = F<TextBlock>("TxtToast");
            _btnCopyLog = F<Button>("BtnCopyLog");
            _btnOpenDir = F<Button>("BtnOpenDir");
            _btnDiag = F<Button>("BtnDiag");
            _btnLogToggle = F<Button>("BtnLogToggle");
            _logPanel = F<Border>("LogPanel");
            _txtLog = F<TextBox>("TxtLog");

            try
            {
                System.Drawing.Icon ico = System.Drawing.Icon.ExtractAssociatedIcon(Assembly.GetExecutingAssembly().Location);
                if (ico != null)
                {
                    _w.Icon = System.Windows.Interop.Imaging.CreateBitmapSourceFromHIcon(
                        ico.Handle, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions());
                }
            }
            catch { }
        }

        private string UiDir()
        {
            string dir = System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "MCHOSE-AutoSwitch-Cpp");
            try { Directory.CreateDirectory(dir); } catch { }
            return dir;
        }

        private void LoadUiPrefs()
        {
            _uiIniPath = System.IO.Path.Combine(UiDir(), "ui.ini");
            if (!File.Exists(_uiIniPath)) return;
            try
            {
                string[] lines = File.ReadAllLines(_uiIniPath);
                for (int i = 0; i < lines.Length; i++)
                {
                    string ln = lines[i].Trim();
                    int eq = ln.IndexOf('=');
                    if (eq <= 0) continue;
                    string k = ln.Substring(0, eq).Trim();
                    string v = ln.Substring(eq + 1).Trim();
                    if (k == "Theme") { if (v == "light" || v == "dark" || v == "system") _themeMode = v; }
                    else if (k == "LogOpen") _prefLogOpen = (v == "1");
                    else if (k == "Width") { double.TryParse(v, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out _prefW); }
                    else if (k == "Height") { double.TryParse(v, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out _prefH); }
                    else if (k == "Left") { double.TryParse(v, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out _prefL); }
                    else if (k == "Top") { double.TryParse(v, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out _prefT); }
                }
            }
            catch { }
        }

        private void SaveUiPrefs()
        {
            try
            {
                double l = _w.Left, t = _w.Top, w = _w.Width, h = _w.Height;
                if (_w.WindowState != WindowState.Normal)
                {
                    l = _w.RestoreBounds.Left; t = _w.RestoreBounds.Top;
                    w = _w.RestoreBounds.Width; h = _w.RestoreBounds.Height;
                }
                System.Globalization.CultureInfo ci = System.Globalization.CultureInfo.InvariantCulture;
                List<string> lines = new List<string>();
                lines.Add("[ui]");
                lines.Add("Theme=" + _themeMode);
                lines.Add("LogOpen=" + (_logOpen ? "1" : "0"));
                lines.Add("Width=" + w.ToString(ci));
                lines.Add("Height=" + h.ToString(ci));
                lines.Add("Left=" + l.ToString(ci));
                lines.Add("Top=" + t.ToString(ci));
                File.WriteAllLines(_uiIniPath, lines.ToArray());
            }
            catch { }
        }

        private void ApplyInitialPrefs()
        {
            int idx = 0;
            for (int i = 0; i < _themeKeys.Length; i++) if (_themeKeys[i] == _themeMode) idx = i;
            _syncing = true;
            _cmbTheme.SelectedIndex = idx;
            _syncing = false;

            if (_prefW >= _w.MinWidth && _prefH >= _w.MinHeight)
            {
                _w.Width = _prefW;
                _w.Height = _prefH;
            }
            if (!double.IsNaN(_prefL) && !double.IsNaN(_prefT))
            {
                double vl = SystemParameters.VirtualScreenLeft, vt = SystemParameters.VirtualScreenTop;
                double vr = vl + SystemParameters.VirtualScreenWidth, vb = vt + SystemParameters.VirtualScreenHeight;
                if (_prefL + 80 > vl && _prefL < vr - 80 && _prefT + 40 > vt && _prefT < vb - 60)
                {
                    _w.WindowStartupLocation = WindowStartupLocation.Manual;
                    _w.Left = _prefL;
                    _w.Top = _prefT;
                }
            }

            _logOpen = _prefLogOpen;
            _logPanel.Visibility = _logOpen ? Visibility.Visible : Visibility.Collapsed;
            _btnLogToggle.Content = _logOpen ? "运行日志 ▾" : "运行日志 ▸";

            string sys = GetSystemTheme();
            ApplyTheme(_themeMode == "system" ? sys : _themeMode, true);
        }

        private static string GetSystemTheme()
        {
            try
            {
                using (RegistryKey k = Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize"))
                {
                    if (k != null)
                    {
                        object v = k.GetValue("AppsUseLightTheme");
                        if (v is int) return ((int)v == 0) ? "dark" : "light";
                    }
                }
            }
            catch { }
            return "light";
        }

        private static Dictionary<string, string> Palette(bool dark)
        {
            Dictionary<string, string> p = new Dictionary<string, string>();
            if (dark)
            {
                p["BgBrush"] = "#101418";
                p["CardBrush"] = "#1A2028";
                p["CardBorderBrush"] = "#2A323E";
                p["InputBgBrush"] = "#121820";
                p["InputBorderBrush"] = "#3A4656";
                p["TextPrimaryBrush"] = "#E8EEF6";
                p["TextSecondaryBrush"] = "#A7B2C2";
                p["TextMutedBrush"] = "#7C8798";
                p["PrimaryBrush"] = "#35C99A";
                p["PrimaryHoverBrush"] = "#48D9AC";
                p["PrimaryPressedBrush"] = "#2AB087";
                p["OnPrimaryBrush"] = "#07130F";
                p["DangerBrush"] = "#F07167";
                p["DangerHoverBrush"] = "#F78A81";
                p["WarnBrush"] = "#E6A84B";
                p["InfoBrush"] = "#4DD0E1";
                p["SuccessBrush"] = "#3DD59E";
                p["TrackBrush"] = "#2B3440";
                p["BtnBgBrush"] = "#1F2833";
                p["BtnHoverBrush"] = "#26313F";
                p["BtnPressedBrush"] = "#2D3949";
                p["BtnBorderBrush"] = "#3A4656";
                p["LogBgBrush"] = "#0D1116";
                p["SelectionBrush"] = "#1E3A34";
            }
            else
            {
                p["BgBrush"] = "#F3F5F9";
                p["CardBrush"] = "#FFFFFF";
                p["CardBorderBrush"] = "#E4E9F1";
                p["InputBgBrush"] = "#FFFFFF";
                p["InputBorderBrush"] = "#D3DBE6";
                p["TextPrimaryBrush"] = "#1E2733";
                p["TextSecondaryBrush"] = "#586575";
                p["TextMutedBrush"] = "#8B96A7";
                p["PrimaryBrush"] = "#2F948C";
                p["PrimaryHoverBrush"] = "#38A59C";
                p["PrimaryPressedBrush"] = "#24756F";
                p["OnPrimaryBrush"] = "#FFFFFF";
                p["DangerBrush"] = "#D9534F";
                p["DangerHoverBrush"] = "#E36460";
                p["WarnBrush"] = "#D08A1E";
                p["InfoBrush"] = "#0E8FA3";
                p["SuccessBrush"] = "#11976B";
                p["TrackBrush"] = "#E6ECF3";
                p["BtnBgBrush"] = "#FFFFFF";
                p["BtnHoverBrush"] = "#F2F6FB";
                p["BtnPressedBrush"] = "#E6EDF5";
                p["BtnBorderBrush"] = "#D8E0EA";
                p["LogBgBrush"] = "#F8FAFC";
                p["SelectionBrush"] = "#DCEFEC";
            }
            return p;
        }

        public void ApplyTheme()
        {
            ApplyTheme(_themeMode == "system" ? GetSystemTheme() : _themeMode, false);
        }

        private void ApplyTheme(string mode, bool initial)
        {
            bool dark = (mode == "dark");
            _palette = Palette(dark);
            foreach (KeyValuePair<string, string> kv in _palette)
            {
                SolidColorBrush b = new SolidColorBrush((Color)ColorConverter.ConvertFromString(kv.Value));
                b.Freeze();
                _w.Resources[kv.Key] = b;
            }
            _dark = dark;
            ApplyWindowChrome();
            UpdateMicVisual();
            UpdateToastBrush();
        }

        private void ApplyWindowChrome()
        {
            IntPtr h = IntPtr.Zero;
            try { h = new WindowInteropHelper(_w).Handle; } catch { }
            if (h == IntPtr.Zero) return;
            int dark = _dark ? 1 : 0;
            int r = DwmSetWindowAttribute(h, DwmwaUseImmersiveDarkMode, ref dark, 4);
            if (r != 0) DwmSetWindowAttribute(h, DwmwaUseImmersiveDarkModeOld, ref dark, 4);
            if (_dark)
            {
                int caption = 0x00181410;
                int text = 0x00F6EEE8;
                DwmSetWindowAttribute(h, DwmwaCaptionColor, ref caption, 4);
                DwmSetWindowAttribute(h, DwmwaTextColor, ref text, 4);
            }
            else
            {
                int caption = 0x00F9F5F3;
                int text = 0x0033271E;
                DwmSetWindowAttribute(h, DwmwaCaptionColor, ref caption, 4);
                DwmSetWindowAttribute(h, DwmwaTextColor, ref text, 4);
            }
        }

        private Brush Res(string key, string fallback)
        {
            object o = _w.Resources[key];
            if (o is Brush) return (Brush)o;
            return new SolidColorBrush((Color)ColorConverter.ConvertFromString(_palette.ContainsKey(key) ? _palette[key] : fallback));
        }

        private void OnSourceInitialized(object sender, EventArgs e)
        {
            IntPtr h = new WindowInteropHelper(_w).Handle;
            _hwndSource = HwndSource.FromHwnd(h);
            if (_hwndSource != null) _hwndSource.AddHook(WndHook);
            ApplyWindowChrome();
        }

        private IntPtr WndHook(IntPtr hwnd, int msg, IntPtr wParam, IntPtr lParam, ref bool handled)
        {
            if (msg == 0x001A) // WM_SETTINGCHANGE
            {
                string s = "";
                try { if (lParam != IntPtr.Zero) s = Marshal.PtrToStringUni(lParam); } catch { }
                if (_themeMode == "system" && s == "ImmersiveColorSet")
                {
                    _dispatch(delegate { ApplyTheme(); });
                }
            }
            return IntPtr.Zero;
        }

        private void OnLoaded(object sender, RoutedEventArgs e)
        {
            _client.Start();
            Thread boot = new Thread(delegate()
            {
                Thread.Sleep(450);
                if (!_client.Connected)
                {
                    bool ok = EngineClient.EnsureEngineRunning();
                    if (!ok)
                    {
                        _dispatch(delegate { Toast("未找到引擎程序 MCHOSE-AutoSwitch-Cpp.exe，或引擎启动失败，请确认它与本界面在同一目录", true); });
                    }
                }
            });
            boot.IsBackground = true;
            boot.Start();
            if (_logOpen) RequestLog();
            UpdateMicMonitor();
        }

        private void OnClosing(object sender, System.ComponentModel.CancelEventArgs e)
        {
            _closing = true;
            SaveUiPrefs();
            try { _client.SetMicMonitor(false); } catch { }
            try { _client.Stop(); } catch { }
            if (_hwndSource != null)
            {
                try { _hwndSource.RemoveHook(WndHook); } catch { }
                _hwndSource = null;
            }
        }

        private void OnWindowStateChanged(object sender, EventArgs e)
        {
            UpdateMicMonitor();
        }

        private void OnVisibleChanged(object sender, DependencyPropertyChangedEventArgs e)
        {
            UpdateMicMonitor();
        }

        private void UpdateMicMonitor()
        {
            if (_w == null || _client == null) return;
            bool want = _w.IsVisible && _w.WindowState != WindowState.Minimized;
            if (want == _micMonitorWanted) return;
            _micMonitorWanted = want;
            _client.SetMicMonitor(want);
        }

        private void WireEvents()
        {
            _cmbTheme.SelectionChanged += delegate
            {
                if (_syncing) return;
                int i = _cmbTheme.SelectedIndex;
                if (i >= 0 && i < _themeKeys.Length)
                {
                    _themeMode = _themeKeys[i];
                    ApplyTheme();
                    SaveUiPrefs();
                    Toast("主题已切换为：" + ((ComboBoxItem)_cmbTheme.SelectedItem).Content);
                }
            };

            _btnPause.Click += delegate
            {
                Dictionary<string, object> req = EngineClient.Cmd("set_pause");
                req["pause"] = !_paused;
                _client.Request(req, delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "操作失败"), true); return; }
                    _client.RequestState();
                });
            };
            _btnBatteryNow.Click += delegate
            {
                _client.Request(EngineClient.Cmd("battery_now"), delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "操作失败"), true); return; }
                    Toast("正在获取耳机电量…");
                    _client.RequestState();
                });
            };
            _btnTestSwitch.Click += delegate
            {
                string oid = SelectedComboId(_cmbOffline, _offlineItems);
                if (string.IsNullOrEmpty(oid)) { Toast("请先选择目标扬声器", true); return; }
                Dictionary<string, object> req = EngineClient.Cmd("test_switch");
                req["offlineId"] = oid;
                _client.Request(req, delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "切换失败"), true); return; }
                    Toast("已尝试切到：" + J.S(r, "target", "目标扬声器"));
                    _client.RequestState();
                });
            };
            _btnRefreshDevices.Click += delegate
            {
                _client.Request(EngineClient.Cmd("refresh_devices"), delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "刷新失败"), true); return; }
                    Toast("已刷新播放设备列表");
                    _client.RequestState();
                });
            };

            _cmbOffline.SelectionChanged += delegate { if (!_syncing) MarkDirty(); };
            _cmbOnline.SelectionChanged += delegate { if (!_syncing) MarkDirty(); };
            _cmbPhone.SelectionChanged += OnPhoneSelectionChanged;

            _btnPhoneRefresh.Click += delegate
            {
                _client.Request(EngineClient.Cmd("phone_refresh"), delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "刷新失败"), true); return; }
                    Toast("正在查找已配对手机…");
                    _client.RequestState();
                });
            };
            _btnPhoneToggle.Click += delegate
            {
                _client.Request(EngineClient.Cmd("phone_toggle"), delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "操作失败"), true); return; }
                    string act = J.S(r, "action", "");
                    Toast(act == "disconnect" ? "正在断开手机蓝牙音频…" : "正在连接手机蓝牙音频…");
                    _client.RequestState();
                });
            };
            _chkMicAuto.Checked += OnSettingClick;
            _chkMicAuto.Unchecked += OnSettingClick;
            _chkPhoneAuto.Checked += OnSettingClick;
            _chkPhoneAuto.Unchecked += OnSettingClick;
            _chkPhoneOffline.Checked += OnSettingClick;
            _chkPhoneOffline.Unchecked += OnSettingClick;
            _chkPhoneReconnect.Checked += OnSettingClick;
            _chkPhoneReconnect.Unchecked += OnSettingClick;
            _chkAutoStart.Checked += OnSettingClick;
            _chkAutoStart.Unchecked += OnSettingClick;
            _chkTrayBattery.Checked += OnSettingClick;
            _chkTrayBattery.Unchecked += OnSettingClick;
            _chkLowBattery.Checked += OnSettingClick;
            _chkLowBattery.Unchecked += OnSettingClick;
            _chkAutoUpdate.Checked += OnSettingClick;
            _chkAutoUpdate.Unchecked += OnSettingClick;

            _btnMicMute.Click += delegate
            {
                if (!_micTargetOk) return;
                Dictionary<string, object> req = EngineClient.Cmd("mic_set_mute");
                req["muted"] = !_micMuted;
                _client.Request(req, delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "操作失败"), true); return; }
                    _micMuted = J.B(r, "muted", _micMuted);
                    UpdateMicVisual();
                });
            };
            _sldMicVol.ValueChanged += OnVolChanged;
            _sldMicVol.PreviewMouseWheel += delegate(object s, MouseWheelEventArgs e)
            {
                if (!_sldMicVol.IsEnabled) return;
                int d = e.Delta > 0 ? 2 : -2;
                double nv = _sldMicVol.Value + d;
                if (nv < 0) nv = 0;
                if (nv > 100) nv = 100;
                _sldMicVol.Value = nv;
                e.Handled = true;
            };
            _micLevelTrack.SizeChanged += delegate { UpdateMicLevelBar(); };

            _txtPollValue.TextChanged += delegate { if (!_syncing) MarkDirty(); };
            _txtPollValue.LostFocus += delegate { CommitPollText(); };
            _txtPollValue.KeyDown += delegate(object s, KeyEventArgs e)
            {
                if (e.Key == Key.Enter) { CommitPollText(); e.Handled = true; }
            };
            _txtBattValue.TextChanged += delegate { if (!_syncing) MarkDirty(); };
            _txtBattValue.LostFocus += delegate { CommitBattText(); };
            _txtBattValue.KeyDown += delegate(object s, KeyEventArgs e)
            {
                if (e.Key == Key.Enter) { CommitBattText(); e.Handled = true; }
            };
            _btnPollMinus.Click += delegate { AdjustPoll(-20); };
            _btnPollPlus.Click += delegate { AdjustPoll(20); };
            _btnBattMinus.Click += delegate { AdjustBatt(-1); };
            _btnBattPlus.Click += delegate { AdjustBatt(1); };
            _txtPollValue.PreviewMouseWheel += delegate(object s, MouseWheelEventArgs e)
            {
                AdjustPoll(e.Delta > 0 ? 20 : -20);
                e.Handled = true;
            };
            _txtBattValue.PreviewMouseWheel += delegate(object s, MouseWheelEventArgs e)
            {
                AdjustBatt(e.Delta > 0 ? 1 : -1);
                e.Handled = true;
            };

            _btnSave.Click += delegate { DoSave(); };
            _btnCopyLog.Click += delegate
            {
                _client.Request(EngineClient.Cmd("copy_log"), delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "复制失败"), true); return; }
                    Toast("运行日志已复制到剪贴板");
                });
            };
            _btnOpenDir.Click += delegate
            {
                _client.Request(EngineClient.Cmd("open_data_dir"), delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) Toast(J.S(r, "error", "打开失败"), true);
                });
            };
            _btnDiag.Click += delegate
            {
                _client.Request(EngineClient.Cmd("export_diag"), delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { ShowInfoDialog("导出诊断包", J.S(r, "error", "导出失败"), false); return; }
                    string path = J.S(r, "path", "");
                    bool isZip = J.B(r, "isZip", false);
                    string msg = isZip
                        ? "诊断包已导出：\n" + path + "\n\n可直接发给开发者排查问题。诊断包不包含手机设备 ID/名称，也不会上传到网络。"
                        : "系统 tar 打包失败，已改为导出为文件夹：\n" + path + "\n\n可将该文件夹压缩后发给开发者排查问题。";
                    ShowInfoDialog("导出诊断包", msg, isZip);
                });
            };
            _btnCheckUpdate.Click += delegate
            {
                _client.Request(EngineClient.Cmd("check_update"), delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "检查更新失败"), true); return; }
                    Toast("正在检查更新…");
                });
            };
            _btnClassic.Click += delegate
            {
                _client.Request(EngineClient.Cmd("open_classic"), delegate(Dictionary<string, object> r)
                {
                    if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "打开失败"), true); return; }
                    Toast("已打开旧版界面（备用）");
                });
            };
            _btnLogToggle.Click += delegate
            {
                _logOpen = !_logOpen;
                _logPanel.Visibility = _logOpen ? Visibility.Visible : Visibility.Collapsed;
                _btnLogToggle.Content = _logOpen ? "运行日志 ▾" : "运行日志 ▸";
                if (_logOpen)
                {
                    _lastLogSeq = -1;
                    RequestLog();
                }
                SaveUiPrefs();
            };
        }

        private void OnSettingClick(object sender, RoutedEventArgs e)
        {
            if (_syncing) return;
            MarkDirty();
        }

        private void OnPhoneSelectionChanged(object sender, SelectionChangedEventArgs e)
        {
            if (_syncing) return;
            int pidx = _cmbPhone.SelectedIndex;
            if (pidx < 0 || pidx >= _phoneItems.Count) return;
            ComboItem ci = _phoneItems[pidx];
            if (ci == null || string.IsNullOrEmpty(ci.Id)) return;
            if (ci.Id == _srvPhoneId) { _phoneSelectedId = ci.Id; return; }
            _phoneSelectedId = ci.Id;
            Dictionary<string, object> req = EngineClient.Cmd("select_phone");
            req["deviceId"] = ci.Id;
            req["deviceName"] = ci.Name;
            _client.Request(req, delegate(Dictionary<string, object> r)
            {
                if (!J.B(r, "ok", false)) { Toast(J.S(r, "error", "选择手机失败"), true); return; }
                Toast("手机音频设备：" + ci.Name);
                _client.RequestState();
            });
        }

        private void OnVolChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
        {
            int v = (int)Math.Round(_sldMicVol.Value);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            _txtMicVolPct.Text = v + "%";
            if (_volSyncing) return;
            if (!_micTargetOk) return;
            _pendingVol = v;
            _volHoldUntil = Environment.TickCount + 400;
            _volTimer.Stop();
            _volTimer.Start();
        }

        private void OnVolTimerTick(object sender, EventArgs e)
        {
            _volTimer.Stop();
            if (_pendingVol < 0 || !_micTargetOk) return;
            int v = _pendingVol;
            _pendingVol = -1;
            Dictionary<string, object> req = EngineClient.Cmd("mic_set_volume");
            req["value"] = v;
            _client.Request(req, delegate(Dictionary<string, object> r)
            {
                if (!J.B(r, "ok", false)) Toast(J.S(r, "error", "设置音量失败"), true);
            });
        }

        private void OnToastTimerTick(object sender, EventArgs e)
        {
            _toastTimer.Stop();
            _txtToast.Text = "";
        }

        private void Toast(string msg, bool error = false)
        {
            if (_w == null) return;
            _txtToast.Text = msg ?? "";
            _txtToast.Tag = error ? "err" : "info";
            _txtToast.Foreground = error ? Res("DangerBrush", "#D9534F") : Res("TextSecondaryBrush", "#586575");
            _toastTimer.Stop();
            _toastTimer.Start();
        }

        private void UpdateToastBrush()
        {
            if (_txtToast == null) return;
            // 只刷新颜色，不改变文字
            _txtToast.Foreground = _txtToast.Text.Length > 0 && _txtToast.Tag != null && (string)_txtToast.Tag == "err"
                ? Res("DangerBrush", "#D9534F") : Res("TextSecondaryBrush", "#586575");
        }

        private void MarkDirty()
        {
            if (_dirty) return;
            _dirty = true;
            _txtDirty.Visibility = Visibility.Visible;
        }

        private void ClearDirty()
        {
            _dirty = false;
            _txtDirty.Visibility = Visibility.Collapsed;
        }

        private int ParseInt(string s, int def, int min, int max)
        {
            int v;
            if (!int.TryParse((s ?? "").Trim(), out v)) v = def;
            if (v < min) v = min;
            if (v > max) v = max;
            return v;
        }

        private void CommitPollText()
        {
            int v = ParseInt(_txtPollValue.Text, _srvPollMs, 60, 3000);
            if (_txtPollValue.Text != v.ToString())
            {
                _syncing = true;
                _txtPollValue.Text = v.ToString();
                _syncing = false;
            }
        }

        private void CommitBattText()
        {
            int v = ParseInt(_txtBattValue.Text, _srvBattMin, 0, 1440);
            if (_txtBattValue.Text != v.ToString())
            {
                _syncing = true;
                _txtBattValue.Text = v.ToString();
                _syncing = false;
            }
        }

        private void AdjustPoll(int d)
        {
            int cur = ParseInt(_txtPollValue.Text, _srvPollMs, 60, 3000);
            int v = cur + d;
            if (v < 60) v = 60;
            if (v > 3000) v = 3000;
            _syncing = true;
            _txtPollValue.Text = v.ToString();
            _syncing = false;
            MarkDirty();
        }

        private void AdjustBatt(int d)
        {
            int cur = ParseInt(_txtBattValue.Text, _srvBattMin, 0, 1440);
            int v = cur + d;
            if (v < 0) v = 0;
            if (v > 1440) v = 1440;
            _syncing = true;
            _txtBattValue.Text = v.ToString();
            _syncing = false;
            MarkDirty();
        }

        private static List<string> DisplayList(List<ComboItem> items)
        {
            List<string> names = new List<string>();
            for (int i = 0; i < items.Count; i++) names.Add(items[i].Name);
            return names;
        }

        private static string SelectedComboId(ComboBox cb, List<ComboItem> items)
        {
            int idx = cb.SelectedIndex;
            if (idx < 0 || idx >= items.Count) return "";
            return items[idx].Id ?? "";
        }

        private static bool SelectComboById(ComboBox cb, List<ComboItem> items, string id)
        {
            if (id == null) id = "";
            for (int i = 0; i < items.Count; i++)
            {
                if ((items[i].Id ?? "") == id)
                {
                    cb.SelectedIndex = i;
                    return true;
                }
            }
            return false;
        }

        private void OnConnectionChanged(bool ok)
        {
            _connected = ok;
            if (ok)
            {
                Toast("已连接引擎");
                _client.RequestState();
                UpdateMicMonitor();
                if (_logOpen) RequestLog();
            }
            else
            {
                _saving = false;
                _btnSave.IsEnabled = true;
                _dotConn.Fill = Res("TextMutedBrush", "#8B96A7");
                _txtConnState.Text = "引擎未连接，正在重连…";
                if (_txtVersion != null) _txtVersion.Text = "—";
                _pauseBadge.Visibility = Visibility.Collapsed;
                Toast("与引擎的连接已断开，正在重连…", true);
            }
        }

        private void RequestLog()
        {
            if (_logPending) return;
            _logPending = true;
            _client.Request(EngineClient.Cmd("get_log"), delegate(Dictionary<string, object> r)
            {
                _logPending = false;
                if (J.B(r, "ok", false))
                {
                    _lastLogSeq = J.I(r, "logSeq", _lastLogSeq);
                    SetLogText(J.S(r, "log", ""));
                }
            });
        }

        private void SetLogText(string text)
        {
            _txtLog.Text = text ?? "";
            _txtLog.ScrollToEnd();
        }

        private void OnLogReceived(Dictionary<string, object> r)
        {
            if (!J.B(r, "ok", false)) return;
            _lastLogSeq = J.I(r, "logSeq", _lastLogSeq);
            SetLogText(J.S(r, "log", ""));
        }

        private void OnStateReceived(Dictionary<string, object> resp)
        {
            if (!J.B(resp, "ok", false)) return;
            Dictionary<string, object> st = J.Sub(resp, "state");
            if (st == null) return;

            int online = J.I(st, "online", -1);
            int receiver = J.I(st, "receiver", -1);
            bool paused = J.B(st, "paused", false);
            bool conflict = J.B(st, "conflict", false);
            _online = online;
            _receiver = receiver;
            _paused = paused;
            _conflict = conflict;
            string ver = J.S(st, "version", "");
            _txtVersion.Text = ver.Length > 0 ? ver : "—";

            // 顶部状态
            Brush primary = Res("PrimaryBrush", "#2F948C");
            Brush info = Res("InfoBrush", "#0E8FA3");
            Brush success = Res("SuccessBrush", "#11976B");
            Brush danger = Res("DangerBrush", "#D9534F");
            Brush warn = Res("WarnBrush", "#D08A1E");
            Brush muted = Res("TextMutedBrush", "#8B96A7");
            Brush textMain = Res("TextPrimaryBrush", "#1E2733");
            Brush textSub = Res("TextSecondaryBrush", "#586575");
            if (conflict)
            {
                _dotConn.Fill = warn;
                _txtConnState.Text = "另一个版本正在运行";
                _pauseBadge.Visibility = Visibility.Collapsed;
            }
            else if (paused)
            {
                _dotConn.Fill = warn;
                _txtConnState.Text = "监控已暂停";
                _pauseBadge.Visibility = Visibility.Visible;
            }
            else if (online == 1)
            {
                _dotConn.Fill = success;
                _txtConnState.Text = "耳机已连接";
                _pauseBadge.Visibility = Visibility.Collapsed;
            }
            else if (online == 0)
            {
                _dotConn.Fill = danger;
                _txtConnState.Text = "耳机已断开";
                _pauseBadge.Visibility = Visibility.Collapsed;
            }
            else
            {
                _dotConn.Fill = muted;
                _txtConnState.Text = "正在检测耳机…";
                _pauseBadge.Visibility = Visibility.Collapsed;
            }
            _btnPause.Content = paused ? "恢复监控" : "暂停监控";

            _txtReceiver.Text = receiver == 1 ? "已连接" : (receiver == 0 ? "未检测到" : "检测中…");
            _txtReceiver.Foreground = receiver == 1 ? success : (receiver == 0 ? danger : muted);
            string defName = J.S(st, "defaultName", "(无)");
            _txtDefault.Text = defName;
            _txtDefault.Foreground = defName.IndexOf("MCHOSE", StringComparison.OrdinalIgnoreCase) >= 0 ? primary : textMain;
            string tgtName = J.S(st, "targetName", "…");
            _txtTarget.Text = tgtName;
            _txtTarget.Foreground = tgtName.IndexOf("MCHOSE", StringComparison.OrdinalIgnoreCase) >= 0 ? primary : textSub;

            // 电量
            Dictionary<string, object> bat = J.Sub(st, "battery");
            if (bat != null)
            {
                int pct = J.I(bat, "pct", -1);
                int bst = J.I(bat, "status", -1);
                string sname = J.S(bat, "statusName", "");
                int berr = J.I(bat, "error", 0);
                bool bq = J.B(bat, "querying", false);
                string upd = J.S(bat, "updated", "");
                string bt;
                Brush bcol = muted;
                if (bq) { bt = "查询中…"; bcol = info; }
                else if (bst == 26) { bt = "休眠" + (upd.Length > 0 ? " · " + upd : ""); bcol = muted; }
                else if (pct >= 0)
                {
                    bt = pct + "%";
                    if (sname.Length > 0) bt += " · " + sname;
                    if (upd.Length > 0) bt += " · " + upd;
                    if (bst == 3) bcol = info;
                    else if (bst == 4) bcol = success;
                    else if (pct <= 20) bcol = danger;
                    else if (pct <= 40) bcol = warn;
                    else bcol = success;
                }
                else if (berr == 4) bt = "当前固件不支持";
                else if (berr == 2) bt = "已暂停";
                else if (berr == 3) bt = "耳机未连接";
                else if (berr == 1) bt = "暂无数据（未收到回复）";
                else bt = "暂无数据";
                _txtBattery.Text = bt;
                _txtBattery.Foreground = bcol;
            }

            // 手机蓝牙音频
            Dictionary<string, object> ph = J.Sub(st, "phone");
            string pdetail = "";
            bool pconn = false;
            bool pconnecting = false;
            bool psup = false;
            bool pchecked = false;
            bool penum = false;
            if (ph != null)
            {
                int pst = J.I(ph, "state", 0);
                pconn = J.B(ph, "connected", false);
                pconnecting = J.B(ph, "connecting", false);
                pdetail = J.S(ph, "detail", "");
                psup = J.B(ph, "supported", false);
                pchecked = J.B(ph, "supportChecked", false);
                penum = J.B(ph, "enumerating", false);
                if (!psup && pchecked)
                {
                    _txtPhoneState.Text = "当前系统不支持";
                    _txtPhoneState.Foreground = muted;
                }
                else if (pconnecting)
                {
                    _txtPhoneState.Text = "连接中…";
                    _txtPhoneState.Foreground = warn;
                }
                else if (pst == 2)
                {
                    _txtPhoneState.Text = "已连接";
                    _txtPhoneState.Foreground = success;
                }
                else if (pst == 3)
                {
                    _txtPhoneState.Text = "连接失败";
                    _txtPhoneState.Foreground = danger;
                }
                else
                {
                    _txtPhoneState.Text = "未连接";
                    _txtPhoneState.Foreground = muted;
                }
            }
            _srvPhoneConnected = pconn;

            // 设置与按钮状态
            Dictionary<string, object> se = J.Sub(st, "settings");
            if (se == null) return;
            _srvOfflineId = J.S(se, "offlineId", "");
            _srvOnlineId = J.S(se, "onlineId", "");
            _srvPollMs = J.I(se, "pollMs", 100);
            _srvBattMin = J.I(se, "batteryPollMin", 15);
            _srvPhoneId = J.S(se, "phoneAudioDeviceId", "");
            _srvPhoneName = J.S(se, "phoneAudioDeviceName", "");
            if (!_dirty && !_saving) _phoneSelectedId = _srvPhoneId;

            // 端点下拉（只在变化且没有展开时重建，避免打断操作）
            object[] epArr = J.Arr(st, "endpoints");
            List<ComboItem> eps = new List<ComboItem>();
            System.Text.StringBuilder sig = new System.Text.StringBuilder();
            for (int i = 0; i < epArr.Length; i++)
            {
                Dictionary<string, object> eo = epArr[i] as Dictionary<string, object>;
                if (eo == null) continue;
                string id = J.S(eo, "id", "");
                string nm = J.S(eo, "name", "");
                bool act = J.B(eo, "active", false);
                string disp = act ? nm : nm + "（未激活）";
                eps.Add(new ComboItem(id, disp));
                sig.Append(id).Append("|").Append(disp).Append("|").Append(act ? "1" : "0").Append("\n");
            }
            string epSig = sig.ToString();
            if (epSig != _endpointSig)
            {
                _pendingEndpointSig = epSig;
                _pendingEndpoints = eps;
                TryApplyEndpoints();
            }

            // 手机列表
            object[] pdArr = J.Arr(st, "phoneDevices");
            List<ComboItem> pItems = new List<ComboItem>();
            HashSet<string> pIds = new HashSet<string>();
            if (!string.IsNullOrEmpty(_srvPhoneId))
            {
                pItems.Add(new ComboItem(_srvPhoneId, string.IsNullOrEmpty(_srvPhoneName) ? "已选手机" : _srvPhoneName));
                pIds.Add(_srvPhoneId);
            }
            for (int i = 0; i < pdArr.Length; i++)
            {
                Dictionary<string, object> po = pdArr[i] as Dictionary<string, object>;
                if (po == null) continue;
                string id = J.S(po, "id", "");
                string nm = J.S(po, "name", "");
                if (id.Length == 0 || pIds.Contains(id)) continue;
                pItems.Add(new ComboItem(id, nm));
                pIds.Add(id);
            }
            bool phoneEnabled = true;
            if (pItems.Count == 0)
            {
                pItems.Add(new ComboItem("", penum ? "正在查找已配对手机…" : "未发现已配对手机"));
                phoneEnabled = false;
            }
            System.Text.StringBuilder psig = new System.Text.StringBuilder();
            for (int i = 0; i < pItems.Count; i++) psig.Append(pItems[i].Id).Append("|").Append(pItems[i].Name).Append("\n");
            string phSig = psig.ToString() + (phoneEnabled ? "1" : "0");
            if (phSig != _phoneSig)
            {
                _pendingPhoneSig = phSig;
                _pendingPhoneItems = pItems;
                _pendingPhoneEnabled = phoneEnabled;
                TryApplyPhoneList();
            }

            // 详情/提示与按钮可用性
            bool hasPhoneDev = !string.IsNullOrEmpty(_srvPhoneId);
            bool canConnect = pconn || _srvPhoneConnected || (_online == 1 && !_paused && !_conflict);
            bool phoneSupportedOk = psup;
            bool btnPhoneEnable = phoneSupportedOk && hasPhoneDev && canConnect;
            _btnPhoneToggle.IsEnabled = btnPhoneEnable;
            _btnPhoneToggle.Content = pconn ? "立即断开" : "立即连接";
            _btnPhoneRefresh.IsEnabled = !penum;
            if (pdetail.Length > 0) _txtPhoneDetail.Text = pdetail;
            _txtPhoneHint.Text = pconnecting ? "正在连接手机蓝牙音频，请稍候…" : (pconn ? "手机媒体声音正通过电脑播放。" : (hasPhoneDev ? "连接后手机媒体声音会从电脑输出。" : "请先选择已配对手机。"));
            _srvPhoneConnectable = btnPhoneEnable;

            // 日志序号
            int seq = J.I(st, "logSeq", 0);
            if (_logOpen && seq != _lastLogSeq && !_logPending) RequestLog();

            // 同步设置控件（用户有未保存更改或正在保存时不覆盖）
            if (!_dirty && !_saving) ApplySettingsToControls(se);
        }

        private void TryApplyEndpoints()
        {
            if (_pendingEndpoints == null) return;
            if (_cmbOffline.IsDropDownOpen || _cmbOnline.IsDropDownOpen) return;
            string curOff = SelectedComboId(_cmbOffline, _offlineItems);
            string curOn = SelectedComboId(_cmbOnline, _onlineItems);
            string wantOff = (_dirty && curOff.Length > 0) ? curOff : _srvOfflineId;
            string wantOn = _dirty ? curOn : _srvOnlineId;

            List<ComboItem> onItems = new List<ComboItem>();
            onItems.Add(new ComboItem("", "自动识别 MCHOSE 耳机"));
            onItems.AddRange(_pendingEndpoints);

            _syncing = true;
            _offlineItems = _pendingEndpoints;
            _onlineItems = onItems;
            _cmbOffline.ItemsSource = DisplayList(_offlineItems);
            _cmbOnline.ItemsSource = DisplayList(_onlineItems);
            if (!SelectComboById(_cmbOffline, _offlineItems, wantOff))
            {
                int pick = -1;
                if (string.IsNullOrEmpty(wantOff))
                {
                    for (int i = 0; i < _offlineItems.Count; i++)
                    {
                        if (_offlineItems[i].Name.IndexOf("MCHOSE", StringComparison.OrdinalIgnoreCase) < 0) { pick = i; break; }
                    }
                }
                _cmbOffline.SelectedIndex = pick;
            }
            if (!SelectComboById(_cmbOnline, _onlineItems, wantOn ?? "")) _cmbOnline.SelectedIndex = 0;
            _syncing = false;

            _endpointSig = _pendingEndpointSig;
            _pendingEndpoints = null;
            _pendingEndpointSig = null;
        }

        private void TryApplyPhoneList()
        {
            if (_pendingPhoneItems == null) return;
            if (_cmbPhone.IsDropDownOpen) return;
            string cur = SelectedComboId(_cmbPhone, _phoneItems);
            string want = !string.IsNullOrEmpty(_phoneSelectedId) ? _phoneSelectedId : (cur.Length > 0 ? cur : _srvPhoneId);
            _syncing = true;
            _phoneItems = _pendingPhoneItems;
            _cmbPhone.ItemsSource = DisplayList(_phoneItems);
            if (!SelectComboById(_cmbPhone, _phoneItems, want)) _cmbPhone.SelectedIndex = _phoneItems.Count > 0 ? 0 : -1;
            _cmbPhone.IsEnabled = _pendingPhoneEnabled;
            _syncing = false;
            _phoneSig = _pendingPhoneSig;
            _pendingPhoneItems = null;
            _pendingPhoneSig = null;
        }

        private void ApplySettingsToControls(Dictionary<string, object> se)
        {
            _syncing = true;
            if (!_cmbOffline.IsDropDownOpen) SelectComboById(_cmbOffline, _offlineItems, _srvOfflineId);
            if (!_cmbOnline.IsDropDownOpen) SelectComboById(_cmbOnline, _onlineItems, _srvOnlineId ?? "");
            if (!_txtPollValue.IsKeyboardFocused) _txtPollValue.Text = _srvPollMs.ToString();
            if (!_txtBattValue.IsKeyboardFocused) _txtBattValue.Text = _srvBattMin.ToString();
            _chkAutoStart.IsChecked = J.B(se, "autoStart", false);
            _chkMicAuto.IsChecked = J.B(se, "micAutoSwitch", true);
            _chkTrayBattery.IsChecked = J.B(se, "showBatteryTray", true);
            _chkLowBattery.IsChecked = J.B(se, "lowBatteryNotify", true);
            _chkAutoUpdate.IsChecked = J.B(se, "autoUpdateCheck", true);
            _chkPhoneAuto.IsChecked = J.B(se, "phoneAudioAuto", false);
            _chkPhoneOffline.IsChecked = J.B(se, "phoneAudioDisconnectOffline", true);
            _chkPhoneReconnect.IsChecked = J.B(se, "phoneAudioReconnectOnce", false);
            _syncing = false;
        }

        private void DoSave()
        {
            if (_saving) return;
            CommitPollText();
            CommitBattText();
            int poll = ParseInt(_txtPollValue.Text, _srvPollMs, 60, 3000);
            int batt = ParseInt(_txtBattValue.Text, _srvBattMin, 0, 1440);
            Dictionary<string, object> req = EngineClient.Cmd("save");
            req["offlineId"] = SelectedComboId(_cmbOffline, _offlineItems);
            req["onlineId"] = SelectedComboId(_cmbOnline, _onlineItems);
            req["pollMs"] = poll;
            req["batteryPollMin"] = batt;
            req["autoStart"] = _chkAutoStart.IsChecked == true;
            req["micAutoSwitch"] = _chkMicAuto.IsChecked == true;
            req["showBatteryTray"] = _chkTrayBattery.IsChecked == true;
            req["lowBatteryNotify"] = _chkLowBattery.IsChecked == true;
            req["autoUpdateCheck"] = _chkAutoUpdate.IsChecked == true;
            req["phoneAudioAuto"] = _chkPhoneAuto.IsChecked == true;
            req["phoneAudioDisconnectOffline"] = _chkPhoneOffline.IsChecked == true;
            req["phoneAudioReconnectOnce"] = _chkPhoneReconnect.IsChecked == true;
            int pIdx = _cmbPhone.SelectedIndex;
            ComboItem pi = (pIdx >= 0 && pIdx < _phoneItems.Count) ? _phoneItems[pIdx] : null;
            if (pi != null && !string.IsNullOrEmpty(pi.Id))
            {
                req["phoneAudioDeviceId"] = pi.Id;
                req["phoneAudioDeviceName"] = pi.Name;
            }
            _saving = true;
            _btnSave.IsEnabled = false;
            _client.Request(req, delegate(Dictionary<string, object> r)
            {
                _saving = false;
                _btnSave.IsEnabled = true;
                if (!J.B(r, "ok", false))
                {
                    Toast(J.S(r, "error", "保存失败"), true);
                    return;
                }
                ClearDirty();
                Toast("设置已保存并应用");
                _client.RequestState();
            });
        }

        private void OnMicReceived(Dictionary<string, object> resp)
        {
            if (!J.B(resp, "ok", false)) return;
            Dictionary<string, object> m = J.Sub(resp, "mic");
            if (m == null) return;
            _micTargetOk = J.B(m, "targetOk", false);
            _micMuted = J.B(m, "muted", false);
            _micVol = J.I(m, "vol", 100);
            _micLevel = J.I(m, "level", 0);
            _micName = J.S(m, "name", "");
            UpdateMicVisual();
        }

        private void UpdateMicVisual()
        {
            if (_txtMicBadge == null) return;
            if (_micTargetOk)
            {
                if (_micMuted)
                {
                    _txtMicBadge.Text = "已静音";
                    _txtMicBadge.Foreground = Res("WarnBrush", "#D08A1E");
                }
                else
                {
                    _txtMicBadge.Text = "已启用";
                    _txtMicBadge.Foreground = Res("SuccessBrush", "#11976B");
                }
                _txtMicName.Text = string.IsNullOrEmpty(_micName) ? "MCHOSE 2.4G 耳机麦克风" : _micName;
            }
            else
            {
                _txtMicBadge.Text = "未启用";
                _txtMicBadge.Foreground = Res("TextMutedBrush", "#8B96A7");
                _txtMicName.Text = "当前默认录音设备不是 2.4G 耳机麦克风";
            }
            _sldMicVol.IsEnabled = _micTargetOk;
            _btnMicMute.IsEnabled = _micTargetOk;
            _btnMicMute.Content = _micMuted ? "取消静音" : "静音";
            Style st = _w.TryFindResource(_micMuted ? "PrimaryButton" : "BaseButton") as Style;
            if (st != null) _btnMicMute.Style = st;

            if (!_sldMicVol.IsMouseCaptureWithin && Environment.TickCount - _volHoldUntil >= 0)
            {
                _volSyncing = true;
                _sldMicVol.Value = _micVol;
                _volSyncing = false;
            }
            _txtMicVolPct.Text = Math.Round(_sldMicVol.Value) + "%";

            if (_micLevel < 0)
            {
                _txtMicLevel.Text = "--";
            }
            else
            {
                _txtMicLevel.Text = _micLevel + "%";
            }
            UpdateMicLevelBar();
        }

        private void UpdateMicLevelBar()
        {
            if (_micLevelFill == null || _micLevelTrack == null) return;
            double w = _micLevelTrack.ActualWidth;
            int lv = _micLevel;
            if (lv < 0) lv = 0;
            if (lv > 100) lv = 100;
            _micLevelFill.Width = Math.Max(0, w * lv / 100.0);
        }

        private void ShowInfoDialog(string title, string text, bool copyable)
        {
            Window d = new Window();
            d.Title = title;
            d.Owner = _w;
            d.WindowStartupLocation = WindowStartupLocation.CenterOwner;
            d.ResizeMode = ResizeMode.NoResize;
            d.ShowInTaskbar = false;
            d.SizeToContent = SizeToContent.WidthAndHeight;
            d.Background = Res("CardBrush", "#FFFFFF");
            d.Foreground = Res("TextPrimaryBrush", "#1E2733");
            d.FontFamily = _w.FontFamily;
            d.FontSize = 13;

            StackPanel sp = new StackPanel();
            sp.Margin = new Thickness(22, 18, 22, 18);
            sp.Width = 460;

            TextBlock tbTitle = new TextBlock();
            tbTitle.Text = title;
            tbTitle.FontSize = 15;
            tbTitle.FontWeight = FontWeights.SemiBold;
            tbTitle.Foreground = Res("TextPrimaryBrush", "#1E2733");
            tbTitle.Margin = new Thickness(0, 0, 0, 10);
            sp.Children.Add(tbTitle);

            if (copyable)
            {
                TextBox tbPath = new TextBox();
                tbPath.Text = text;
                tbPath.IsReadOnly = true;
                tbPath.TextWrapping = TextWrapping.Wrap;
                tbPath.BorderThickness = new Thickness(0);
                tbPath.Background = Brushes.Transparent;
                tbPath.Foreground = Res("TextSecondaryBrush", "#586575");
                tbPath.Padding = new Thickness(0);
                tbPath.MaxHeight = 220;
                tbPath.VerticalScrollBarVisibility = ScrollBarVisibility.Auto;
                sp.Children.Add(tbPath);
            }
            else
            {
                TextBlock tb = new TextBlock();
                tb.Text = text;
                tb.TextWrapping = TextWrapping.Wrap;
                tb.Foreground = Res("TextSecondaryBrush", "#586575");
                sp.Children.Add(tb);
            }

            StackPanel btns = new StackPanel();
            btns.Orientation = Orientation.Horizontal;
            btns.HorizontalAlignment = HorizontalAlignment.Right;
            btns.Margin = new Thickness(0, 16, 0, 0);
            Button ok = new Button();
            ok.Content = "确定";
            ok.MinWidth = 84;
            ok.Padding = new Thickness(14, 6, 14, 6);
            ok.Background = Res("PrimaryBrush", "#2F948C");
            ok.Foreground = Res("OnPrimaryBrush", "#FFFFFF");
            ok.BorderThickness = new Thickness(0);
            ok.Cursor = Cursors.Hand;
            ok.IsDefault = true;
            ok.Click += delegate { d.Close(); };
            btns.Children.Add(ok);
            sp.Children.Add(btns);
            d.Content = sp;
            d.ShowDialog();
        }
    }
}
