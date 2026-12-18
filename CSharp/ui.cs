using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace MchoseAutoSwitch
{
    // ========================= 字体缓存 =========================
    // Font 是 GDI+ 对象，每次打开界面都新建一遍会留下大量句柄；
    // 这里按「字体名 + 字号 + 样式」缓存，全进程只建一份。
    internal static class FontCache
    {
        private static readonly Dictionary<string, Font> _cache = new Dictionary<string, Font>();

        public static Font Get(string name, float size, FontStyle style)
        {
            string key = name + "|" + size.ToString("0.##", System.Globalization.CultureInfo.InvariantCulture) + "|" + (int)style;
            lock (_cache)
            {
                Font f;
                if (_cache.TryGetValue(key, out f) && f != null) return f;
                f = new Font(name, size, style);
                _cache[key] = f;
                return f;
            }
        }
    }

    // ========================= DPI 支持 =========================
    // 不做 DPI 感知时，150% 缩放下整个窗口会被系统位图放大，字体就会发虚
    internal static class Dpi
    {
        [DllImport("user32.dll")]
        private static extern bool SetProcessDpiAwarenessContext(IntPtr value);
        [DllImport("user32.dll")]
        private static extern bool SetProcessDPIAware();
        [DllImport("user32.dll")]
        private static extern uint GetDpiForSystem();
        [DllImport("user32.dll")]
        private static extern IntPtr GetDC(IntPtr hWnd);
        [DllImport("user32.dll")]
        private static extern int ReleaseDC(IntPtr hWnd, IntPtr hDC);
        [DllImport("gdi32.dll")]
        private static extern int GetDeviceCaps(IntPtr hdc, int index);

        public static float Scale = 1f;

        public static void Init()
        {
            try
            {
                // -4 = PER_MONITOR_AWARE_V2；老系统退回系统级 DPI 感知
                if (!SetProcessDpiAwarenessContext(new IntPtr(-4))) SetProcessDPIAware();
            }
            catch
            {
                try { SetProcessDPIAware(); } catch { }
            }

            int dpi = 96;
            try { dpi = (int)GetDpiForSystem(); }
            catch
            {
                try
                {
                    IntPtr dc = GetDC(IntPtr.Zero);
                    dpi = GetDeviceCaps(dc, 88); // LOGPIXELSX
                    ReleaseDC(IntPtr.Zero, dc);
                }
                catch { dpi = 96; }
            }
            if (dpi <= 0) dpi = 96;
            Scale = dpi / 96f;
            if (Scale < 1f) Scale = 1f;


        }

        public static int S(int v) { return (int)Math.Round(v * Scale); }
    }

    // ========================= 圆角卡片 =========================
    internal class CardPanel : Panel
    {
        public int Radius = 10;
        public Color FillColor = Color.White;
        public Color BorderColor = Color.FromArgb(0xE6, 0xEB, 0xF2);

        public CardPanel()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint
                | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);
            BackColor = Color.FromArgb(0xF5, 0xF7, 0xFA);
        }

        public static GraphicsPath RoundRect(Rectangle r, int radius)
        {
            GraphicsPath p = new GraphicsPath();
            int d = radius * 2;
            if (d <= 0 || d > r.Width || d > r.Height)
            {
                p.AddRectangle(r);
                return p;
            }
            p.AddArc(r.X, r.Y, d, d, 180, 90);
            p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
            p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
            p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
            p.CloseFigure();
            return p;
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;

            // 先把整个控件区域清成背景色，否则圆角外侧没画到的像素会透出桌面内容（看起来像怪色块）
            g.Clear(BackColor);

            Rectangle r = new Rectangle(0, 0, Width - 1, Height - 1);
            using (GraphicsPath p = RoundRect(r, Radius))
            {
                using (SolidBrush b = new SolidBrush(FillColor)) g.FillPath(b, p);
                using (Pen pen = new Pen(BorderColor)) g.DrawPath(pen, p);
            }
        }
    }

    // ========================= 圆角按钮 =========================
    internal class PillButton : Button
    {
        private readonly bool _primary;
        private bool _hover, _down;
        public int Radius = 8;

        public PillButton(bool primary)
        {
            _primary = primary;
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint
                | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);
            FlatStyle = FlatStyle.Flat;
            FlatAppearance.BorderSize = 0;
            Cursor = Cursors.Hand;
            BackColor = Color.FromArgb(0xF5, 0xF7, 0xFA); // 与窗体底色一致，圆角外侧清底用
            Font = FontCache.Get("Microsoft YaHei UI", primary ? 9.5f : 9f,
                primary ? FontStyle.Bold : FontStyle.Regular);
            TabStop = true;
        }

        protected override void OnMouseEnter(EventArgs e) { _hover = true; Invalidate(); base.OnMouseEnter(e); }
        protected override void OnMouseLeave(EventArgs e) { _hover = false; _down = false; Invalidate(); base.OnMouseLeave(e); }
        protected override void OnMouseDown(MouseEventArgs e) { _down = true; Invalidate(); base.OnMouseDown(e); }
        protected override void OnMouseUp(MouseEventArgs e) { _down = false; Invalidate(); base.OnMouseUp(e); }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;

            // 整块先清底，圆角外侧不留未绘制像素
            g.Clear(BackColor);

            Rectangle r = new Rectangle(0, 0, Width - 1, Height - 1);

            Color fill, border, text;
            if (_primary)
            {
                fill = _down ? Color.FromArgb(0x20, 0x6E, 0x69)
                     : (_hover ? Color.FromArgb(0x37, 0xA6, 0x9D) : Color.FromArgb(0x2E, 0x94, 0x8C));
                border = fill;
                text = Color.White;
            }
            else
            {
                fill = _down ? Color.FromArgb(0xE9, 0xF0, 0xF6)
                     : (_hover ? Color.FromArgb(0xF4, 0xF8, 0xFC) : Color.White);
                border = Color.FromArgb(0xDC, 0xE3, 0xEC);
                text = Color.FromArgb(0x33, 0x40, 0x4F);
            }
            if (!Enabled)
            {
                fill = Color.FromArgb(0xF1, 0xF3, 0xF6);
                border = Color.FromArgb(0xE3, 0xE8, 0xEF);
                text = Color.FromArgb(0xA4, 0xAC, 0xB8);
            }

            using (GraphicsPath p = CardPanel.RoundRect(r, Radius))
            {
                using (SolidBrush b = new SolidBrush(fill)) g.FillPath(b, p);
                using (Pen pen = new Pen(border)) g.DrawPath(pen, p);
            }
            TextRenderer.DrawText(g, Text, Font, r, text,
                TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix);
        }
    }

    // ========================= 主界面 =========================
    internal class MainForm : Form
    {
        private readonly Engine _engine;

        private static readonly Color BgColor = Color.FromArgb(0xF5, 0xF7, 0xFA);
        private static readonly Color TextMain = Color.FromArgb(0x1F, 0x27, 0x33);
        private static readonly Color TextSub = Color.FromArgb(0x5C, 0x67, 0x75);
        private static readonly Color TextMuted = Color.FromArgb(0x8A, 0x94, 0xA6);

        private Label _lblHeadset;
        private Label _lblCurrent;
        private Label _lblMonitor;
        private ComboBox _cmbOffline;
        private ComboBox _cmbOnline;
        private CheckBox _chkAutoStart;
        private CheckBox _chkPause;
        private NumericUpDown _numPoll;
        private TextBox _txtLog;
        private CardPanel _cardConflict;
        private Label _lblConflictTitle;
        private Label _lblConflictBody;
        private System.Windows.Forms.Timer _guardTimer;
        private PillButton _btnSave, _btnTest, _btnRefresh, _btnLogDir;

        // 字体只建一次并复用：每开一次界面 new 十几个 Font 会不断累积 GDI 句柄
        private static Font F(float size) { return FontCache.Get("Microsoft YaHei UI", size, FontStyle.Regular); }
        private static Font F(float size, FontStyle style) { return FontCache.Get("Microsoft YaHei UI", size, style); }

        private static void B(Control c, int x, int y, int w, int h)
        {
            c.SetBounds(Dpi.S(x), Dpi.S(y), Dpi.S(w), Dpi.S(h));
        }

        private Label Caption(string text)
        {
            Label l = new Label();
            l.Text = text;
            l.Font = F(8.5f, FontStyle.Bold);
            l.ForeColor = TextMuted;
            l.BackColor = Color.Transparent;
            return l;
        }

        private Label Body(string text, float size, Color color)
        {
            Label l = new Label();
            l.Text = text;
            l.Font = F(size);
            l.ForeColor = color;
            l.BackColor = Color.Transparent;
            return l;
        }

        public MainForm(Engine engine)
        {
            _engine = engine;

            Text = "MCHOSE 耳机自动切换";
            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            AutoScaleMode = AutoScaleMode.None;
            StartPosition = FormStartPosition.CenterScreen;
            Font = F(9f);
            BackColor = BgColor;
            ClientSize = new Size(Dpi.S(520), Dpi.S(630));

            DoubleBuffered = true;

            try { Icon = new Icon(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "app.ico"), new Size(Dpi.S(32), Dpi.S(32))); }
            catch { }

            // ---------- 状态卡片 ----------
            CardPanel card = new CardPanel();
            B(card, 16, 16, 488, 96);
            Controls.Add(card);

            Label capStatus = Caption("运行状态");
            B(capStatus, 18, 12, 200, 16);
            card.Controls.Add(capStatus);

            _lblHeadset = new Label();
            _lblHeadset.Font = F(13.5f, FontStyle.Bold);
            _lblHeadset.ForeColor = TextMuted;
            _lblHeadset.BackColor = Color.Transparent;
            _lblHeadset.Text = "耳机：检测中…";
            B(_lblHeadset, 18, 30, 450, 28);
            card.Controls.Add(_lblHeadset);

            _lblCurrent = Body("当前默认播放：…", 9f, TextSub);
            B(_lblCurrent, 18, 60, 450, 18);
            card.Controls.Add(_lblCurrent);

            _lblMonitor = Body("监控：启动中", 8.5f, TextMuted);
            B(_lblMonitor, 18, 78, 450, 16);
            card.Controls.Add(_lblMonitor);

            // ---------- 切换规则 ----------
            CardPanel card2 = new CardPanel();
            B(card2, 16, 122, 488, 176);
            Controls.Add(card2);

            Label capRule = Caption("切换规则");
            B(capRule, 18, 12, 200, 16);
            card2.Controls.Add(capRule);

            Label l1 = Body("耳机断开后，切换到", 9f, TextSub);
            B(l1, 18, 38, 300, 18);
            card2.Controls.Add(l1);

            _cmbOffline = new ComboBox();
            _cmbOffline.DropDownStyle = ComboBoxStyle.DropDownList;
            _cmbOffline.Font = F(9f);
            _cmbOffline.FlatStyle = FlatStyle.System;
            B(_cmbOffline, 18, 58, 452, 26);
            card2.Controls.Add(_cmbOffline);

            Label l2 = Body("耳机重新连上后，切换到", 9f, TextSub);
            B(l2, 18, 94, 300, 18);
            card2.Controls.Add(l2);

            _cmbOnline = new ComboBox();
            _cmbOnline.DropDownStyle = ComboBoxStyle.DropDownList;
            _cmbOnline.Font = F(9f);
            _cmbOnline.FlatStyle = FlatStyle.System;
            B(_cmbOnline, 18, 114, 452, 26);
            card2.Controls.Add(_cmbOnline);

            Label hint = Body("只在当前默认播放确实是耳机时才会自动切换，\r\n你手动选的其它设备不会被抢。", 8.5f, TextMuted);
            B(hint, 18, 144, 340, 32);
            card2.Controls.Add(hint);

            _btnRefresh = new PillButton(false);
            _btnRefresh.Text = "刷新列表";
            B(_btnRefresh, 380, 144, 90, 30);
            _btnRefresh.Click += delegate { LoadEndpoints(true); };
            card2.Controls.Add(_btnRefresh);

            // ---------- 启动与运行 ----------
            CardPanel card3 = new CardPanel();
            B(card3, 16, 310, 488, 96);
            Controls.Add(card3);

            Label capRun = Caption("启动与运行");
            B(capRun, 18, 12, 200, 16);
            card3.Controls.Add(capRun);

            _chkAutoStart = new CheckBox();
            _chkAutoStart.Text = "开机自动启动（登录后在托盘静默运行）";
            _chkAutoStart.Font = F(9f);
            _chkAutoStart.ForeColor = TextMain;
            _chkAutoStart.BackColor = Color.Transparent;
            _chkAutoStart.Checked = Prefs.GetAutoStart();
            _chkAutoStart.CheckedChanged += delegate
            {
                Prefs.SetAutoStart(_chkAutoStart.Checked);
                Prefs.Log("开机自启 = " + (_chkAutoStart.Checked ? "开" : "关"));
            };
            B(_chkAutoStart, 18, 38, 330, 22);
            card3.Controls.Add(_chkAutoStart);

            _chkPause = new CheckBox();
            _chkPause.Text = "暂停监控";
            _chkPause.Font = F(9f);
            _chkPause.ForeColor = TextMain;
            _chkPause.BackColor = Color.Transparent;
            _chkPause.Checked = Prefs.PauseMonitor;
            _chkPause.CheckedChanged += delegate
            {
                Prefs.PauseMonitor = _chkPause.Checked;
                Prefs.Save();
                Prefs.Log("暂停监控 = " + (_chkPause.Checked ? "是" : "否"));
                UpdateLabels();
            };
            B(_chkPause, 18, 64, 110, 22);
            card3.Controls.Add(_chkPause);

            Label l3 = Body("检测间隔", 9f, TextSub);
            B(l3, 160, 66, 60, 18);
            card3.Controls.Add(l3);

            _numPoll = new NumericUpDown();
            _numPoll.Font = F(9f);
            _numPoll.Minimum = 60;
            _numPoll.Maximum = 3000;
            _numPoll.Increment = 20;
            _numPoll.Value = Math.Max(60, Math.Min(3000, Prefs.PollMs));
            B(_numPoll, 220, 62, 78, 26);
            card3.Controls.Add(_numPoll);

            Label l4 = Body("毫秒", 9f, TextMuted);
            B(l4, 304, 66, 40, 18);
            card3.Controls.Add(l4);

            // ---------- 按钮 ----------
            _btnSave = new PillButton(true);
            _btnSave.Text = "保存并应用";
            B(_btnSave, 16, 418, 160, 38);
            _btnSave.Click += delegate { SaveSettings(); };
            Controls.Add(_btnSave);

            _btnTest = new PillButton(false);
            _btnTest.Text = "立即切到所选设备";
            B(_btnTest, 184, 418, 158, 38);
            _btnTest.Click += delegate
            {
                Endpoint ep = _cmbOffline.SelectedItem as Endpoint;
                if (ep == null) { MessageBox.Show(this, "请先选择目标扬声器", "提示"); return; }
                _engine.SwitchTo(ep.Id, "手动测试");
                UpdateLabels();
            };
            Controls.Add(_btnTest);

            _btnLogDir = new PillButton(false);
            _btnLogDir.Text = "打开数据目录";
            B(_btnLogDir, 350, 418, 154, 38);
            _btnLogDir.Click += delegate
            {
                try { System.Diagnostics.Process.Start("explorer.exe", "\"" + Prefs.Dir + "\""); } catch { }
            };
            Controls.Add(_btnLogDir);

            // ---------- 日志 ----------
            _txtLog = new TextBox();
            _txtLog.Multiline = true;
            _txtLog.ReadOnly = true;
            _txtLog.ScrollBars = ScrollBars.Vertical;
            _txtLog.BorderStyle = BorderStyle.FixedSingle;
            _txtLog.BackColor = Color.White;
            _txtLog.ForeColor = Color.FromArgb(0x4A, 0x55, 0x63);
            _txtLog.Font = FontCache.Get("Consolas", 8.5f, FontStyle.Regular);
            _txtLog.WordWrap = false;
            B(_txtLog, 16, 472, 488, 142);
            Controls.Add(_txtLog);

            _engine.OnLog += OnEngineLog;
            _engine.OnState += OnEngineState;
            _engine.OnSwitched += OnEngineSwitched;

            LoadEndpoints(false);
            UpdateLabels();
            LoadRecentLog();
            CommitIfEmpty();

            // ---------- 双版本冲突提示（盖在「运行状态」卡片上，只有真冲突时才显示） ----------
            _cardConflict = new CardPanel();
            _cardConflict.FillColor = Color.FromArgb(0xFD, 0xEC, 0xEA);
            _cardConflict.BorderColor = Color.FromArgb(0xE8, 0xA0, 0x97);
            B(_cardConflict, 16, 16, 488, 96);
            _cardConflict.Visible = false;
            Controls.Add(_cardConflict);

            _lblConflictTitle = new Label();
            _lblConflictTitle.Font = F(11f, FontStyle.Bold);
            _lblConflictTitle.ForeColor = Color.FromArgb(0xC0, 0x39, 0x2B);
            _lblConflictTitle.BackColor = Color.FromArgb(0xFD, 0xEC, 0xEA);
            _lblConflictTitle.Text = "⚠ 检测到 C++ 版同时在运行";
            B(_lblConflictTitle, 20, 14, 450, 26);
            _cardConflict.Controls.Add(_lblConflictTitle);

            _lblConflictBody = new Label();
            _lblConflictBody.Font = F(8.5f);
            _lblConflictBody.ForeColor = Color.FromArgb(0xC0, 0x39, 0x2B);
            _lblConflictBody.BackColor = Color.FromArgb(0xFD, 0xEC, 0xEA);
            _lblConflictBody.Text = "本程序（C# 版）的自动切换不会生效。\r\n请到托盘退出其中一个版本，只保留一个在运行。";
            B(_lblConflictBody, 20, 44, 450, 44);
            _cardConflict.Controls.Add(_lblConflictBody);

            _guardTimer = new System.Windows.Forms.Timer();
            _guardTimer.Interval = 3000;
            _guardTimer.Tick += delegate { UpdateConflict(); };
            _guardTimer.Start();
        }

        protected override void OnShown(EventArgs e)
        {
            base.OnShown(e);
            // 首次显示后强制整窗重绘一次，避免残留未绘制的像素（看起来像怪色块）
            Invalidate(true);
            Update();
            // 控件真正显示后才能可靠滚动，这里再滚一次到底部
            ScrollLogToEnd();
        }

        protected override void OnFormClosed(FormClosedEventArgs e)
        {
            // 先退订，否则每次打开界面都会多挂一份事件
            try
            {
                if (_guardTimer != null) { _guardTimer.Stop(); _guardTimer.Dispose(); _guardTimer = null; }
                _engine.OnLog -= OnEngineLog;
                _engine.OnState -= OnEngineState;
                _engine.OnSwitched -= OnEngineSwitched;
            }
            catch { }
            base.OnFormClosed(e);
            // 关闭后把界面占的内存还回去，下次点托盘再重建
            Mem.Trim();
        }

        private void UpdateConflict()
        {
            if (IsDisposed) return;
            try
            {
                bool other = Guard.OtherRunning(true);
                if (other != _cardConflict.Visible)
                {
                    _cardConflict.Visible = other;
                    if (other) _cardConflict.BringToFront();
                }
            }
            catch { }
        }

        private void OnEngineLog(string m) { AppendLog(m); }
        private void OnEngineState() { SafeUpdate(); }
        private void OnEngineSwitched(string n) { SafeUpdate(); }

        private void ScrollLogToEnd()
        {
            if (IsDisposed || _txtLog == null) return;
            try
            {
                _txtLog.SelectionStart = _txtLog.TextLength;
                _txtLog.SelectionLength = 0;
                _txtLog.ScrollToCaret();
            }
            catch { }
        }

        protected override void OnPaintBackground(PaintEventArgs e)
        {
            e.Graphics.Clear(BackColor);
        }

        private void LoadRecentLog()
        {
            try
            {
                if (!File.Exists(Prefs.LogPath)) return;
                string[] lines = File.ReadAllLines(Prefs.LogPath, System.Text.Encoding.UTF8);
                int start = Math.Max(0, lines.Length - 40);
                System.Text.StringBuilder sb = new System.Text.StringBuilder();
                for (int i = start; i < lines.Length; i++) sb.AppendLine(lines[i]);
                // 一次性赋值，比逐行 AppendText 快，也不会让滚动条停在顶部
                _txtLog.Text = sb.ToString();
                ScrollLogToEnd();
            }
            catch { }
        }

        private void AppendLog(string m)
        {
            if (IsDisposed) return;
            try
            {
                if (InvokeRequired) { BeginInvoke(new Action<string>(AppendLog), m); return; }
                _txtLog.AppendText("[" + DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss.fff") + "] " + m + Environment.NewLine);
                // 开着界面时日志会一直涨，超过 400 行砍掉最前面的 200 行
                string[] all = _txtLog.Lines;
                if (all.Length > 400)
                {
                    System.Text.StringBuilder sb = new System.Text.StringBuilder();
                    for (int i = 200; i < all.Length; i++) sb.AppendLine(all[i]);
                    _txtLog.Text = sb.ToString();
                }
                ScrollLogToEnd();
            }
            catch { }
        }

        private void SafeUpdate()
        {
            if (IsDisposed) return;
            try
            {
                if (InvokeRequired) { BeginInvoke(new Action(SafeUpdate)); return; }
                UpdateLabels();
            }
            catch { }
        }

        public void UpdateLabels()
        {
            if (Prefs.PauseMonitor)
            {
                _lblHeadset.Text = "耳机：监控已暂停";
                _lblHeadset.ForeColor = TextMuted;
            }
            else if (_engine.Online == null)
            {
                _lblHeadset.Text = "耳机：检测中…";
                _lblHeadset.ForeColor = TextMuted;
            }
            else if (_engine.Online == true)
            {
                _lblHeadset.Text = "耳机：已连接";
                _lblHeadset.ForeColor = Color.FromArgb(0x10, 0x98, 0x6A);
            }
            else
            {
                _lblHeadset.Text = "耳机：已断开";
                _lblHeadset.ForeColor = Color.FromArgb(0xD6, 0x58, 0x58);
            }
            _lblCurrent.Text = "当前默认播放：" + Audio.NameOf(Audio.GetDefaultId());
            _lblMonitor.Text = Prefs.PauseMonitor ? "监控：已暂停"
                : ("监控：运行中 · 每 " + Prefs.PollMs + " ms 检测一次");
        }

        private void LoadEndpoints(bool notify)
        {
            List<Endpoint> list = Audio.ListRender();

            string keepOff = Prefs.OfflineId;
            if (_cmbOffline.SelectedItem is Endpoint) keepOff = ((Endpoint)_cmbOffline.SelectedItem).Id;
            string keepOn = Prefs.OnlineId;
            if (_cmbOnline.SelectedItem is Endpoint) keepOn = ((Endpoint)_cmbOnline.SelectedItem).Id;

            _cmbOffline.Items.Clear();
            _cmbOnline.Items.Clear();

            _cmbOnline.Items.Add(new Endpoint { Id = "", Name = "自动识别 MCHOSE 耳机" });

            foreach (Endpoint ep in list)
            {
                if (!ep.Active) continue;
                _cmbOffline.Items.Add(ep);
                _cmbOnline.Items.Add(ep);
            }

            bool found = false;
            for (int i = 0; i < _cmbOffline.Items.Count; i++)
                if (((Endpoint)_cmbOffline.Items[i]).Id == keepOff) { _cmbOffline.SelectedIndex = i; found = true; break; }
            if (!found)
            {
                int idx = -1;
                for (int i = 0; i < _cmbOffline.Items.Count; i++)
                    if (((Endpoint)_cmbOffline.Items[i]).Name == Prefs.OfflineName) { idx = i; break; }
                if (idx < 0)
                    for (int i = 0; i < _cmbOffline.Items.Count; i++)
                        if (((Endpoint)_cmbOffline.Items[i]).Name.ToUpper().Contains("REALTEK")) { idx = i; break; }
                if (idx < 0)
                    for (int i = 0; i < _cmbOffline.Items.Count; i++)
                    {
                        string un = ((Endpoint)_cmbOffline.Items[i]).Name.ToUpper();
                        if (un.Contains("MCHOSE") || un.Contains("MIXLINE") || un.Contains("网易") || un.Contains("NVIDIA")) continue;
                        idx = i; break;
                    }
                if (idx < 0 && _cmbOffline.Items.Count > 0) idx = 0;
                if (idx >= 0) _cmbOffline.SelectedIndex = idx;
            }

            for (int i = 0; i < _cmbOnline.Items.Count; i++)
                if (((Endpoint)_cmbOnline.Items[i]).Id == keepOn) { _cmbOnline.SelectedIndex = i; break; }
            if (_cmbOnline.SelectedIndex < 0) _cmbOnline.SelectedIndex = 0;

            if (notify) Prefs.Log("设备列表已刷新，共 " + _cmbOffline.Items.Count + " 个活动输出设备");
            if (notify)
            {
                Endpoint sel = _cmbOffline.SelectedItem as Endpoint;
                if (sel != null) Prefs.Log("当前目标设备：" + sel.Name);
            }
        }

        public void CommitIfEmpty()
        {
            if (!string.IsNullOrEmpty(Prefs.OfflineId)) return;
            Endpoint off = _cmbOffline.SelectedItem as Endpoint;
            if (off == null) return;
            Prefs.OfflineId = off.Id;
            Prefs.OfflineName = off.Name;
            Prefs.Save();
            Prefs.Log("首次运行，已自动设置「断开后切换到」=" + off.Name);
        }

        private void SaveSettings()
        {
            Endpoint off = _cmbOffline.SelectedItem as Endpoint;
            Endpoint on = _cmbOnline.SelectedItem as Endpoint;
            if (off == null) { MessageBox.Show(this, "请选择耳机断开后要切换到的扬声器", "提示"); return; }

            Prefs.OfflineId = off.Id;
            Prefs.OfflineName = off.Name;
            Prefs.OnlineId = (on == null) ? "" : on.Id;
            Prefs.PollMs = (int)_numPoll.Value;
            Prefs.PauseMonitor = _chkPause.Checked;
            Prefs.Save();

            Prefs.Log("设置已保存：断连→" + off.Name + "；重连→"
                + ((on == null || on.Id == "") ? "自动(MCHOSE)" : on.Name) + "；间隔=" + Prefs.PollMs + "ms");
            UpdateLabels();
            MessageBox.Show(this, "已保存并立即生效。", "MCHOSE 自动切换");
        }
    }
}
