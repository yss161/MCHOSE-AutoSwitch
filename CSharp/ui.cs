using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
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
        private bool _hover, _down, _alert;
        public int Radius = 8;

        public bool Alert
        {
            get { return _alert; }
            set { if (_alert != value) { _alert = value; Invalidate(); } }
        }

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
            else if (!_primary && _alert)
            {
                fill = _down ? Color.FromArgb(0xF7, 0xD9, 0xD5)
                     : (_hover ? Color.FromArgb(0xFD, 0xEC, 0xEA) : Color.FromArgb(0xFD, 0xF0, 0xEE));
                border = Color.FromArgb(0xE8, 0xA0, 0x97);
                text = Color.FromArgb(0xC0, 0x39, 0x2B);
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

    // ========================= 麦克风电平条 =========================
    internal class MicLevelBar : Control
    {
        private float _level;

        public MicLevelBar()
        {
            SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint
                | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);
            BackColor = Color.White;
        }

        public void SetLevel(float level01, bool available)
        {
            float v = available ? level01 : 0f;
            if (v < 0f) v = 0f;
            if (v > 1f) v = 1f;
            if (Math.Abs(v - _level) < 0.002f) return;
            _level = v;
            Invalidate();
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(BackColor);
            Rectangle r = new Rectangle(0, 0, Width - 1, Height - 1);
            if (r.Width <= 0 || r.Height <= 0) return;
            int radius = Math.Max(1, r.Height / 2);
            using (GraphicsPath path = CardPanel.RoundRect(r, radius))
            {
                using (SolidBrush tb = new SolidBrush(Color.FromArgb(0xE6, 0xEC, 0xF3))) g.FillPath(tb, path);
                if (Enabled && _level > 0.001f)
                {
                    int fw = (int)Math.Round(r.Width * _level);
                    if (fw < r.Height) fw = r.Height;
                    if (fw > r.Width) fw = r.Width;
                    Color fc = _level >= 0.85f
                        ? Color.FromArgb(0xD9, 0x8A, 0x1F)
                        : Color.FromArgb(0x2E, 0x94, 0x8C);
                    GraphicsState st = g.Save();
                    g.SetClip(path);
                    using (SolidBrush fb = new SolidBrush(fc)) g.FillRectangle(fb, 0, 0, fw, Height);
                    g.Restore(st);
                }
            }
        }
    }

    // ========================= 自绘音量滑条 =========================
    internal class VolumeSlider : Control
    {
        private int _value = 100;
        private bool _drag, _hover;

        public event EventHandler ValueChanged;

        public VolumeSlider()
        {
            SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint
                | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw
                | ControlStyles.Selectable, true);
            BackColor = Color.White;
            TabStop = true;
            Cursor = Cursors.Hand;
        }

        public int Value { get { return _value; } }
        public bool Dragging { get { return _drag; } }

        public void SetValueSilent(int v)
        {
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            if (_value == v) return;
            _value = v;
            Invalidate();
        }

        private int Pad { get { return Dpi.S(8); } }

        private void SetFromX(int x)
        {
            int pad = Pad;
            int w = Width - pad * 2;
            if (w <= 0) return;
            int v = (int)Math.Round((x - pad) * 100.0 / w);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            if (v == _value) return;
            _value = v;
            Invalidate();
            if (ValueChanged != null) ValueChanged(this, EventArgs.Empty);
        }

        protected override void OnMouseEnter(EventArgs e) { _hover = true; Invalidate(); base.OnMouseEnter(e); }
        protected override void OnMouseLeave(EventArgs e) { _hover = false; Invalidate(); base.OnMouseLeave(e); }
        protected override void OnMouseDown(MouseEventArgs e)
        {
            if (e.Button == MouseButtons.Left && Enabled)
            {
                Focus();
                _drag = true;
                Capture = true;
                SetFromX(e.X);
            }
            base.OnMouseDown(e);
        }
        protected override void OnMouseMove(MouseEventArgs e)
        {
            if (_drag) SetFromX(e.X);
            base.OnMouseMove(e);
        }
        protected override void OnMouseUp(MouseEventArgs e)
        {
            if (_drag)
            {
                _drag = false;
                SetFromX(e.X);
                if (Capture) Capture = false;
                Invalidate();
            }
            base.OnMouseUp(e);
        }
        protected override void OnMouseWheel(MouseEventArgs e)
        {
            if (Enabled && e.Delta != 0)
            {
                int nv = _value + (e.Delta > 0 ? 2 : -2);
                if (nv < 0) nv = 0;
                if (nv > 100) nv = 100;
                if (nv != _value)
                {
                    _value = nv;
                    Invalidate();
                    if (ValueChanged != null) ValueChanged(this, EventArgs.Empty);
                }
            }
            base.OnMouseWheel(e);
        }
        protected override void OnKeyDown(KeyEventArgs e)
        {
            int d = 0;
            if (e.KeyCode == Keys.Left || e.KeyCode == Keys.Down) d = -2;
            else if (e.KeyCode == Keys.Right || e.KeyCode == Keys.Up) d = 2;
            else if (e.KeyCode == Keys.Home) d = -100;
            else if (e.KeyCode == Keys.End) d = 100;
            if (Enabled && d != 0)
            {
                int nv = _value + d;
                if (nv < 0) nv = 0;
                if (nv > 100) nv = 100;
                if (nv != _value)
                {
                    _value = nv;
                    Invalidate();
                    if (ValueChanged != null) ValueChanged(this, EventArgs.Empty);
                }
                e.Handled = true;
            }
            base.OnKeyDown(e);
        }
        protected override void OnEnabledChanged(EventArgs e) { Invalidate(); base.OnEnabledChanged(e); }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(BackColor);
            int pad = Pad;
            int cy = Height / 2;
            int th = Dpi.S(6);
            int tw = Width - pad * 2;
            if (tw <= 0) return;
            Rectangle track = new Rectangle(pad, cy - th / 2, tw, th);
            using (GraphicsPath path = CardPanel.RoundRect(track, Math.Max(1, th / 2)))
            {
                using (SolidBrush tb = new SolidBrush(Color.FromArgb(0xE3, 0xE9, 0xF1))) g.FillPath(tb, path);
                int fw = (int)Math.Round(track.Width * _value / 100.0);
                if (fw > 0)
                {
                    if (fw < th) fw = th;
                    Color fc = Enabled ? Color.FromArgb(0x2E, 0x94, 0x8C) : Color.FromArgb(0xC5, 0xCD, 0xD8);
                    GraphicsState st = g.Save();
                    g.SetClip(path);
                    using (SolidBrush fb = new SolidBrush(fc)) g.FillRectangle(fb, pad, cy - th / 2, fw, th);
                    g.Restore(st);
                }
            }
            float tx = pad + tw * (_value / 100f);
            float rad = Dpi.S(8);
            using (SolidBrush sh = new SolidBrush(Color.FromArgb(22, 0, 0, 0)))
                g.FillEllipse(sh, tx - rad + 1, cy - rad + 1.5f, rad * 2, rad * 2);
            using (SolidBrush tb = new SolidBrush(Color.White))
                g.FillEllipse(tb, tx - rad, cy - rad, rad * 2, rad * 2);
            Color edge = !Enabled ? Color.FromArgb(0xA8, 0xB2, 0xC0) : (_hover || _drag ? Color.FromArgb(0x20, 0x6E, 0x69) : Color.FromArgb(0x2E, 0x94, 0x8C));
            using (Pen pen = new Pen(edge, Math.Max(1, Dpi.S(2))))
                g.DrawEllipse(pen, tx - rad, cy - rad, rad * 2, rad * 2);
        }
    }

    // ========================= 数值步进器（现代风格） =========================
    // 替代原生 NumericUpDown：老式凹陷输入框 + 上下小箭头太古老。
    // 圆角胶囊 + 左右 −/+ 按钮（悬停/按下反馈）+ 居中数值，聚焦时青色描边；
    // 支持点击、按住连发、滚轮、↑↓/PgUp/PgDn/Home/End，也可直接输入数字后回车。
    internal class Stepper : Control
    {
        private int _min = 60, _max = 3000, _step = 20, _value = 100;
        private int _hover, _down;       // 0 无 / 1 减 / 2 加
        private string _buf;             // 正在键入的数字串（null = 未在键入）
        private bool _caretOn;
        private System.Windows.Forms.Timer _repeat, _blink;
        private int _repeatCount;

        public event EventHandler ValueChanged;

        public Stepper()
        {
            SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint
                | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw
                | ControlStyles.Selectable, true);
            TabStop = true;
            BackColor = Color.White;   // 卡片底色，圆角外侧清底用
            Font = FontCache.Get("Microsoft YaHei UI", 9f, FontStyle.Regular);
        }

        public int Minimum { get { return _min; } set { _min = value; SetValue(_value); } }
        public int Maximum { get { return _max; } set { _max = value; SetValue(_value); } }
        public int Step { get { return _step; } set { if (value > 0) _step = value; } }

        public int Value
        {
            get { return _value; }
            set { SetValue(value); }
        }

        private int BtnW { get { return Dpi.S(24); } }

        private int Clamp(int v)
        {
            if (v < _min) v = _min;
            if (v > _max) v = _max;
            return v;
        }

        private void SetValue(int v)
        {
            v = Clamp(v);
            bool changed = v != _value;
            _value = v;
            Invalidate();
            if (changed && ValueChanged != null) ValueChanged(this, EventArgs.Empty);
        }

        private void Add(int delta)
        {
            if (_buf != null) CommitEditBuf();
            SetValue(_value + delta);
        }

        public void CommitEdit() { CommitEditBuf(); }

        private void CommitEditBuf()
        {
            if (_buf == null) return;
            string s = _buf;
            _buf = null;
            StopBlink();
            int v;
            if (int.TryParse(s, out v)) SetValue(v);
            else Invalidate();
        }

        private int Hit(Point p)
        {
            if (p.Y < 0 || p.Y >= Height) return 0;
            if (p.X >= 0 && p.X < BtnW) return 1;
            if (p.X >= Width - BtnW && p.X < Width) return 2;
            return 0;
        }

        // ---------- 鼠标 ----------
        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            if (_down == 0)
            {
                int h = Hit(e.Location);
                if (h != _hover) { _hover = h; Invalidate(); }
            }
        }

        protected override void OnMouseLeave(EventArgs e)
        {
            base.OnMouseLeave(e);
            if (_down == 0 && _hover != 0) { _hover = 0; Invalidate(); }
        }

        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            if (e.Button != MouseButtons.Left) return;
            Focus();
            int h = Hit(e.Location);
            if (h == 0) return;
            CommitEditBuf();
            if (h == 1 && _value <= _min) return;
            if (h == 2 && _value >= _max) return;
            _down = h;
            _hover = h;
            Add(h == 1 ? -_step : _step);
            StartRepeat();
            Capture = true;
            Invalidate();
        }

        protected override void OnMouseUp(MouseEventArgs e)
        {
            base.OnMouseUp(e);
            if (e.Button != MouseButtons.Left) return;
            if (_down != 0)
            {
                StopRepeat();
                _down = 0;
                _hover = Hit(e.Location);
                Capture = false;
                Invalidate();
            }
        }

        protected override void OnMouseCaptureChanged(EventArgs e)
        {
            base.OnMouseCaptureChanged(e);
            if (!Capture && _down != 0)
            {
                StopRepeat();
                _down = 0;
                Invalidate();
            }
        }

        protected override void OnMouseWheel(MouseEventArgs e)
        {
            base.OnMouseWheel(e);
            Add(e.Delta > 0 ? _step : -_step);
        }

        private void StartRepeat()
        {
            if (_repeat == null)
            {
                _repeat = new System.Windows.Forms.Timer();
                _repeat.Tick += delegate { OnRepeatTick(); };
            }
            _repeatCount = 0;
            _repeat.Interval = 420;
            _repeat.Start();
        }

        private void OnRepeatTick()
        {
            if (_down == 0) { StopRepeat(); return; }
            _repeatCount++;
            if (_repeatCount == 1) _repeat.Interval = 45;
            Add(_down == 1 ? -_step : _step);
        }

        private void StopRepeat()
        {
            if (_repeat != null) _repeat.Stop();
        }

        // ---------- 键盘 ----------
        protected override bool IsInputKey(Keys keyData)
        {
            Keys k = keyData & Keys.KeyCode;
            if (k == Keys.Up || k == Keys.Down || k == Keys.Left || k == Keys.Right
                || k == Keys.PageUp || k == Keys.PageDown || k == Keys.Home || k == Keys.End)
                return true;
            return base.IsInputKey(keyData);
        }

        protected override void OnKeyDown(KeyEventArgs e)
        {
            base.OnKeyDown(e);
            switch (e.KeyCode)
            {
                case Keys.Up:
                    Add(_step); e.Handled = true; break;
                case Keys.Down:
                    Add(-_step); e.Handled = true; break;
                case Keys.PageUp:
                    Add(_step * 10); e.Handled = true; break;
                case Keys.PageDown:
                    Add(-_step * 10); e.Handled = true; break;
                case Keys.Home:
                    CommitEditBuf(); SetValue(_min); e.Handled = true; break;
                case Keys.End:
                    CommitEditBuf(); SetValue(_max); e.Handled = true; break;
                case Keys.Enter:
                    CommitEditBuf(); e.Handled = true; e.SuppressKeyPress = true; break;
                case Keys.Escape:
                    if (_buf != null)
                    {
                        _buf = null; StopBlink(); Invalidate();
                        e.Handled = true; e.SuppressKeyPress = true;
                    }
                    break;
                case Keys.Back:
                    if (_buf != null)
                    {
                        if (_buf.Length > 0) _buf = _buf.Substring(0, _buf.Length - 1);
                        ResetBlink(); Invalidate();
                        e.Handled = true; e.SuppressKeyPress = true;
                    }
                    break;
            }
        }

        protected override void OnKeyPress(KeyPressEventArgs e)
        {
            base.OnKeyPress(e);
            if (e.KeyChar >= '0' && e.KeyChar <= '9')
            {
                if (_buf == null) _buf = "";
                if (_buf.Length < 4) _buf += e.KeyChar;
                ResetBlink();
                Invalidate();
                e.Handled = true;
            }
        }

        protected override void OnGotFocus(EventArgs e)
        {
            base.OnGotFocus(e);
            Invalidate();
        }

        protected override void OnLostFocus(EventArgs e)
        {
            base.OnLostFocus(e);
            CommitEditBuf();
            StopRepeat();
            _down = 0;
            _hover = 0;
            Invalidate();
        }

        private void ResetBlink()
        {
            _caretOn = true;
            if (_blink == null)
            {
                _blink = new System.Windows.Forms.Timer();
                _blink.Interval = 530;
                _blink.Tick += delegate { _caretOn = !_caretOn; Invalidate(); };
            }
            _blink.Stop();
            _blink.Start();
        }

        private void StopBlink()
        {
            _caretOn = false;
            if (_blink != null) _blink.Stop();
        }

        protected override void OnHandleDestroyed(EventArgs e)
        {
            StopRepeat();
            StopBlink();
            if (_repeat != null) { _repeat.Dispose(); _repeat = null; }
            if (_blink != null) { _blink.Dispose(); _blink = null; }
            base.OnHandleDestroyed(e);
        }

        // ---------- 绘制 ----------
        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(BackColor);

            int bw = BtnW;
            float gs = Dpi.Scale;
            Rectangle r = new Rectangle(0, 0, Width - 1, Height - 1);
            using (GraphicsPath p = CardPanel.RoundRect(r, Dpi.S(8)))
            {
                using (SolidBrush b = new SolidBrush(Color.White)) g.FillPath(b, p);

                // 左右按钮的悬停/按下底色（裁剪在圆角内）
                bool minusHi = _down == 1 || (_down == 0 && _hover == 1);
                bool plusHi = _down == 2 || (_down == 0 && _hover == 2);
                if (minusHi || plusHi)
                {
                    GraphicsState st = g.Save();
                    g.SetClip(p, CombineMode.Replace);
                    if (minusHi)
                    {
                        Color c = (_down == 1) ? Color.FromArgb(0xD9, 0xE7, 0xEA) : Color.FromArgb(0xEC, 0xF3, 0xF6);
                        using (SolidBrush b = new SolidBrush(c)) g.FillRectangle(b, 0, 0, bw, Height);
                    }
                    if (plusHi)
                    {
                        Color c = (_down == 2) ? Color.FromArgb(0xD9, 0xE7, 0xEA) : Color.FromArgb(0xEC, 0xF3, 0xF6);
                        using (SolidBrush b = new SolidBrush(c)) g.FillRectangle(b, Width - bw, 0, bw, Height);
                    }
                    g.Restore(st);
                }

                Color border = Focused ? Color.FromArgb(0x2E, 0x94, 0x8C) : Color.FromArgb(0xDC, 0xE3, 0xEC);
                using (Pen pen = new Pen(border, Focused ? 1.4f * gs : 1f)) g.DrawPath(pen, p);
            }

            float cx1 = bw / 2f, cx2 = Width - bw / 2f, cy = Height / 2f;
            float half = Dpi.S(4);

            bool atMin = (_buf == null && _value <= _min);
            bool atMax = (_buf == null && _value >= _max);
            Color cm = (_down == 1) ? Color.FromArgb(0x20, 0x6E, 0x69)
                     : (_hover == 1 && !atMin) ? Color.FromArgb(0x2E, 0x94, 0x8C)
                     : (atMin ? Color.FromArgb(0xB4, 0xBE, 0xCC) : Color.FromArgb(0x46, 0x53, 0x63));
            Color cp = (_down == 2) ? Color.FromArgb(0x20, 0x6E, 0x69)
                     : (_hover == 2 && !atMax) ? Color.FromArgb(0x2E, 0x94, 0x8C)
                     : (atMax ? Color.FromArgb(0xB4, 0xBE, 0xCC) : Color.FromArgb(0x46, 0x53, 0x63));

            using (Pen pen = new Pen(cm, 1.6f * gs))
            {
                pen.StartCap = LineCap.Round; pen.EndCap = LineCap.Round;
                g.DrawLine(pen, cx1 - half, cy, cx1 + half, cy);
            }
            using (Pen pen = new Pen(cp, 1.6f * gs))
            {
                pen.StartCap = LineCap.Round; pen.EndCap = LineCap.Round;
                g.DrawLine(pen, cx2 - half, cy, cx2 + half, cy);
                g.DrawLine(pen, cx2, cy - half, cx2, cy + half);
            }

            string s = (_buf != null) ? _buf : _value.ToString();
            Rectangle tr = new Rectangle(bw, 0, Width - bw * 2, Height);
            TextRenderer.DrawText(g, s, Font, tr, Color.FromArgb(0x1F, 0x27, 0x33),
                TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix);

            if (_buf != null && Focused && _caretOn)
            {
                int tw = TextRenderer.MeasureText(g, s, Font).Width;
                int cx = Width / 2 + tw / 2 + Dpi.S(2);
                int ch = Dpi.S(14);
                using (Pen pen = new Pen(Color.FromArgb(0x2E, 0x94, 0x8C), Math.Max(1f, 1.2f * gs)))
                    g.DrawLine(pen, cx, Height / 2f - ch / 2f, cx, Height / 2f + ch / 2f);
            }
        }
    }

    // ========================= 自绘下拉列表（丝滑滚动） =========================
    // 原生 ComboBox 的下拉是系统 ListBox：滚一格跳一行，没有过渡。
    // 这里拦掉系统下拉，换成这个无边框弹窗：像素级滚动 + 缓出动画。
    // 只在展开期间存在（关闭即 Dispose），常驻资源占用为 0。
    internal class SmoothDropPopup : Form
    {
        private const int WM_LBUTTONUP = 0x0202;
        private const int WM_MOUSEWHEEL = 0x020A;
        private const int WM_CAPTURECHANGED = 0x0215;

        private readonly ComboBox _combo;
        private readonly string[] _items;
        private readonly int _count;
        private readonly int _itemH, _padTop, _padBottom, _sbW;
        private readonly Font _itemFont;
        private int _sel;
        private double _scroll, _target;
        private bool _animating;
        private System.Windows.Forms.Timer _timer;
        private int _downMode;   // 0 无 / 1 按在列表项上 / 2 拖滑块
        private int _dragOffset;
        private bool _closing;

        public Action ClosedCallback;
        public ComboBox Combo { get { return _combo; } }

        public SmoothDropPopup(ComboBox combo, string[] items, int sel)
        {
            _combo = combo;
            _items = items;
            _count = items.Length;
            _sel = (sel >= 0 && sel < _count) ? sel : 0;

            _itemH = Dpi.S(30);
            _padTop = Dpi.S(4);
            _padBottom = Dpi.S(4);
            _sbW = Dpi.S(16);
            _itemFont = FontCache.Get("Microsoft YaHei UI", 9f, FontStyle.Regular);

            FormBorderStyle = FormBorderStyle.None;
            ShowInTaskbar = false;
            StartPosition = FormStartPosition.Manual;
            AutoScaleMode = AutoScaleMode.None;
            BackColor = Color.White;
            Font = _itemFont;
            Text = "";
            DoubleBuffered = true;
            SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint
                | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);

            Rectangle cr = combo.RectangleToScreen(combo.ClientRectangle);
            int w = cr.Width;
            int rows = _count < 10 ? _count : 10;
            int h = _padTop + _padBottom + rows * _itemH;

            // 下方放不下就往上翻，别超出屏幕工作区
            Rectangle wa = Screen.FromPoint(new Point(cr.Left, cr.Bottom)).WorkingArea;
            int x = cr.Left, y = cr.Bottom;
            if (y + h > wa.Bottom)
            {
                if (cr.Top - h >= wa.Top) y = cr.Top - h;
                else y = wa.Bottom - h;
            }
            if (x + w > wa.Right) x = wa.Right - w;
            if (x < wa.Left) x = wa.Left;
            Bounds = new Rectangle(x, y, w, h);

            // 圆角外形
            using (GraphicsPath p = CardPanel.RoundRect(new Rectangle(0, 0, w, h), Dpi.S(8)))
                Region = new Region(p);

            // 初始位置：让当前选中项大致居中
            int viewH = h - _padTop - _padBottom;
            int maxScroll = _count * _itemH - viewH;
            if (maxScroll < 0) maxScroll = 0;
            double init = _sel * (double)_itemH - (viewH - _itemH) / 2.0;
            if (init < 0) init = 0;
            if (init > maxScroll) init = maxScroll;
            _scroll = _target = init;

            _timer = new System.Windows.Forms.Timer();
            _timer.Interval = 15;
            _timer.Tick += delegate { OnAnimTick(); };
        }

        protected override bool ShowWithoutActivation { get { return true; } }

        protected override CreateParams CreateParams
        {
            get
            {
                CreateParams cp = base.CreateParams;
                cp.ClassStyle |= 0x20000;   // CS_DROPSHADOW，加一点投影
                return cp;
            }
        }

        protected override void OnShown(EventArgs e)
        {
            base.OnShown(e);
            Capture = true;   // 用鼠标捕获代替焦点：主窗口保持激活，滚轮消息发给 ComboBox 转发到这边
            Invalidate();
        }

        protected override void OnFormClosed(FormClosedEventArgs e)
        {
            if (_timer != null) { _timer.Stop(); _timer.Dispose(); _timer = null; }
            base.OnFormClosed(e);
            if (ClosedCallback != null) ClosedCallback();
        }

        protected override void WndProc(ref Message m)
        {
            if (m.Msg == WM_MOUSEWHEEL)
            {
                WheelDelta((short)((long)m.WParam >> 16));
                return;
            }
            if (m.Msg == WM_LBUTTONUP)
            {
                // 自己处理鼠标抬起。不能交给 WinForms 的 WmMouseUp：它在抬起后会自动
                // Capture = false，触发 WM_CAPTURECHANGED(lParam=0)，弹窗会刚拉开就关掉。
                int lp = (int)(long)m.LParam;
                HandleMouseUp((short)(lp & 0xFFFF), (short)((lp >> 16) & 0xFFFF));
                return;
            }
            if (m.Msg == WM_CAPTURECHANGED)
            {
                base.WndProc(ref m);
                if (!_closing && (IntPtr)m.LParam != Handle) CloseDrop();
                return;
            }
            base.WndProc(ref m);
        }

        // ---------- 滚动状态 ----------
        private int MaxScroll()
        {
            int viewH = ClientSize.Height - _padTop - _padBottom;
            int m = _count * _itemH - viewH;
            return m > 0 ? m : 0;
        }

        private void StopAnim()
        {
            _animating = false;
            if (_timer != null) _timer.Stop();
        }

        private void SetTarget(double t)
        {
            int mx = MaxScroll();
            if (t < 0) t = 0;
            if (t > mx) t = mx;
            _target = t;
            if (_scroll == t) { StopAnim(); return; }
            if (!_animating)
            {
                _animating = true;
                if (_timer != null) _timer.Start();
            }
        }

        public void WheelDelta(int delta)
        {
            // 滚轮每格（120）= 3 行；触控板/高精度滚轮的小增量按比例走
            double px = -(double)delta / 120.0 * _itemH * 3.0;
            SetTarget(_target + px);
        }

        private void OnAnimTick()
        {
            double diff = _target - _scroll;
            if (diff > -0.35 && diff < 0.35)
            {
                _scroll = _target;
                StopAnim();
            }
            else
            {
                _scroll += diff * 0.30;   // 缓出：越接近目标越慢
            }
            Invalidate();
        }

        private void EnsureVisible(int idx)
        {
            double viewH = ClientSize.Height - _padTop - _padBottom;
            double top = idx * (double)_itemH;
            double bot = top + _itemH;
            if (top < _target) SetTarget(top);
            else if (bot > _target + viewH) SetTarget(bot - viewH);
        }

        private int ItemAt(int x, int y)
        {
            int w = ClientSize.Width, h = ClientSize.Height;
            int listTop = _padTop, listBot = h - _padBottom;
            if (y < listTop || y >= listBot) return -1;
            if (x < 0 || x >= w - _sbW) return -1;
            int idx = (int)Math.Floor((_scroll + (y - listTop)) / (double)_itemH);
            if (idx < 0 || idx >= _count) return -1;
            return idx;
        }

        private void ThumbMetrics(out Rectangle thumb, out int trackTop, out int trackH)
        {
            int w = ClientSize.Width, h = ClientSize.Height;
            int listTop = _padTop, listBot = h - _padBottom;
            int viewH = listBot - listTop;
            int contentH = _count * _itemH;
            trackTop = listTop + Dpi.S(4);
            trackH = (listBot - Dpi.S(4)) - trackTop;
            thumb = Rectangle.Empty;
            if (contentH <= viewH || trackH <= 0) return;
            int th = (int)((long)trackH * viewH / contentH);
            if (th < Dpi.S(26)) th = Dpi.S(26);
            if (th > trackH) th = trackH;
            int maxScroll = contentH - viewH;
            int ty = trackTop + (int)((double)(trackH - th) * (_scroll / maxScroll) + 0.5);
            int sbX = w - Dpi.S(10);
            thumb = new Rectangle(sbX, ty, Dpi.S(5), th);
        }

        // ---------- 绘制 ----------
        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            int w = ClientSize.Width, h = ClientSize.Height;
            g.SmoothingMode = SmoothingMode.AntiAlias;

            // 白色圆角底板 + 细边框
            using (GraphicsPath p = CardPanel.RoundRect(new Rectangle(0, 0, w - 1, h - 1), Dpi.S(8)))
            {
                using (SolidBrush b = new SolidBrush(Color.White)) g.FillPath(b, p);
                using (Pen pen = new Pen(Color.FromArgb(0xCE, 0xD7, 0xE1))) g.DrawPath(pen, p);
            }

            int listTop = _padTop, listBot = h - _padBottom;
            int listH = listBot - listTop;
            int contentH = _count * _itemH;
            int maxScroll = contentH - listH;
            if (maxScroll < 0) maxScroll = 0;

            // 列表区域裁剪：滚到一半的行只露出视口内的部分
            Region oldClip = g.Clip;
            g.SetClip(new Rectangle(0, listTop, w, listH), CombineMode.Intersect);
            for (int i = 0; i < _count; i++)
            {
                int y = listTop + (int)Math.Floor(i * (double)_itemH - _scroll + 0.5);
                if (y >= listBot) break;
                if (y + _itemH <= listTop) continue;
                if (i == _sel)
                {
                    Rectangle ir = new Rectangle(Dpi.S(5), y, w - _sbW - Dpi.S(5), _itemH);
                    using (GraphicsPath hp = CardPanel.RoundRect(ir, Dpi.S(6)))
                    using (SolidBrush b = new SolidBrush(Color.FromArgb(0x2E, 0x94, 0x8C)))
                        g.FillPath(b, hp);
                }
                Color tc = (i == _sel) ? Color.White : Color.FromArgb(0x1F, 0x27, 0x33);
                Rectangle tr = new Rectangle(Dpi.S(14), y, w - _sbW - Dpi.S(20), _itemH);
                TextRenderer.DrawText(g, _items[i], _itemFont, tr, tc,
                    TextFormatFlags.Left | TextFormatFlags.SingleLine | TextFormatFlags.VerticalCenter
                    | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
            }
            g.Clip = oldClip;

            // 滚动条（细胶囊，可拖）
            if (maxScroll > 0)
            {
                Rectangle thumb; int tt, thh;
                ThumbMetrics(out thumb, out tt, out thh);
                if (thumb.Height > 0)
                {
                    Color sc = (_downMode == 2) ? Color.FromArgb(0x8F, 0x9D, 0xAD)
                                                : Color.FromArgb(0xC5, 0xCE, 0xD9);
                    using (GraphicsPath sp = CardPanel.RoundRect(thumb, Dpi.S(2)))
                    using (SolidBrush b = new SolidBrush(sc)) g.FillPath(b, sp);
                }
            }
        }

        // ---------- 鼠标 ----------
        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            if (_downMode == 2)
            {
                Rectangle thumb; int tt, thh;
                ThumbMetrics(out thumb, out tt, out thh);
                int mx = MaxScroll();
                int span = thh - thumb.Height;
                if (mx > 0 && span > 0)
                {
                    double frac = (double)(e.Y - _dragOffset - tt) / (double)span;
                    if (frac < 0) frac = 0;
                    if (frac > 1) frac = 1;
                    _scroll = _target = frac * mx;
                    StopAnim();
                    Invalidate();
                }
                return;
            }
            int idx = ItemAt(e.X, e.Y);
            if (idx >= 0 && idx != _sel)
            {
                _sel = idx;
                Invalidate();
            }
        }

        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            if (e.Button != MouseButtons.Left) return;
            if (e.X < 0 || e.Y < 0 || e.X >= ClientSize.Width || e.Y >= ClientSize.Height)
            {
                CloseDrop();   // 点在下拉框外面（捕获状态下也会送到这里）
                return;
            }
            Rectangle thumb; int tt, thh;
            ThumbMetrics(out thumb, out tt, out thh);
            if (thumb.Height > 0 && e.X >= ClientSize.Width - _sbW)
            {
                if (e.Y >= thumb.Top && e.Y < thumb.Bottom)
                {
                    _downMode = 2;
                    _dragOffset = e.Y - thumb.Top;
                    Invalidate();
                    return;
                }
                // 点轨道：向上/下翻一屏（带动画）
                int dir = (e.Y < thumb.Top) ? -1 : 1;
                int viewH = ClientSize.Height - _padTop - _padBottom;
                SetTarget(_target + dir * viewH * 0.9);
                return;
            }
            int idx = ItemAt(e.X, e.Y);
            if (idx >= 0)
            {
                _downMode = 1;
                _sel = idx;
                Invalidate();
            }
        }

        private void HandleMouseUp(int x, int y)
        {
            int mode = _downMode;
            _downMode = 0;
            if (mode == 1)
            {
                int idx = ItemAt(x, y);
                if (idx >= 0) Pick(idx);
            }
            else if (mode == 2)
            {
                Invalidate();
            }
        }

        // ---------- 键盘 ----------
        // 返回 true 表示已处理，调用方不再把按键传给 ComboBox
        public bool Key(int vk)
        {
            int viewRows = (ClientSize.Height - _padTop - _padBottom) / _itemH;
            if (viewRows < 1) viewRows = 1;
            switch (vk)
            {
                case 0x26:   // VK_UP
                    if (_sel > 0) _sel--;
                    EnsureVisible(_sel); Invalidate(); return true;
                case 0x28:   // VK_DOWN
                    if (_sel < _count - 1) _sel++;
                    EnsureVisible(_sel); Invalidate(); return true;
                case 0x21:   // VK_PRIOR
                    _sel -= viewRows; if (_sel < 0) _sel = 0;
                    EnsureVisible(_sel); Invalidate(); return true;
                case 0x22:   // VK_NEXT
                    _sel += viewRows; if (_sel > _count - 1) _sel = _count - 1;
                    EnsureVisible(_sel); Invalidate(); return true;
                case 0x24:   // VK_HOME
                    _sel = 0; EnsureVisible(0); Invalidate(); return true;
                case 0x23:   // VK_END
                    _sel = _count - 1; EnsureVisible(_sel); Invalidate(); return true;
                case 0x0D:   // VK_RETURN
                    Pick(_sel); return true;
                case 0x1B:   // VK_ESCAPE
                    CloseDrop(); return true;
                case 0x09:   // VK_TAB：收起，让系统移动焦点
                    CloseDrop(); return false;
                default:
                    return false;
            }
        }

        public void Pick(int idx)
        {
            ComboBox combo = _combo;
            int n = _count;
            int pick = idx;
            CloseDrop();
            if (combo != null && pick >= 0 && pick < n) combo.SelectedIndex = pick;
        }

        public void CloseDrop()
        {
            if (_closing || IsDisposed) return;
            _closing = true;
            try
            {
                StopAnim();
                if (_timer != null) { _timer.Dispose(); _timer = null; }
                if (Capture) Capture = false;
                Close();
            }
            catch { }
        }
    }

    // 拦掉 ComboBox 的点击/按键/滚轮，转给自绘下拉弹窗
    internal class ComboHook : NativeWindow
    {
        private readonly MainForm _owner;
        private readonly ComboBox _combo;

        public ComboHook(MainForm owner, ComboBox combo)
        {
            _owner = owner;
            _combo = combo;
        }

        protected override void WndProc(ref Message m)
        {
            SmoothDropPopup dd = _owner.Drop;
            bool mine = dd != null && dd.Combo == _combo;

            switch (m.Msg)
            {
                case 0x0201:   // WM_LBUTTONDOWN
                    _combo.Focus();
                    _owner.OpenDropFor(_combo);
                    return;
                case 0x0202:   // WM_LBUTTONUP
                case 0x0203:   // WM_LBUTTONDBLCLK
                    return;
                case 0x0102:   // WM_CHAR
                    if ((int)m.WParam == ' ') { _owner.OpenDropFor(_combo); return; }
                    break;
                case 0x0104:   // WM_SYSKEYDOWN
                    if ((int)m.WParam == 0x28) { _owner.OpenDropFor(_combo); return; }
                    break;
                case 0x0100:   // WM_KEYDOWN
                    {
                        int vk = (int)m.WParam;
                        if (mine)
                        {
                            if (dd.Key(vk)) return;
                            break;
                        }
                        if (vk == 0x28) { _owner.OpenDropFor(_combo); return; }                       // VK_DOWN
                        if (vk == 0x73 && (Control.ModifierKeys & Keys.Alt) == 0)                    // VK_F4（不带 Alt）
                        { _owner.OpenDropFor(_combo); return; }
                        break;
                    }
                case 0x020A:   // WM_MOUSEWHEEL
                    if (mine) { dd.WheelDelta((short)((long)m.WParam >> 16)); return; }
                    break;
                case 0x0008:   // WM_KILLFOCUS
                    if (mine) _owner.CloseDrop();
                    break;
            }
            base.WndProc(ref m);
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
        private Label _lblReceiver;
        private Label _lblCurrent;
        private Label _lblMonitor;
        private Label _lblBattery;
        private Label _lblBatteryUpdated;
        private Label _lblTarget;
        private ComboBox _cmbOffline;
        private ComboBox _cmbOnline;
        private CheckBox _chkMicAuto;
        private CheckBox _chkAutoStart;
        private CheckBox _chkPause;
        private CheckBox _chkTrayBattery;
        private CheckBox _chkLowBattery;
        private Stepper _numPoll;
        private Stepper _numBattery;
        private TextBox _txtLog;
        private CardPanel _cardConflict;
        private Label _lblConflictTitle;
        private Label _lblConflictBody;
        private System.Windows.Forms.Timer _guardTimer;
        private System.Windows.Forms.Timer _micTimer;
        private MicLevelBar _micLevel;
        private VolumeSlider _micVol;
        private Label _lblMicStatus;
        private Label _lblMicLevelPct;
        private Label _lblMicVolPct;
        private PillButton _btnMicMute;
        private MicLevelMonitor _micMon;
        private string _micId = "";
        private bool _micTargetOk;
        private bool _micMuted;
        private bool _micMonFailed;
        private int _micNextOpenTry;
        private int _micTick;
        private float _micSmooth;
        private bool _micLogOpenOk, _micLogOpenFail;
        private CheckBox _chkAutoUpdate;
        private PillButton _btnDiag;
        private PillButton _btnSave, _btnTest, _btnRefresh, _btnLogDir, _btnBattery, _btnCopyLog;
        private PillButton _btnPhoneRefresh, _btnPhoneConnect;
        private Label _lblPhoneStatus;
        private CheckBox _chkPhoneAuto, _chkPhoneOffline, _chkPhoneReconnect;
        private ComboBox _cmbPhone;
        private SmoothDropPopup _drop;
        private ComboHook _hookOffline, _hookOnline, _hookPhone;
        private bool _syncingToggles;
        private bool _syncingPhone;
        private List<PhoneDevice> _phoneDevs = new List<PhoneDevice>();

        // 字体只建一次并复用：每开一次界面 new 十几个 Font 会不断累积 GDI 句柄
        private static Font F(float size) { return FontCache.Get("Microsoft YaHei UI", size, FontStyle.Regular); }
        private static Font F(float size, FontStyle style) { return FontCache.Get("Microsoft YaHei UI", size, style); }

        private static void B(Control c, int x, int y, int w, int h)
        {
            c.Tag = new int[] { x, y, w, h };   // 记录逻辑坐标，跨显示器 DPI 变化时按新比例重排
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
            ClientSize = new Size(Dpi.S(520), Dpi.S(1004));

            DoubleBuffered = true;

            try { Icon = new Icon(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "app.ico"), new Size(Dpi.S(32), Dpi.S(32))); }
            catch { }

            // ---------- 状态卡片 ----------
            CardPanel card = new CardPanel();
            B(card, 16, 16, 488, 128);
            Controls.Add(card);

            Label capStatus = Caption("运行状态");
            B(capStatus, 18, 12, 170, 16);
            card.Controls.Add(capStatus);

            _lblTarget = new Label();
            _lblTarget.Font = F(8.5f);
            _lblTarget.ForeColor = TextMuted;
            _lblTarget.BackColor = Color.Transparent;
            _lblTarget.TextAlign = ContentAlignment.MiddleRight;
            _lblTarget.AutoEllipsis = true;
            _lblTarget.Text = "监控目标：…";
            B(_lblTarget, 196, 12, 274, 16);
            card.Controls.Add(_lblTarget);

            _lblHeadset = new Label();
            _lblHeadset.Font = F(13.5f, FontStyle.Bold);
            _lblHeadset.ForeColor = TextMuted;
            _lblHeadset.BackColor = Color.Transparent;
            _lblHeadset.Text = "耳机：检测中…";
            B(_lblHeadset, 18, 30, 242, 28);
            card.Controls.Add(_lblHeadset);

            _lblReceiver = new Label();
            _lblReceiver.Font = F(10f, FontStyle.Bold);
            _lblReceiver.ForeColor = TextMuted;
            _lblReceiver.BackColor = Color.Transparent;
            _lblReceiver.TextAlign = ContentAlignment.MiddleRight;
            _lblReceiver.AutoEllipsis = true;
            _lblReceiver.Text = "接收器：检测中…";
            B(_lblReceiver, 260, 34, 208, 20);
            card.Controls.Add(_lblReceiver);

            _lblCurrent = Body("当前默认播放：…", 9f, TextSub);
            B(_lblCurrent, 18, 60, 450, 18);
            card.Controls.Add(_lblCurrent);

            _lblMonitor = Body("监控：启动中", 8.5f, TextMuted);
            B(_lblMonitor, 18, 78, 450, 16);
            card.Controls.Add(_lblMonitor);

            _lblBattery = new Label();
            _lblBattery.Font = F(10f, FontStyle.Bold);
            _lblBattery.ForeColor = TextMuted;
            _lblBattery.BackColor = Color.Transparent;
            _lblBattery.AutoEllipsis = true;
            _lblBattery.Text = "电量：检测中…";
            B(_lblBattery, 18, 100, 296, 22);
            card.Controls.Add(_lblBattery);

            _lblBatteryUpdated = new Label();
            _lblBatteryUpdated.Font = F(8.5f);
            _lblBatteryUpdated.ForeColor = TextMuted;
            _lblBatteryUpdated.BackColor = Color.Transparent;
            _lblBatteryUpdated.TextAlign = ContentAlignment.MiddleRight;
            _lblBatteryUpdated.AutoEllipsis = true;
            _lblBatteryUpdated.Text = "尚未获取";
            B(_lblBatteryUpdated, 312, 103, 156, 18);
            card.Controls.Add(_lblBatteryUpdated);

            // ---------- 切换规则 ----------
            CardPanel card2 = new CardPanel();
            B(card2, 16, 154, 488, 176);
            Controls.Add(card2);

            Label capRule = Caption("切换规则");
            B(capRule, 18, 12, 200, 16);
            card2.Controls.Add(capRule);

            Label l1 = Body("兜底输出设备（原扬声器不可用时）", 9f, TextSub);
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

            // 下拉列表换成自绘弹窗（原生下拉滚轮是一格一行硬跳，不丝滑）
            _hookOffline = new ComboHook(this, _cmbOffline);
            _hookOffline.AssignHandle(_cmbOffline.Handle);
            _hookOnline = new ComboHook(this, _cmbOnline);
            _hookOnline.AssignHandle(_cmbOnline.Handle);

            _chkMicAuto = new CheckBox();
            _chkMicAuto.Text = "耳机连上自动切麦克风并解除静音";
            _chkMicAuto.Font = F(9f);
            _chkMicAuto.ForeColor = TextMain;
            _chkMicAuto.BackColor = Color.Transparent;
            _chkMicAuto.Checked = Prefs.MicAutoSwitch;
            _chkMicAuto.CheckedChanged += delegate
            {
                Prefs.MicAutoSwitch = _chkMicAuto.Checked;
                Prefs.Save();
                Prefs.Log("耳机连上自动切麦克风 = " + (Prefs.MicAutoSwitch ? "开" : "关"));
                if (Prefs.MicAutoSwitch) _engine.RequestOnlineRecheck();
            };
            B(_chkMicAuto, 214, 8, 240, 24);
            card2.Controls.Add(_chkMicAuto);

            Label hint = Body("连上时记住当前扬声器，断开恢复；不可用才切兜底设备。\r\n只在默认播放仍是耳机时切换，手动选的设备不会被抢。", 8.5f, TextMuted);
            B(hint, 18, 144, 340, 32);
            card2.Controls.Add(hint);

            _btnRefresh = new PillButton(false);
            _btnRefresh.Text = "刷新列表";
            B(_btnRefresh, 380, 144, 90, 30);
            _btnRefresh.Click += delegate { LoadEndpoints(true); };
            card2.Controls.Add(_btnRefresh);

            // ---------- 耳机麦克风（实时电平 + 音量 + 静音） ----------
            CardPanel cardMic = new CardPanel();
            B(cardMic, 16, 340, 488, 100);
            Controls.Add(cardMic);

            Label capMic = Caption("耳机麦克风");
            B(capMic, 18, 12, 110, 16);
            cardMic.Controls.Add(capMic);

            _lblMicStatus = new Label();
            _lblMicStatus.Font = F(8.5f);
            _lblMicStatus.ForeColor = TextMuted;
            _lblMicStatus.BackColor = Color.Transparent;
            _lblMicStatus.TextAlign = ContentAlignment.MiddleRight;
            _lblMicStatus.AutoEllipsis = true;
            _lblMicStatus.Text = "当前：检测中…";
            B(_lblMicStatus, 128, 11, 342, 18);
            cardMic.Controls.Add(_lblMicStatus);

            Label lMicLevel = Body("电平", 9f, TextSub);
            B(lMicLevel, 18, 38, 36, 18);
            cardMic.Controls.Add(lMicLevel);

            _micLevel = new MicLevelBar();
            B(_micLevel, 58, 40, 290, 14);
            _micLevel.Enabled = false;
            cardMic.Controls.Add(_micLevel);

            _lblMicLevelPct = Body("—", 8.5f, TextMuted);
            _lblMicLevelPct.TextAlign = ContentAlignment.MiddleRight;
            B(_lblMicLevelPct, 354, 38, 44, 18);
            cardMic.Controls.Add(_lblMicLevelPct);

            Label lMicVol = Body("音量", 9f, TextSub);
            B(lMicVol, 18, 68, 36, 20);
            cardMic.Controls.Add(lMicVol);

            _micVol = new VolumeSlider();
            B(_micVol, 58, 66, 274, 24);
            _micVol.Enabled = false;
            _micVol.ValueChanged += delegate
            {
                _lblMicVolPct.Text = _micVol.Value + "%";
                if (_micTargetOk && _micId.Length > 0)
                {
                    int hr = Audio.SetMicVolumePercent(_micId, _micVol.Value);
                    if (hr != 0) Prefs.Log("[麦克风] 设置音量失败 0x" + hr.ToString("X8"));
                }
            };
            cardMic.Controls.Add(_micVol);

            _lblMicVolPct = Body("—", 9f, TextSub);
            _lblMicVolPct.TextAlign = ContentAlignment.MiddleRight;
            B(_lblMicVolPct, 336, 68, 38, 20);
            cardMic.Controls.Add(_lblMicVolPct);

            _btnMicMute = new PillButton(false);
            _btnMicMute.Text = "静音";
            _btnMicMute.Enabled = false;
            B(_btnMicMute, 384, 64, 86, 28);
            _btnMicMute.Click += delegate
            {
                if (!_micTargetOk || _micId.Length == 0) return;
                bool target = !_micMuted;
                int hr = Audio.SetMicMute(_micId, target);
                if (hr == 0)
                {
                    _micMuted = target;
                    Prefs.Log("[麦克风] " + (target ? "已手动静音（2.4G 耳机麦克风）" : "已手动取消静音（2.4G 耳机麦克风）"));
                    RefreshMicCard();
                }
                else Prefs.Log("[麦克风] 切换静音失败 0x" + hr.ToString("X8"));
            };
            cardMic.Controls.Add(_btnMicMute);

            // ---------- 启动与运行 ----------
            CardPanel card3 = new CardPanel();
            B(card3, 16, 450, 488, 184);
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
                _engine.RefreshPhoneAudio();
                UpdateLabels();
            };
            B(_chkPause, 18, 64, 110, 22);
            card3.Controls.Add(_chkPause);

            Label l3 = Body("检测间隔", 9f, TextSub);
            B(l3, 160, 66, 60, 18);
            card3.Controls.Add(l3);

            _numPoll = new Stepper();
            _numPoll.Minimum = 60;
            _numPoll.Maximum = 3000;
            _numPoll.Step = 20;
            _numPoll.Value = Math.Max(60, Math.Min(3000, Prefs.PollMs));
            B(_numPoll, 220, 62, 96, 26);
            card3.Controls.Add(_numPoll);

            Label l4 = Body("毫秒", 9f, TextMuted);
            B(l4, 322, 66, 40, 18);
            card3.Controls.Add(l4);

            Label l5 = Body("电量间隔", 9f, TextSub);
            B(l5, 18, 98, 58, 18);
            card3.Controls.Add(l5);

            _numBattery = new Stepper();
            _numBattery.Minimum = 0;
            _numBattery.Maximum = 1440;
            _numBattery.Step = 1;
            _numBattery.Value = Math.Max(0, Math.Min(1440, Prefs.BatteryPollMin));
            B(_numBattery, 78, 94, 76, 26);
            card3.Controls.Add(_numBattery);

            Label l6 = Body("分钟（0=关闭）", 8.5f, TextMuted);
            B(l6, 160, 98, 110, 18);
            card3.Controls.Add(l6);

            _btnBattery = new PillButton(false);
            _btnBattery.Text = "立即获取";
            B(_btnBattery, 370, 92, 100, 28);
            _btnBattery.Click += delegate { _engine.RequestBattery(); UpdateLabels(); };
            card3.Controls.Add(_btnBattery);

            _syncingToggles = true;
            _chkTrayBattery = new CheckBox();
            _chkTrayBattery.Text = "托盘显示电量图标";
            _chkTrayBattery.Font = F(9f);
            _chkTrayBattery.ForeColor = TextMain;
            _chkTrayBattery.BackColor = Color.Transparent;
            _chkTrayBattery.Checked = Prefs.ShowBatteryTray;
            _chkTrayBattery.CheckedChanged += delegate
            {
                if (_syncingToggles) return;
                Prefs.ShowBatteryTray = _chkTrayBattery.Checked;
                Prefs.Save();
                Prefs.Log("托盘电量图标 = " + (Prefs.ShowBatteryTray ? "开" : "关"));
                _engine.RefreshState();
            };
            B(_chkTrayBattery, 18, 126, 180, 22);
            card3.Controls.Add(_chkTrayBattery);

            _chkLowBattery = new CheckBox();
            _chkLowBattery.Text = "低电量提醒（20%/10%）";
            _chkLowBattery.Font = F(9f);
            _chkLowBattery.ForeColor = TextMain;
            _chkLowBattery.BackColor = Color.Transparent;
            _chkLowBattery.Checked = Prefs.LowBatteryNotify;
            _chkLowBattery.CheckedChanged += delegate
            {
                if (_syncingToggles) return;
                Prefs.LowBatteryNotify = _chkLowBattery.Checked;
                Prefs.Save();
                Prefs.Log("低电量提醒 = " + (Prefs.LowBatteryNotify ? "开" : "关"));
                _engine.RefreshState();
            };
            B(_chkLowBattery, 206, 126, 260, 22);
            card3.Controls.Add(_chkLowBattery);

            _chkAutoUpdate = new CheckBox();
            _chkAutoUpdate.Text = "启动时每天检查一次更新（只提示，不自动安装）";
            _chkAutoUpdate.Font = F(9f);
            _chkAutoUpdate.ForeColor = TextMain;
            _chkAutoUpdate.BackColor = Color.Transparent;
            _chkAutoUpdate.Checked = Prefs.AutoUpdateCheck;
            _chkAutoUpdate.CheckedChanged += delegate
            {
                Prefs.AutoUpdateCheck = _chkAutoUpdate.Checked;
                Prefs.Save();
                Prefs.Log("启动时自动检查更新 = " + (Prefs.AutoUpdateCheck ? "开" : "关"));
            };
            B(_chkAutoUpdate, 18, 154, 360, 22);
            card3.Controls.Add(_chkAutoUpdate);
            _syncingToggles = false;

            _btnDiag = new PillButton(false);
            _btnDiag.Text = "导出诊断包";
            B(_btnDiag, 274, 92, 90, 28);
            _btnDiag.Click += delegate
            {
                try
                {
                    string p = Diagnostics.Export(_engine);
                    MessageBox.Show(this, "诊断包已导出到：\n" + p + "\n\n只包含日志、脱敏配置和系统/音频诊断信息，不会上传到网络。",
                        "导出诊断包", MessageBoxButtons.OK, MessageBoxIcon.Information);
                }
                catch (Exception ex)
                {
                    Prefs.Log("导出诊断包失败: " + ex.Message);
                    MessageBox.Show(this, "导出诊断包失败：" + ex.Message, "导出诊断包",
                        MessageBoxButtons.OK, MessageBoxIcon.Warning);
                }
            };
            card3.Controls.Add(_btnDiag);

            // ---------- 手机蓝牙音频（A2DP Sink，辅助功能） ----------
            CardPanel card4 = new CardPanel();
            B(card4, 16, 644, 488, 196);
            Controls.Add(card4);

            Label capPhone = Caption("手机蓝牙音频（A2DP Sink）");
            B(capPhone, 18, 12, 300, 16);
            card4.Controls.Add(capPhone);

            _lblPhoneStatus = new Label();
            _lblPhoneStatus.Font = F(9.5f, FontStyle.Bold);
            _lblPhoneStatus.ForeColor = TextMuted;
            _lblPhoneStatus.BackColor = Color.Transparent;
            _lblPhoneStatus.AutoEllipsis = true;
            _lblPhoneStatus.Text = "手机音频：未启用";
            B(_lblPhoneStatus, 18, 33, 452, 22);
            card4.Controls.Add(_lblPhoneStatus);

            _syncingToggles = true;
            _chkPhoneAuto = new CheckBox();
            _chkPhoneAuto.Text = "耳机连上时自动检测并连接手机";
            _chkPhoneAuto.Font = F(9f);
            _chkPhoneAuto.ForeColor = TextMain;
            _chkPhoneAuto.BackColor = Color.Transparent;
            _chkPhoneAuto.Checked = Prefs.PhoneAudioAuto;
            _chkPhoneAuto.CheckedChanged += delegate
            {
                if (_syncingToggles) return;
                Prefs.PhoneAudioAuto = _chkPhoneAuto.Checked;
                Prefs.Save();
                Prefs.Log("手机音频自动连接 = " + (Prefs.PhoneAudioAuto ? "开" : "关"));
                _engine.RefreshPhoneAudio();
                UpdateLabels();
            };
            B(_chkPhoneAuto, 18, 60, 244, 22);
            card4.Controls.Add(_chkPhoneAuto);

            _chkPhoneOffline = new CheckBox();
            _chkPhoneOffline.Text = "耳机断开时同时断开";
            _chkPhoneOffline.Font = F(9f);
            _chkPhoneOffline.ForeColor = TextMain;
            _chkPhoneOffline.BackColor = Color.Transparent;
            _chkPhoneOffline.Checked = Prefs.PhoneAudioDisconnectOffline;
            _chkPhoneOffline.CheckedChanged += delegate
            {
                if (_syncingToggles) return;
                Prefs.PhoneAudioDisconnectOffline = _chkPhoneOffline.Checked;
                Prefs.Save();
                Prefs.Log("耳机断开时断开手机音频 = " + (Prefs.PhoneAudioDisconnectOffline ? "开" : "关"));
                _engine.RefreshPhoneAudio();
                UpdateLabels();
            };
            B(_chkPhoneOffline, 266, 60, 206, 22);
            card4.Controls.Add(_chkPhoneOffline);

            _chkPhoneReconnect = new CheckBox();
            _chkPhoneReconnect.Text = "首次连接后自动断开重连一次（修复首次无声）";
            _chkPhoneReconnect.Font = F(9f);
            _chkPhoneReconnect.ForeColor = TextMain;
            _chkPhoneReconnect.BackColor = Color.Transparent;
            _chkPhoneReconnect.Checked = Prefs.PhoneAudioReconnectOnce;
            _chkPhoneReconnect.CheckedChanged += delegate
            {
                if (_syncingToggles) return;
                Prefs.PhoneAudioReconnectOnce = _chkPhoneReconnect.Checked;
                Prefs.Save();
                Prefs.Log("手机音频首次连接后自动断开重连 = " + (Prefs.PhoneAudioReconnectOnce ? "开" : "关"));
                _engine.RefreshPhoneAudio();
                UpdateLabels();
            };
            B(_chkPhoneReconnect, 18, 156, 452, 22);
            card4.Controls.Add(_chkPhoneReconnect);
            _syncingToggles = false;

            Label lPhone = Body("手机设备", 9f, TextSub);
            B(lPhone, 18, 93, 58, 20);
            card4.Controls.Add(lPhone);

            _cmbPhone = new ComboBox();
            _cmbPhone.DropDownStyle = ComboBoxStyle.DropDownList;
            _cmbPhone.Font = F(9f);
            _cmbPhone.FlatStyle = FlatStyle.System;
            _cmbPhone.SelectedIndexChanged += delegate
            {
                if (_syncingPhone) return;
                PhoneDevice pd = _cmbPhone.SelectedItem as PhoneDevice;
                if (pd == null || pd.Id.Length == 0) return;
                if (Prefs.PhoneAudioDeviceId == pd.Id && Prefs.PhoneAudioDeviceName == pd.Name) return;
                Prefs.PhoneAudioDeviceId = pd.Id;
                Prefs.PhoneAudioDeviceName = pd.Name;
                Prefs.Save();
                Prefs.Log("手机音频设备 = " + pd.Name);
                _engine.RefreshPhoneAudio();
                UpdateLabels();
            };
            B(_cmbPhone, 78, 88, 306, 26);
            card4.Controls.Add(_cmbPhone);

            _hookPhone = new ComboHook(this, _cmbPhone);
            _hookPhone.AssignHandle(_cmbPhone.Handle);

            _btnPhoneRefresh = new PillButton(false);
            _btnPhoneRefresh.Text = "刷新";
            B(_btnPhoneRefresh, 392, 86, 80, 30);
            _btnPhoneRefresh.Click += delegate { LoadPhoneDevices(true); };
            card4.Controls.Add(_btnPhoneRefresh);

            Label phoneHint = Body("需先在系统设置里把手机和电脑蓝牙配对", 8.5f, TextMuted);
            B(phoneHint, 18, 126, 330, 20);
            card4.Controls.Add(phoneHint);

            _btnPhoneConnect = new PillButton(false);
            _btnPhoneConnect.Text = "立即连接";
            B(_btnPhoneConnect, 366, 122, 104, 30);
            _btnPhoneConnect.Click += delegate
            {
                if (_engine.Phone.Status == PhoneAudio.StConnected || _engine.Phone.Status == PhoneAudio.StConnecting)
                    _engine.RequestPhoneDisconnect();
                else
                    _engine.RequestPhoneConnect();
                UpdateLabels();
            };
            card4.Controls.Add(_btnPhoneConnect);

            // ---------- 按钮 ----------
            _btnSave = new PillButton(true);
            _btnSave.Text = "保存并应用";
            B(_btnSave, 16, 850, 126, 38);
            _btnSave.Click += delegate { SaveSettings(); };
            Controls.Add(_btnSave);

            _btnTest = new PillButton(false);
            _btnTest.Text = "立即切到所选设备";
            B(_btnTest, 150, 850, 158, 38);
            _btnTest.Click += delegate
            {
                Endpoint ep = _cmbOffline.SelectedItem as Endpoint;
                if (ep == null) { MessageBox.Show(this, "请先选择目标扬声器", "提示"); return; }
                _engine.SwitchTo(ep.Id, "手动测试");
                UpdateLabels();
            };
            Controls.Add(_btnTest);

            _btnCopyLog = new PillButton(false);
            _btnCopyLog.Text = "复制日志";
            B(_btnCopyLog, 316, 850, 86, 38);
            _btnCopyLog.Click += delegate
            {
                try
                {
                    if (_txtLog.TextLength > 0) Clipboard.SetText(_txtLog.Text);
                    Prefs.Log("日志已复制到剪贴板");
                }
                catch (Exception ex) { Prefs.Log("复制日志失败: " + ex.Message); }
            };
            Controls.Add(_btnCopyLog);

            _btnLogDir = new PillButton(false);
            _btnLogDir.Text = "打开数据目录";
            B(_btnLogDir, 410, 850, 94, 38);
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
            B(_txtLog, 16, 898, 488, 90);
            Controls.Add(_txtLog);

            _engine.OnLog += OnEngineLog;
            _engine.OnState += OnEngineState;
            _engine.OnSwitched += OnEngineSwitched;

            LoadEndpoints(false);
            LoadPhoneDevices(false);
            UpdateLabels();
            LoadRecentLog();
            CommitIfEmpty();

            // ---------- 双版本冲突提示（盖在「运行状态」卡片上，只有真冲突时才显示） ----------
            _cardConflict = new CardPanel();
            _cardConflict.FillColor = Color.FromArgb(0xFD, 0xEC, 0xEA);
            _cardConflict.BorderColor = Color.FromArgb(0xE8, 0xA0, 0x97);
            B(_cardConflict, 16, 16, 488, 128);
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

            _micMon = new MicLevelMonitor();
            _micTimer = new System.Windows.Forms.Timer();
            _micTimer.Interval = 50;
            _micTimer.Tick += delegate { MicTimerTick(); };
        }

        protected override void OnShown(EventArgs e)
        {
            base.OnShown(e);
            // 首次显示后强制整窗重绘一次，避免残留未绘制的像素（看起来像怪色块）
            Invalidate(true);
            Update();
            // 控件真正显示后才能可靠滚动，这里再滚一次到底部
            ScrollLogToEnd();
            RefreshMicCard();
            if (_micTimer != null) _micTimer.Start();
        }

        protected override void OnVisibleChanged(EventArgs e)
        {
            base.OnVisibleChanged(e);
            if (IsDisposed) return;
            if (Visible && WindowState != FormWindowState.Minimized)
            {
                if (_micTimer != null && IsHandleCreated) _micTimer.Start();
                RefreshMicCard();
            }
            else
            {
                if (_micTimer != null) _micTimer.Stop();
                StopMicMonitor();
            }
        }

        protected override void OnResize(EventArgs e)
        {
            base.OnResize(e);
            if (IsDisposed) return;
            if (WindowState == FormWindowState.Minimized)
            {
                if (_micTimer != null) _micTimer.Stop();
                StopMicMonitor();
            }
            else if (Visible && IsHandleCreated)
            {
                if (_micTimer != null && !_micTimer.Enabled) _micTimer.Start();
                RefreshMicCard();
            }
        }

        protected override void OnFormClosed(FormClosedEventArgs e)
        {
            // 先退订，否则每次打开界面都会多挂一份事件
            try
            {
                CloseDrop();
                if (_guardTimer != null) { _guardTimer.Stop(); _guardTimer.Dispose(); _guardTimer = null; }
                if (_micTimer != null) { _micTimer.Stop(); _micTimer.Dispose(); _micTimer = null; }
                if (_micMon != null) { _micMon.Dispose(); _micMon = null; }
                _engine.OnLog -= OnEngineLog;
                _engine.OnState -= OnEngineState;
                _engine.OnSwitched -= OnEngineSwitched;
            }
            catch { }
            base.OnFormClosed(e);
            // 关闭后把界面占的内存还回去，下次点托盘再重建
            Mem.Trim();
        }

        // ---------- 自绘下拉弹窗 ----------
        internal SmoothDropPopup Drop { get { return _drop; } }

        internal void OpenDropFor(ComboBox combo)
        {
            if (_drop != null)
            {
                ComboBox old = _drop.Combo;
                CloseDrop();
                if (old == combo) return;   // 再点一次同一个 = 收起
            }
            int n = combo.Items.Count;
            if (n <= 0) return;
            string[] items = new string[n];
            for (int i = 0; i < n; i++)
            {
                Endpoint ep = combo.Items[i] as Endpoint;
                object o = combo.Items[i];
                items[i] = (ep != null) ? ep.Name : (o == null ? "" : o.ToString());
            }
            SmoothDropPopup popup = new SmoothDropPopup(combo, items, combo.SelectedIndex);
            popup.ClosedCallback = delegate { OnDropClosed(popup); };
            _drop = popup;
            popup.Show(this);
        }

        internal void CloseDrop()
        {
            SmoothDropPopup d = _drop;
            _drop = null;
            if (d != null) d.CloseDrop();
        }

        private void OnDropClosed(SmoothDropPopup d)
        {
            if (_drop == d) _drop = null;
        }

        protected override void OnDeactivate(EventArgs e)
        {
            CloseDrop();
            base.OnDeactivate(e);
        }

        protected override void WndProc(ref Message m)
        {
            // 跨显示器 DPI 变化：重算缩放比例、重排所有控件，并跟到新显示器的推荐位置
            if (m.Msg == 0x02E0)
            {
                int nd = (int)((long)m.WParam >> 16);
                if (nd > 0)
                {
                    CloseDrop();
                    Dpi.Scale = nd / 96f;
                    if (Dpi.Scale < 1f) Dpi.Scale = 1f;
                    ApplyDpiLayout();
                    try
                    {
                        RECT rc = (RECT)Marshal.PtrToStructure(m.LParam, typeof(RECT));
                        Location = new Point(rc.Left, rc.Top);
                    }
                    catch { }
                }
                m.Result = IntPtr.Zero;
                return;
            }
            // 焦点万一不在 ComboBox 上（滚轮消息跟着焦点走），这里兜底转发给下拉弹窗
            if (m.Msg == 0x020A && _drop != null)
            {
                _drop.WheelDelta((short)((long)m.WParam >> 16));
                return;
            }
            base.WndProc(ref m);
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
            if (_engine.ReceiverOnline == true)
            {
                _lblReceiver.Text = "接收器：已连接";
                _lblReceiver.ForeColor = Color.FromArgb(0x10, 0x98, 0x6A);
            }
            else if (_engine.ReceiverOnline == false)
            {
                _lblReceiver.Text = "接收器：未检测到";
                _lblReceiver.ForeColor = Color.FromArgb(0xC9, 0x7A, 0x16);
            }
            else
            {
                _lblReceiver.Text = "接收器：检测中…";
                _lblReceiver.ForeColor = TextMuted;
            }
            _lblCurrent.Text = "当前默认播放：" + Audio.NameOf(Audio.GetDefaultId());
            _lblMonitor.Text = Prefs.PauseMonitor ? "监控：已暂停"
                : ("监控：运行中 · 每 " + Prefs.PollMs + " ms 检测一次");
            _lblTarget.Text = "监控目标：" + TargetText();
            UpdateBatteryLabel();
            UpdatePhoneLabel();
            RefreshMicCard();
        }

        // ---------- 耳机麦克风卡片 ----------
        private void StopMicMonitor()
        {
            try { if (_micMon != null && _micMon.IsRunning) _micMon.Stop(); } catch { }
            _micSmooth = 0f;
            if (_micLevel != null) _micLevel.SetLevel(0f, false);
            if (_lblMicLevelPct != null) _lblMicLevelPct.Text = "—";
        }

        private void RefreshMicCard()
        {
            if (IsDisposed || _lblMicStatus == null) return;
            string cur = Audio.GetDefaultCaptureId();
            bool ok = Audio.IsHeadsetMic(cur);
            string prevId = _micId;
            bool wasOk = _micTargetOk;
            _micId = cur;
            _micTargetOk = ok;

            if (ok)
            {
                bool muted = false;
                if (Audio.GetMicMute(cur, out muted) == 0) _micMuted = muted;
                if (!_micVol.Dragging)
                {
                    int vol;
                    if (Audio.GetMicVolumePercent(cur, out vol) == 0) _micVol.SetValueSilent(vol);
                }
            }
            else
            {
                _micMuted = false;
            }

            if (!ok || cur != prevId || ok != wasOk)
            {
                try { if (_micMon != null && _micMon.IsRunning) _micMon.Stop(); } catch { }
                _micSmooth = 0f;
                _micMonFailed = false;
                _micNextOpenTry = 0;
                _micLogOpenOk = false;
                _micLogOpenFail = false;
            }

            Color green = Color.FromArgb(0x10, 0x98, 0x6A);
            Color orange = Color.FromArgb(0xC9, 0x7A, 0x16);
            if (ok)
            {
                _lblMicStatus.Text = "当前：" + Audio.NameOfCapture(cur);
                _lblMicStatus.ForeColor = green;
            }
            else if (string.IsNullOrEmpty(cur))
            {
                _lblMicStatus.Text = "未找到默认麦克风";
                _lblMicStatus.ForeColor = TextMuted;
            }
            else
            {
                _lblMicStatus.Text = "当前默认不是耳机麦克风：" + Audio.NameOfCapture(cur);
                _lblMicStatus.ForeColor = orange;
            }

            _micLevel.Enabled = ok;
            _micVol.Enabled = ok;
            _btnMicMute.Enabled = ok;
            _btnMicMute.Text = _micMuted ? "取消静音" : "静音";
            _btnMicMute.Alert = ok && _micMuted;
            _lblMicVolPct.Text = ok ? (_micVol.Value + "%") : "—";
            if (!ok)
            {
                _micLevel.SetLevel(0f, false);
                _lblMicLevelPct.Text = "—";
            }

            if (ok && Visible && WindowState != FormWindowState.Minimized && _micTimer != null && !_micTimer.Enabled)
                _micTimer.Start();
        }

        private void MicTimerTick()
        {
            if (IsDisposed || !Visible || WindowState == FormWindowState.Minimized) return;
            _micTick++;
            if (_micTick % 6 == 0) RefreshMicCard();
            if (!_micTargetOk)
            {
                _micSmooth = 0f;
                if (_micLevel != null) _micLevel.SetLevel(0f, false);
                if (_lblMicLevelPct != null) _lblMicLevelPct.Text = "—";
                return;
            }
            if (_micMon == null) return;
            if (!_micMon.IsRunning)
            {
                int now = Environment.TickCount;
                if (!_micMonFailed || unchecked(now - _micNextOpenTry) >= 0)
                {
                    if (_micMon.Start())
                    {
                        _micMonFailed = false;
                        if (!_micLogOpenOk) { _micLogOpenOk = true; Prefs.Log("[麦克风] 实时电平采集已启动"); }
                    }
                    else
                    {
                        _micMonFailed = true;
                        _micNextOpenTry = unchecked(now + 3000);
                        if (!_micLogOpenFail) { _micLogOpenFail = true; Prefs.Log("[麦克风] 实时电平采集启动失败（waveIn=" + _micMon.LastError + "），3 秒后重试"); }
                    }
                }
            }
            if (_micMon.IsRunning)
            {
                float norm;
                bool got = _micMon.Poll(out norm);
                if (got)
                {
                    if (!_micMuted)
                    {
                        if (norm > _micSmooth) _micSmooth += (norm - _micSmooth) * 0.55f;
                        else _micSmooth += (norm - _micSmooth) * 0.18f;
                        if (_micSmooth < 0.001f) _micSmooth = 0f;
                    }
                    else _micSmooth *= 0.5f;
                }
                float disp = _micMuted ? 0f : _micSmooth;
                if (_micLevel != null) _micLevel.SetLevel(disp, true);
                if (_lblMicLevelPct != null) _lblMicLevelPct.Text = ((int)Math.Round(disp * 100f)) + "%";
            }
            else
            {
                if (_micLevel != null) _micLevel.SetLevel(0f, false);
                if (_lblMicLevelPct != null) _lblMicLevelPct.Text = "—";
            }
        }

        private void UpdatePhoneLabel()
        {
            if (_lblPhoneStatus == null) return;
            int st = _engine.Phone.Status;
            string detail = _engine.Phone.Detail ?? "";
            string dev = _engine.Phone.DeviceName ?? "";
            Color green = Color.FromArgb(0x10, 0x98, 0x6A);
            Color red = Color.FromArgb(0xD6, 0x58, 0x58);
            Color orange = Color.FromArgb(0xC9, 0x7A, 0x16);
            Color teal = Color.FromArgb(0x2E, 0x94, 0x8C);
            Color col = TextMuted;
            string txt;
            if (!WinRtPhone.Supported())
            {
                txt = "手机音频：当前系统不支持（需 Windows 10 2004 及以上）";
                col = TextMuted;
            }
            else if (st == PhoneAudio.StConnected)
            {
                txt = "手机音频：已连接" + (dev.Length > 0 ? " · " + dev : "");
                if (detail.Length > 0 && (detail.IndexOf("保留") >= 0 || detail.IndexOf("重连") >= 0)) txt += "（" + detail + "）";
                col = green;
            }
            else if (st == PhoneAudio.StConnecting)
            {
                if (detail.IndexOf("自动重连") >= 0) txt = "手机音频：" + detail;
                else txt = "手机音频：正在连接" + (dev.Length > 0 ? " · " + dev : "") + "…";
                col = teal;
            }
            else if (st == PhoneAudio.StError)
            {
                txt = "手机音频：" + (detail.Length > 0 ? detail : "连接失败");
                col = red;
            }
            else if (st == PhoneAudio.StPaused)
            {
                txt = "手机音频：监控已暂停";
                col = TextMuted;
            }
            else if (st == PhoneAudio.StUnsupported)
            {
                txt = "手机音频：" + (detail.Length > 0 ? detail : "当前系统不支持");
                col = TextMuted;
            }
            else
            {
                if (detail.Length > 0)
                {
                    txt = "手机音频：" + detail;
                    if (detail.IndexOf("未选择") >= 0 || detail.IndexOf("未启用") >= 0 || detail.IndexOf("等待手机蓝牙") >= 0) col = orange;
                }
                else txt = "手机音频：未启用";
                col = TextMuted;
            }
            _lblPhoneStatus.Text = txt;
            _lblPhoneStatus.ForeColor = col;

            if (_btnPhoneConnect != null)
            {
                bool connected = st == PhoneAudio.StConnected || st == PhoneAudio.StConnecting;
                _btnPhoneConnect.Text = connected ? "立即断开" : "立即连接";
                PhoneDevice pd = _cmbPhone == null ? null : _cmbPhone.SelectedItem as PhoneDevice;
                bool hasDev = pd != null && pd.Id.Length > 0;
                bool online = _engine.Online == true && !Prefs.PauseMonitor;
                _btnPhoneConnect.Enabled = WinRtPhone.Supported() && hasDev && (connected || online);
            }
        }

        private void LoadPhoneDevices(bool notify)
        {
            if (!WinRtPhone.Supported())
            {
                ApplyPhoneDevices(new List<PhoneDevice>(), "当前系统不支持", notify);
                return;
            }
            if (_btnPhoneRefresh != null) { _btnPhoneRefresh.Enabled = false; _btnPhoneRefresh.Text = "查找中"; }
            ThreadPool.QueueUserWorkItem(delegate
            {
                string err;
                List<PhoneDevice> devs = WinRtPhone.ListDevices(out err);
                try
                {
                    if (!IsDisposed && IsHandleCreated)
                        BeginInvoke(new Action(delegate { ApplyPhoneDevices(devs, err, notify); }));
                }
                catch { }
            });
        }

        private void ApplyPhoneDevices(List<PhoneDevice> devs, string err, bool notify)
        {
            if (IsDisposed) return;
            if (_btnPhoneRefresh != null) { _btnPhoneRefresh.Enabled = true; _btnPhoneRefresh.Text = "刷新"; }
            if (devs == null) devs = new List<PhoneDevice>();
            _phoneDevs = devs;

            string savedId = Prefs.PhoneAudioDeviceId ?? "";
            if (_cmbPhone.SelectedItem is PhoneDevice)
            {
                PhoneDevice cur = (PhoneDevice)_cmbPhone.SelectedItem;
                if (cur.Id.Length > 0 && cur.Name.IndexOf("不可用") < 0) savedId = cur.Id;
            }

            _syncingPhone = true;
            _cmbPhone.Items.Clear();
            int sel = -1;
            foreach (PhoneDevice d in devs)
            {
                _cmbPhone.Items.Add(d);
                if (d.Id == savedId) sel = _cmbPhone.Items.Count - 1;
            }
            if (devs.Count > 0)
            {
                _cmbPhone.Enabled = true;
                if (sel < 0 && savedId.Length > 0)
                {
                    // 之前选过的手机当前没搜索到：保留在列表里提示，不擅自换设备
                    string nm = string.IsNullOrEmpty(Prefs.PhoneAudioDeviceName) ? "上次选择的手机" : Prefs.PhoneAudioDeviceName;
                    _cmbPhone.Items.Add(new PhoneDevice { Id = savedId, Name = nm + "（当前不可用）" });
                    sel = _cmbPhone.Items.Count - 1;
                }
                if (sel < 0) sel = 0;
                _cmbPhone.SelectedIndex = sel;
            }
            else
            {
                string ph = string.IsNullOrEmpty(err) ? "未找到已配对手机" : ("查找失败：" + err);
                if (savedId.Length > 0)
                {
                    string nm = string.IsNullOrEmpty(Prefs.PhoneAudioDeviceName) ? "上次选择的手机" : Prefs.PhoneAudioDeviceName;
                    _cmbPhone.Items.Add(new PhoneDevice { Id = savedId, Name = nm + "（不可用）" });
                    _cmbPhone.SelectedIndex = 0;
                }
                else
                {
                    _cmbPhone.Items.Add(new PhoneDevice { Id = "", Name = ph });
                    _cmbPhone.SelectedIndex = 0;
                }
                _cmbPhone.Enabled = false;
            }
            _syncingPhone = false;

            PhoneDevice chosen = _cmbPhone.SelectedItem as PhoneDevice;
            if (chosen != null && chosen.Id.Length > 0 && chosen.Name.IndexOf("不可用") < 0
                && (chosen.Id != Prefs.PhoneAudioDeviceId || chosen.Name != Prefs.PhoneAudioDeviceName))
            {
                Prefs.PhoneAudioDeviceId = chosen.Id;
                Prefs.PhoneAudioDeviceName = chosen.Name;
                Prefs.Save();
                if (notify) Prefs.Log("选择手机音频设备：" + chosen.Name);
            }
            _engine.RefreshPhoneAudio();
            if (notify)
            {
                if (devs.Count > 0) Prefs.Log("已找到 " + devs.Count + " 台已配对手机");
                else Prefs.Log("未找到已配对手机" + (string.IsNullOrEmpty(err) ? "" : "：" + err));
            }
            UpdateLabels();
        }

        private void UpdateBatteryLabel()
        {
            if (_lblBattery == null || _lblBatteryUpdated == null) return;
            string txt;
            Color col = TextMuted;
            if (Prefs.PauseMonitor) txt = "电量：--（监控已暂停）";
            else if (_engine.ReceiverOnline == false) txt = "电量：--（接收器未连接）";
            else if (_engine.ReceiverOnline == null) txt = "电量：检测中…";
            else if (_engine.Online == false) txt = "电量：--（耳机未连接）";
            else if (_engine.Online == null) txt = "电量：检测中…";
            else if (_engine.BatteryQuerying) txt = "电量：获取中…";
            else if (_engine.BatteryError == Engine.BattErrUnsupported) txt = "电量：--（接收器不支持）";
            else if (_engine.BatteryStatus == 26) txt = "电量：休眠";
            else if (_engine.BatteryPercent >= 0)
            {
                int pct = _engine.BatteryPercent;
                int st = _engine.BatteryStatus;
                string sn = Engine.BatteryStatusName(st);
                txt = "电量：" + pct + "%" + (sn.Length > 0 ? " · " + sn : "");
                if (st == 3 || st == 4) col = Color.FromArgb(0x2E, 0x94, 0x8C);
                else if (pct <= 20) col = Color.FromArgb(0xD6, 0x58, 0x58);
                else if (pct <= 40) col = Color.FromArgb(0xC9, 0x7A, 0x16);
                else col = Color.FromArgb(0x10, 0x98, 0x6A);
                if (_engine.BatteryError == Engine.BattErrNoReply)
                {
                    txt += "（无应答）";
                    col = TextMuted;
                }
            }
            else if (_engine.BatteryError == Engine.BattErrNoReply) txt = "电量：--（无应答）";
            else txt = "电量：--";

            DateTime ut = _engine.BatteryUpdatedAt;
            bool stale = false;
            if (ut != DateTime.MinValue && Prefs.BatteryPollMin > 0 && _engine.BatteryPercent >= 0)
            {
                int staleMin = Math.Max(Prefs.BatteryPollMin * 2, 30);
                if ((DateTime.Now - ut).TotalMinutes > staleMin) stale = true;
            }
            if (stale) col = TextMuted;
            _lblBattery.Text = txt;
            _lblBattery.ForeColor = col;

            if (_engine.BatteryQuerying) _lblBatteryUpdated.Text = "获取中…";
            else if (ut == DateTime.MinValue) _lblBatteryUpdated.Text = "尚未获取";
            else _lblBatteryUpdated.Text = (stale ? "上次 " : "更新 ") + ut.ToString("HH:mm:ss");
            _lblBatteryUpdated.ForeColor = TextMuted;
        }

        public void SyncBatteryToggles()
        {
            if (_chkTrayBattery == null || _chkLowBattery == null) return;
            _syncingToggles = true;
            try
            {
                _chkTrayBattery.Checked = Prefs.ShowBatteryTray;
                _chkLowBattery.Checked = Prefs.LowBatteryNotify;
            }
            finally { _syncingToggles = false; }
        }

        // 监控目标：手动指定的重连端点优先，否则显示自动识别到的 MCHOSE 耳机端点
        private static string TargetText()
        {
            if (!string.IsNullOrEmpty(Prefs.OnlineId))
            {
                string n = Audio.NameOf(Prefs.OnlineId);
                if (n != "(无)" && !string.IsNullOrEmpty(n)) return n;
            }
            string h = Audio.FindHeadsetId();
            if (!string.IsNullOrEmpty(h)) return Audio.NameOf(h);
            return "自动识别（未找到耳机端点）";
        }

        // ---------- 跨显示器 DPI 变化 ----------
        [StructLayout(LayoutKind.Sequential)]
        private struct RECT { public int Left, Top, Right, Bottom; }

        private void ApplyDpiLayout()
        {
            ApplyDpiTo(this);
            ClientSize = new Size(Dpi.S(520), Dpi.S(1004));
            Invalidate(true);
        }

        private static void ApplyDpiTo(Control parent)
        {
            foreach (Control c in parent.Controls)
            {
                int[] r = c.Tag as int[];
                if (r != null && r.Length == 4) c.SetBounds(Dpi.S(r[0]), Dpi.S(r[1]), Dpi.S(r[2]), Dpi.S(r[3]));
                if (c.Controls.Count > 0) ApplyDpiTo(c);
            }
        }

        private void LoadEndpoints(bool notify)
        {
            CloseDrop();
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
            Prefs.Log("首次运行，已自动设置「兜底输出设备」=" + off.Name);
        }

        private void SaveSettings()
        {
            Endpoint off = _cmbOffline.SelectedItem as Endpoint;
            Endpoint on = _cmbOnline.SelectedItem as Endpoint;
            if (off == null) { MessageBox.Show(this, "请选择兜底输出设备", "提示"); return; }

            Prefs.OfflineId = off.Id;
            Prefs.OfflineName = off.Name;
            Prefs.OnlineId = (on == null) ? "" : on.Id;
            _numPoll.CommitEdit();
            Prefs.PollMs = _numPoll.Value;
            _numBattery.CommitEdit();
            Prefs.BatteryPollMin = Math.Max(0, Math.Min(1440, _numBattery.Value));
            Prefs.ShowBatteryTray = _chkTrayBattery.Checked;
            Prefs.LowBatteryNotify = _chkLowBattery.Checked;
            Prefs.PauseMonitor = _chkPause.Checked;
            Prefs.PhoneAudioAuto = _chkPhoneAuto.Checked;
            Prefs.PhoneAudioDisconnectOffline = _chkPhoneOffline.Checked;
            Prefs.PhoneAudioReconnectOnce = _chkPhoneReconnect.Checked;
            Prefs.MicAutoSwitch = _chkMicAuto.Checked;
            if (_chkAutoUpdate != null) Prefs.AutoUpdateCheck = _chkAutoUpdate.Checked;
            PhoneDevice psel = _cmbPhone.SelectedItem as PhoneDevice;
            if (psel != null && psel.Id.Length > 0 && psel.Name.IndexOf("不可用") < 0)
            {
                Prefs.PhoneAudioDeviceId = psel.Id;
                Prefs.PhoneAudioDeviceName = psel.Name;
            }
            Prefs.Save();

            Prefs.Log("设置已保存：兜底→" + off.Name + "；重连→"
                + ((on == null || on.Id == "") ? "自动(MCHOSE)" : on.Name) + "；间隔=" + Prefs.PollMs
                + "ms；电量间隔=" + (Prefs.BatteryPollMin == 0 ? "关闭自动" : Prefs.BatteryPollMin + "分钟")
                + "；麦克风联动=" + (Prefs.MicAutoSwitch ? "开" : "关"));
            _engine.RefreshState();
            _engine.RefreshPhoneAudio();
            _engine.RequestOnlineRecheck();
            UpdateLabels();
            MessageBox.Show(this, "已保存并立即生效。", "MCHOSE 自动切换");
        }
    }
}
