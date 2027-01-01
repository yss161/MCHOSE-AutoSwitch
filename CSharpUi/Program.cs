using System;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows;
using System.Windows.Interop;

namespace MCHoseUi
{
    public static class Program
    {
        private static readonly int ShowMsg = NativeMethods.RegisterWindowMessageW("MCHOSE-AutoSwitch-UI-Show-v1");
        private static Mutex _uiMutex;

        private static class NativeMethods
        {
            [DllImport("user32.dll", CharSet = CharSet.Unicode)]
            public static extern int RegisterWindowMessageW(string lpString);

            [DllImport("user32.dll", CharSet = CharSet.Unicode)]
            public static extern bool PostMessageW(IntPtr hWnd, int msg, IntPtr wp, IntPtr lp);

            [DllImport("user32.dll")]
            public static extern bool SetForegroundWindow(IntPtr hWnd);

            [DllImport("user32.dll")]
            public static extern bool ShowWindow(IntPtr hWnd, int cmd);

            [DllImport("user32.dll")]
            public static extern bool IsIconic(IntPtr hWnd);
        }

        [STAThread]
        public static int Main()
        {
            bool created = false;
            _uiMutex = new Mutex(true, "Local\\MCHOSE-AutoSwitch-UI-v1", out created);
            if (!created)
            {
                // 已有界面窗口在运行：广播唤起消息后退出
                NativeMethods.PostMessageW((IntPtr)0xFFFF, ShowMsg, IntPtr.Zero, IntPtr.Zero);
                return 0;
            }

            try
            {
                Application app = new Application();
                app.ShutdownMode = ShutdownMode.OnMainWindowClose;
                MainWindow mw = new MainWindow();
                Window w = mw.Window;
                w.SourceInitialized += delegate
                {
                    IntPtr h = new WindowInteropHelper(w).Handle;
                    HwndSource src = HwndSource.FromHwnd(h);
                    if (src != null)
                    {
                        src.AddHook(delegate(IntPtr hwnd, int msg, IntPtr wp, IntPtr lp, ref bool handled)
                        {
                            if (msg == ShowMsg)
                            {
                                w.Dispatcher.BeginInvoke(new Action(delegate
                                {
                                    if (NativeMethods.IsIconic(hwnd)) NativeMethods.ShowWindow(hwnd, 9); // SW_RESTORE
                                    w.Show();
                                    w.Activate();
                                    NativeMethods.SetForegroundWindow(hwnd);
                                }));
                                handled = true;
                            }
                            return IntPtr.Zero;
                        });
                    }
                };
                app.MainWindow = w;
                app.Run(w);
                GC.KeepAlive(_uiMutex);
                return 0;
            }
            catch (Exception ex)
            {
                MessageBox.Show("新版界面启动失败：\n" + ex.Message, "MCHOSE 耳机自动切换", MessageBoxButton.OK, MessageBoxImage.Error);
                return 1;
            }
        }
    }
}
