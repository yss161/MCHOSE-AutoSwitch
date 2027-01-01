using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Pipes;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;

namespace MCHoseUi
{
    public static class J
    {
        public static Dictionary<string, object> Sub(Dictionary<string, object> d, string key)
        {
            if (d == null) return null;
            object v;
            if (!d.TryGetValue(key, out v)) return null;
            return v as Dictionary<string, object>;
        }

        public static object[] Arr(Dictionary<string, object> d, string key)
        {
            if (d == null) return new object[0];
            object v;
            if (!d.TryGetValue(key, out v)) return new object[0];
            object[] a = v as object[];
            return a ?? new object[0];
        }

        public static string S(Dictionary<string, object> d, string key, string def)
        {
            if (d == null) return def;
            object v;
            if (!d.TryGetValue(key, out v) || v == null) return def;
            return Convert.ToString(v);
        }

        public static bool B(Dictionary<string, object> d, string key, bool def)
        {
            if (d == null) return def;
            object v;
            if (!d.TryGetValue(key, out v) || v == null) return def;
            if (v is bool) return (bool)v;
            try { return Convert.ToBoolean(v); } catch { return def; }
        }

        public static int I(Dictionary<string, object> d, string key, int def)
        {
            if (d == null) return def;
            object v;
            if (!d.TryGetValue(key, out v) || v == null) return def;
            try { return Convert.ToInt32(v); } catch { return def; }
        }
    }

    public class EngineClient
    {
        private const string PipeName = "MCHOSE-AutoSwitch-UI-v1";
        private const string EngineExeName = "MCHOSE-AutoSwitch-Cpp.exe";

        private class Pending
        {
            public Dictionary<string, object> Req;
            public Action<Dictionary<string, object>> Cb;
        }

        private readonly object _qLock = new object();
        private readonly Queue<Pending> _q = new Queue<Pending>();
        private readonly AutoResetEvent _wake = new AutoResetEvent(false);
        private readonly JavaScriptSerializer _ser = new JavaScriptSerializer();
        private readonly Action<Action> _dispatch;

        private Thread _thread;
        private volatile bool _stop;
        private volatile bool _connected;
        private volatile bool _wantMic;
        private volatile bool _stateNow;
        private bool _micOnSent;
        private int _nextId;
        private long _lastState;
        private long _lastMic;

        private NamedPipeClientStream _pipe;
        private StreamReader _rd;
        private StreamWriter _wr;

        public Action<bool> ConnectionChanged;
        public Action<Dictionary<string, object>> StateReceived;
        public Action<Dictionary<string, object>> MicReceived;
        public Action<Dictionary<string, object>> LogReceived;

        public EngineClient(Action<Action> dispatch)
        {
            _dispatch = dispatch;
        }

        public bool Connected { get { return _connected; } }

        public void Start()
        {
            _stop = false;
            _thread = new Thread(Loop);
            _thread.IsBackground = true;
            _thread.Name = "MCHoseEnginePipe";
            _thread.Start();
        }

        public void Stop()
        {
            _stop = true;
            _wantMic = false;
            _wake.Set();
            Disconnect(true);
        }

        public void SetMicMonitor(bool on)
        {
            _wantMic = on;
            _wake.Set();
        }

        public void RequestState()
        {
            _stateNow = true;
            _wake.Set();
        }

        public void Request(Dictionary<string, object> req, Action<Dictionary<string, object>> cb)
        {
            if (!_connected)
            {
                Dictionary<string, object> err = Error("引擎尚未连接");
                if (cb != null) _dispatch(delegate { cb(err); });
                return;
            }
            Pending p = new Pending();
            p.Req = req;
            p.Cb = cb;
            lock (_qLock) { _q.Enqueue(p); }
            _wake.Set();
        }

        public static Dictionary<string, object> Cmd(string cmd)
        {
            Dictionary<string, object> d = new Dictionary<string, object>();
            d["cmd"] = cmd;
            return d;
        }

        public static Dictionary<string, object> Error(string msg)
        {
            Dictionary<string, object> d = new Dictionary<string, object>();
            d["ok"] = false;
            d["error"] = msg;
            return d;
        }

        private void Loop()
        {
            while (!_stop)
            {
                try
                {
                    if (_pipe == null)
                    {
                        Connect();
                    }

                    if (_wantMic != _micOnSent)
                    {
                        Dictionary<string, object> mm = Cmd("mic_monitor");
                        mm["on"] = _wantMic;
                        Dictionary<string, object> r = SendInternal(mm);
                        _micOnSent = _wantMic;
                    }

                    Pending p = null;
                    lock (_qLock)
                    {
                        if (_q.Count > 0) p = _q.Dequeue();
                    }
                    if (p != null)
                    {
                        Dictionary<string, object> resp = SendInternal(p.Req);
                        if (p.Cb != null)
                        {
                            Action<Dictionary<string, object>> cb = p.Cb;
                            _dispatch(delegate { cb(resp); });
                        }
                        continue;
                    }

                    long now = Environment.TickCount;
                    if (_wantMic && (now - _lastMic) >= 45)
                    {
                        _lastMic = now;
                        Dictionary<string, object> resp = SendInternal(Cmd("mic_state"));
                        _dispatch(delegate
                        {
                            if (MicReceived != null) MicReceived(resp);
                        });
                        continue;
                    }
                    if (_stateNow || (now - _lastState) >= 500)
                    {
                        _stateNow = false;
                        _lastState = now;
                        Dictionary<string, object> resp = SendInternal(Cmd("state"));
                        _dispatch(delegate
                        {
                            if (StateReceived != null) StateReceived(resp);
                        });
                        continue;
                    }
                    _wake.WaitOne(15);
                }
                catch (Exception)
                {
                    Disconnect(false);
                    if (!_stop) Thread.Sleep(420);
                }
            }
        }

        private void Connect()
        {
            NamedPipeClientStream p = new NamedPipeClientStream(".", PipeName, PipeDirection.InOut, PipeOptions.None);
            p.Connect(450);
            _pipe = p;
            _rd = new StreamReader(p, new UTF8Encoding(false), false, 8192, true);
            _wr = new StreamWriter(p, new UTF8Encoding(false), 8192, true);
            _wr.AutoFlush = true;
            _wr.NewLine = "\n";
            _micOnSent = false;
            _lastState = 0;
            _lastMic = 0;
            bool was = _connected;
            _connected = true;
            if (!was)
            {
                _dispatch(delegate
                {
                    if (ConnectionChanged != null) ConnectionChanged(true);
                });
            }
        }

        private void Disconnect(bool silent)
        {
            bool was = _connected;
            _connected = false;
            _micOnSent = false;
            try { if (_rd != null) _rd.Dispose(); } catch { }
            try { if (_wr != null) _wr.Dispose(); } catch { }
            try { if (_pipe != null) _pipe.Dispose(); } catch { }
            _rd = null;
            _wr = null;
            _pipe = null;

            List<Pending> fail = new List<Pending>();
            lock (_qLock)
            {
                while (_q.Count > 0) fail.Add(_q.Dequeue());
            }
            for (int i = 0; i < fail.Count; i++)
            {
                if (fail[i].Cb != null)
                {
                    Action<Dictionary<string, object>> cb = fail[i].Cb;
                    Dictionary<string, object> err = Error("与引擎的连接已断开");
                    _dispatch(delegate { cb(err); });
                }
            }
            if (was && !silent)
            {
                _dispatch(delegate
                {
                    if (ConnectionChanged != null) ConnectionChanged(false);
                });
            }
        }

        private Dictionary<string, object> SendInternal(Dictionary<string, object> req)
        {
            if (_pipe == null || !_connected) throw new IOException("not connected");
            req["id"] = Interlocked.Increment(ref _nextId);
            string line = _ser.Serialize(req);
            _wr.WriteLine(line);
            string respLine = _rd.ReadLine();
            if (respLine == null) throw new IOException("pipe closed");
            Dictionary<string, object> d = _ser.DeserializeObject(respLine) as Dictionary<string, object>;
            if (d == null) throw new IOException("bad response");
            return d;
        }

        // 供界面启动时调用：若引擎没运行则拉起同目录的引擎 exe（隐藏到托盘）
        public static bool EnsureEngineRunning()
        {
            if (PipeAvailable(180)) return true;
            string dir = AppDomain.CurrentDomain.BaseDirectory;
            string engine = Path.Combine(dir, EngineExeName);
            if (!File.Exists(engine)) return false;
            try
            {
                ProcessStartInfo psi = new ProcessStartInfo(engine);
                psi.WorkingDirectory = dir;
                psi.UseShellExecute = false;
                Process.Start(psi);
            }
            catch { return false; }
            for (int i = 0; i < 22; i++)
            {
                Thread.Sleep(150);
                if (PipeAvailable(140)) return true;
            }
            return false;
        }

        private static bool PipeAvailable(int timeoutMs)
        {
            NamedPipeClientStream p = null;
            try
            {
                p = new NamedPipeClientStream(".", PipeName, PipeDirection.InOut, PipeOptions.None);
                p.Connect(timeoutMs);
                return true;
            }
            catch { return false; }
            finally
            {
                try { if (p != null) p.Dispose(); } catch { }
            }
        }
    }
}
