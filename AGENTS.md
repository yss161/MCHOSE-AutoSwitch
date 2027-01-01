# AGENTS.md —— 给接手这个项目的 AI Agent

> 你大概率是被用户丢了一个压缩包，然后说「我这个耳机也想实现断连自动切扬声器」。
> 这份文件就是接手说明。**先读完，再动手。** 里面每一条「不要试」都是踩过的坑。

---

## 0. 一句话说明这个项目

一个 Windows 托盘小工具：**2.4G 无线耳机断电（关机 / 没电 / 走远）时，自动把系统默认播放设备切回原扬声器；耳机重新开机后，自动切回耳机。v1.2.0 起还会记住连接前的默认扬声器/麦克风，并在连上时自动切到 2.4G 耳机麦克风（静音则解除一次）、断开或退出时恢复。v1.3.0 起加入耳机麦克风实时电平/音量/静音卡片、一键导出脱敏诊断包、带 SHA-256 校验与失败回滚的应用内自动更新。v1.4.0 起手机蓝牙音频可「首次连接后自动断开重连一次（修复首次无声）」，自动连接连续失败 3 次后会等待并检测手机蓝牙连接再自动重连。v1.5.0 起新增独立的新版界面 `MCHOSE-AutoSwitch-UI.exe`（C# WPF，深色/浅色/跟随系统，960×680 横向两栏），与常驻 C++ 引擎通过本地命名管道通信；引擎默认拉起新界面，旧自绘界面保留为 `--classic-ui` 回退，托盘仍由引擎管理。v1.5.1 起新版界面顶部加版本号徽标与关键状态语义配色，旧版备用自绘界面也支持深色/浅色主题（`settings.ini` 的 `UiDark` 键）并显示版本号。**

它由这几部分能力组成：

1. **检测耳机在不在线** —— 这部分 Windows 自己做不到，必须靠私有 HID 命令问接收器（核心难点，见第 2 节）
2. **切换默认播放/录音设备** —— 用 `IPolicyConfig::SetDefaultEndpoint` 实现，播放和录音都是通用手段，任何型号都一样
3. **设备记忆与辅助功能** —— 记住连接前的默认播放/麦克风设备并在断开/退出时恢复；手机蓝牙音频（A2DP Sink）、V9 PRO 电量显示、耳机麦克风电平/音量/静音控制、诊断包导出、自动更新

**你接手后要做的事主要是把第 1 部分的探针命令换成你那个型号的。** 第 2 部分不用动；如果新型号的音频端点名称不含 `MCHOSE`，还需要同步调整第 3 节末尾提到的端点名称匹配。

---

## 1. 目录结构

```
CSharp/Program.cs        引擎：HID 探针、音频端点 COM、手机音频 WinRT 反射、麦克风控制、诊断导出、自动更新、配置、托盘、日志、单实例
CSharp/ui.cs             WinForms 主界面（卡片布局、自绘圆角按钮、电平条、音量滑条、日志框）
CSharp/app.manifest      DPI 感知声明（permonitorv2）—— 缺了它 150% 缩放下字体整个发虚
CSharp/app.ico           图标（9 档尺寸）
CSharp/build.bat         本地编译脚本

CSharpUi/Program.cs      新版独立界面入口（WPF Application，单实例互斥量 + 重复启动广播唤出已有窗口）
CSharpUi/EngineClient.cs 命名管道客户端：后台线程顺序请求/响应、state 500ms 轮询、mic_state 45ms 轮询、断线重连、启动时自动拉起同目录引擎
CSharpUi/MainWindow.cs   新版界面逻辑：主题/窗口记忆/控件绑定/IPC 动作/日志/自定义弹窗
CSharpUi/MainWindow.xaml 新版界面布局与全部控件模板（嵌入资源，运行时 XamlReader 加载；不要写事件属性）
CSharpUi/build.bat       新版界面本地编译脚本（输出到仓库根 ..\MCHOSE-AutoSwitch-UI.exe）

Cpp/mchose.cpp           单文件 C++ 版，功能与 C# 版等价（Win32 + WinRT ABI 手写调用），并包含 v1.5.0 命名管道服务与麦克风桥接
Cpp/res.rc               图标资源
Cpp/build.bat            MinGW 编译脚本

.github/workflows/build.yml   双 job 云编译 + 打 tag 自动发 Release + 可选代码签名 + 生成 .sha256
docs/                    界面截图、Logo、自签根证书 codesign-root.cer
```

两版**功能等价**，选一版改就行。选哪版见 README 的「两个版本的区别」。

---

## 2. 为什么必须自己发 HID 命令（重要，别浪费时间）

Windows 上能观察到的所有「耳机状态」信号，对 2.4G 接收器**全部无效**。已验证做不通的路径：

| 方案 | 为什么不行 |
|---|---|
| PnP 设备变化事件 | 耳机断电时接收器一直插着，设备树没有任何变化 |
| 音频端点状态（`IMMDevice::GetState`） | 端点始终是 `DEVICE_STATE_ACTIVE`，耳机断电也不变 |
| 端点属性 / 端口连接状态（`KSPROPERTY_JACK_DESCRIPTION`） | 无线链路，物理插孔状态恒为「已连接」 |
| HID 主动上报（等接收器自己推消息） | 接收器不会主动报告耳机状态，只在收到命令时回显 |
| `HidD_GetFeature` / `HidD_GetInputReport` | 该设备 report id 0~15 全部失败 |
| 现成工具：SoundSwitch / Monitor Audio Switcher / dcAudioPriorityAdjuster / SonicRoute / AudioDeviceCmdlets | 它们监听的是音频端点事件，同样感知不到 |

**唯一可行的路径**：接收器暴露了一个厂商自定义 HID 集合（UsagePage `0xFF90`，输入/输出各 64 字节）。往里写一条命令，如果耳机在线，接收器会**原样回显**；耳机断电后回显立刻停止。

所以判定逻辑就是：

```
每 PollMs 毫秒 → 写探针命令 → 读输入报告
  收到以 55 11 开头的应答 → 在线
  读超时                    → 离线
连续 Debounce 次结果一致才认定状态翻转
```

**这条命令本身不含耳机状态位**（就是纯回显），断电瞬间偶尔能看到 `55 65 00 1A` / `55 65 3C 02` 这类接收器自发报告（目前已确认 `55 65 <电量 0~100> <状态>` 是**电量报告**，状态 `2=使用中 / 3=充电中 / 4=已充满 / 26=休眠`），它比回显中断晚约 0.7 秒，**不能拿它做断连判据**；主程序只在读取 `55 11` 应答时顺带解析它来更新电量。

---

## 3. 适配新型号：改这四处

这四处是全部硬编码点。其余逻辑与型号无关。

| 要改什么 | C# 位置 | C++ 位置 |
|---|---|---|
| ① 接收器 VID 过滤 | `Program.cs` → `Hid.Paths()` 内 `p.ToLower().Contains("vid_291d")` | `mchose.cpp` → `ListHidPaths()` 内 `Contains(lo, L"vid_291d")` |
| ② 探针集合 UsagePage | `Program.cs` → `Engine.OpenProbe()` 内 `Hid.Caps(h).Contains("FF90")` | `mchose.cpp` → `OpenProbe()` 内 `caps.UsagePage == 0xFF90` |
| ③ 探针命令字节 | `Program.cs` → `Hid.ProbeCmd = "55110200"` | `mchose.cpp` → `PROBE_CMD[4] = { 0x55, 0x11, 0x02, 0x00 }` |
| ④ 应答判据 | `Program.cs` → `Loop()` 内 `r.StartsWith("55 11")` | `mchose.cpp` → `ProbeOnce()` 内 `in[0]==0x55 && in[1]==0x11` |

改完这四处，功能就应该能跑。如果跑不起来，问题几乎一定在 ③④ 的抓包结论上，回第 4 节重抓。

**关于电量功能（v1.0.16，仅 V9 PRO 辅助功能）**：电量查询只对路径里带 `PID_385D` 的接收器启用，命令是只读的 `55 65 01`，回复 `55 65 <percent 0~100> <status>`（`2=使用中 / 3=充电中 / 4=已充满 / 26=休眠`）。适配别的型号时，要么把 `batteryOk` 判断改成新型号的 PID 并确认它支持同样命令，要么直接禁用这个辅助功能；**不要给未知型号盲发 `55 65 01`**。电量查询和 `55 11` 探针串行共用同一个 HID 句柄，任何情况下都不能影响断连判定，超时必须压到 300ms 左右。

**关于手机蓝牙音频（v1.1.0，辅助功能，与耳机型号无关）**：两版都直接调用 Windows 10 2004+ 的 `Windows.Media.Audio.AudioPlaybackConnection`（A2DP Sink），把已配对手机的蓝牙音频接到电脑。C# 在 `Program.cs` 的 `WinRtPhone` / `PhoneAudio` 类里通过反射调用 WinRT（避免依赖完整 Windows SDK）；C++ 在 `mchose.cpp` 的手机音频区段里手写 WinRT ABI 结构 + 动态从 `combase.dll` 取 `RoInitialize` / `RoGetActivationFactory` / `WindowsCreateString` 等函数，因为 MinGW 没有 `windows.media.audio.h`。`PhoneAudio` 后台线程（C#）/ `PhoneAudioProc`（C++）是独立状态机，串行处理枚举/连接/断开/重试；`ApplyOnline` 确认耳机就绪后 `PhoneSetHeadsetReady(true)`，`ApplyOffline` 开头 `PhoneSetHeadsetReady(false)`，暂停/退出时 `PhoneSyncConfig()` / `PhoneStop()` 通知线程释放连接。**手机音频线程绝不能阻塞 100ms HID 探针循环，断连判定与切换逻辑不能依赖它。** 新机型适配不需要改手机音频部分（设备由用户在界面选择）。

**关于 v1.5.0 独立新版界面（`CSharpUi/` + C++ 命名管道，与型号无关）**：
- **进程分工**：`MCHOSE-AutoSwitch-Cpp.exe` 仍是唯一常驻引擎和托盘，负责 HID 探针、切换、手机音频、麦克风、电量、诊断包、自动更新；`MCHOSE-AutoSwitch-UI.exe` 是纯界面进程（.NET Framework 4.x WPF，系统自带 `csc.exe` 编译，无需 SDK）。两者放同目录，双击任一个都能工作：界面启动时若 350~450ms 内连不上管道，会 `Process.Start` 同目录的 `MCHOSE-AutoSwitch-Cpp.exe` 并等待（最长约 3.3s）。关闭界面只销毁 UI 进程，引擎继续托盘；托盘菜单/双击由引擎 `OpenMainUI(hwnd)` 拉起界面，找不到 `MCHOSE-AutoSwitch-UI.exe`、`--classic-ui` 或启动失败时回退 `ShowMainWindow(hwnd)` 旧自绘界面。新界面「打开旧版界面（备用）」发 `open_classic` 直接 `ShowMainWindow`。
- **管道与线程模型（重要）**：`IPC_PIPE_NAME = \\.\pipe\MCHOSE-AutoSwitch-UI-v1`，UTF-8 JSON 行协议（每行一个请求/响应，请求含 `id`、`cmd`，响应 `{"ok":true,"id":N,...}` 或 `{"ok":false,"id":N,"error":"..."}`）。`IpcConnThread` 是**单连接串行**服务：在引擎主窗口线程上通过 `WM_APP_IPC` 同步执行 `IpcHandleJob`（发送 `PostMessage` 后 `WaitForSingleObject(job->done)` 阻塞等待），因此所有 IPC 处理函数都在主 UI 线程、与探针共享数据但**不能做阻塞操作**（诊断包/导出这类已经这样用，但不要在 handler 里等待手机音频线程或弹长模态框）。管道断开时 `WM_APP_IPC(wp=1)` 会清 `g_uiPipeConnected` 并 `MicBridgeOff(wnd,true)`。`IpcStateObj` 把 `state` 组织成 version/online/receiver/paused/conflict/uiConnected/defaultName/targetName/battery/phone/settings/endpoints/phoneDevices/mic/logSeq；`save` 只接收扁平字段由引擎做 `PrefsSave` 等全部副作用（配置唯一写入者仍是引擎，界面不直接改 `settings.ini`）。新增界面功能要同时加 C++ handler + `EngineClient`/`MainWindow` 绑定。
- **日志环形缓冲**：`g_logRing` 最多 500 行 + `g_logSeq`；`Log()` 追加；启动时 `LoadRecentLog()` 预填最近日志；`get_log` 返回 `{logSeq,log}`，界面在 `logSeq` 变化时再拉取，日志抽屉默认收起，展开才轮询。
- **麦克风桥接**：新界面可见且未最小化时发 `mic_monitor {"on":true}`，引擎 `g_bridgeMicOn=true` + `SetTimer(g_hWnd,5,50)`（`MicBridgeTick`，约 50ms 读 `waveIn` 更新 `g_micLevel/g_micVol/g_micMuted/g_micName`），界面每 45ms 发 `mic_state` 取数；最小化/关界面发 `on:false` 立即停采。旧自绘界面可见时（`WM_SHOWWINDOW` 里）会关掉桥接 timer5，由旧界面的 timer3 接管；此时 `mic_monitor on:true` 返回错误拒绝，避免两个采集抢 `waveIn`。`MicBridgeOff` 只在桥接开启时 `MicWaveStop`，绝不能停掉旧界面正在用的采集。
- **WPF 运行时 XAML 的坑**：`MainWindow.xaml` 作为嵌入资源加载（`XamlReader.Load`），**不支持事件属性**（`Click=` 等会加载失败），所有事件在 `MainWindow.cs` 的 `WireEvents()` 里挂。`Style`/`Setter` 的 `Template` 不能直接当内容属性写，必须包 `<Setter.Value>...</Setter.Value>`。`ComboBox` 默认模板的 `SelectionBoxItem` 在运行时 XAML 下不可靠地显示 `DisplayMemberPath`，所以界面里 ComboBox 一律只放显示字符串列表（`_offlineItems/_onlineItems/_phoneItems` 与 `ComboBox.ItemsSource` 平行维护，用 `SelectedIndex` 映射 ID，`SelectedComboId/SelectComboById` 是带列表参数的重载）。主题通过替换 `Window.Resources` 里的 `SolidColorBrush`（`DynamicResource` 引用）即时切换，DWM 标题栏暗色用属性 20/19/35/36。`MainWindow.xaml` 是 LF 行尾，编辑时注意别破坏 XAML。
- **界面状态同步**：`state` 500ms 轮询；`_dirty` / `_saving` 时 `ApplySettingsToControls` 不覆盖用户正在改的控件；端点/手机下拉只在签名变化且没有展开重建，避免打断操作；复选框应挂 `Checked`/`Unchecked`（不是只用 `Click`，否则 UIA/程序化 Toggle 不触发脏标记），回调里 `_syncing` 守卫生效；`DoSave` 发 `save` 扁平字段并等响应后清脏标记。`ui.ini` 存 `%APPDATA%\MCHOSE-AutoSwitch-Cpp\ui.ini`（`Theme=system|light|dark`、`LogOpen`、`Width/Height/Left/Top`），默认 960×680，最小 860×600；不要把它和 `settings.ini` 混用。
- **自动更新（v1.5.0 双文件）**：`ParseReleaseJson` 同时解析 `MCHOSE-AutoSwitch-Cpp.exe` 和 `MCHOSE-AutoSwitch-UI.exe` 及各自 `.sha256`；`StartUpdateDownload` 记录 `g_uiPipeConnected` 作为 `restartUi`；下载线程先把两个 exe 都下载并分别 SHA-256 校验通过再写临时目录，任一失败中止整个更新。PowerShell 助手 `StartUpdateHelperAndExit(tempDir,newFile,newFileUi,restartUi)` 等引擎 PID 退出→若带 UI 更新则按进程名结束 `MCHOSE-AutoSwitch-UI`→备份 `.old`→同时替换两个 exe→启动引擎（`restartUi` 时短暂等待后启动界面）；替换/启动异常必须回滚两个 exe 并写 `update-failed.txt`；成功清理备份/临时目录（`finally` 用 `$failed` 守卫，不要靠 `update-failed.txt` 时间戳判断）。旧 Release 缺 UI 资产时只更新引擎。
- **CI**：`.github/workflows/build.yml` 有三个 job（`csharp`、`ui`、`cpp`），`release` 的 `needs` 为三者，Release 资产固定为三个 exe + 各自 `.sha256`；打 `v*` tag 才会发 Release。C# 单文件版 `CSharp/Program.cs` 的 `Version` 同步为 `v1.5.1`（它仍是旧版 UI，非新界面）。
- **v1.5.1 界面改进细节**：
  - 新版 WPF 界面顶部状态行 `VersionBadge/TxtVersion` 读 `state.version`（断开引擎时显示 `—`）；`BaseButton` 模板把背景、`EdgeMode="Aliased"` 边框与内容拆成三层，修复 150% DPI 下按钮右边框视觉缺失；「测试切换」`MinWidth` 提到 92。`OnStateReceived`/`UpdateMicVisual` 对接收器、耳机、电量、默认播放/目标、手机、麦克风按 `Success/Warn/Danger/Info/Muted` 语义着色（`InfoBrush` 已加入两套 Palette）。
  - 旧版 C++ 自绘界面用 `ApplyUiPalette(bool dark)` 动态设置全部颜色全局变量（浅色值同原样，深色对齐 WPF Palette）；`g_uiDark` 初始来自 `g_pref.UiDark`，`WM_CREATE` 调 `ApplyUiPalette`、`SetWindowDarkTitle`（DWM 20/19）、`ApplyEditDarkScrollbar`（uxtheme 序数 135/133 + `SetWindowTheme`，失败忽略）。「启动与运行」卡片右上角 `BTN_THEME` 自绘按钮（`LayoutControls` 中 rect `S(386),S(456),S(486),S(480)`）点击走 `ToggleClassicTheme`：写 `g_pref.UiDark` → `PrefsSave()` → 切主题 → 刷新所有子控件与窗口，并写日志「界面主题 = 深色/浅色」。
  - 旧版关闭态 ComboBox 由 `ComboSubclassProc` 拦截 `WM_PAINT`/`WM_ERASEBKGND` 调 `ComboPaintClosed` 完全自绘（圆角输入框 + 选中文字 + 下拉箭头，聚焦/展开描边用 `C_PRIMARY`），否则原生控件在深色下会画出浅色底。日志框去掉 `WS_EX_CLIENTEDGE`，由 `PaintWindow` 画圆角外框，`WM_CTLCOLORSTATIC` 返回 `UiBrushLog()`；`WM_CTLCOLORBTN` 的动态画刷用 `UiBrushCard()`，不要再用静态 `whiteBrush`。
  - 旧版状态卡片标题旁画版本号胶囊 `rVerPill`（文案 `APP_VERSION`），各状态/电量/手机/麦克风/冲突卡颜色全部走语义变量（`C_SUCCESS/C_WARN/C_DANGER/C_INFO/C_ON_PRIMARY/C_*_DISABLED` 等），不再写死 RGB。

**关于 v1.4.0 手机音频增强**：
- 配置项 `PhoneAudioReconnectOnce`（默认 `0`，界面复选框「首次连接后自动断开重连一次（修复首次无声）」，C++ 控件 ID 2015）：只对**自动连接**首次成功后生效——等待约 900 ms 后主动 `CloseConnection`，再等约 1500 ms 重新 `OpenConnection`，重连成功后不再循环；每个耳机上线周期只做一次（`reconnectDone` 在 `ApplyOffline` / `PhoneSetHeadsetReady(false)` 或耳机状态变化时重置）。手动点「立即连接/立即断开」会清空 stage 并把 `reconnectDone=true`，不触发自动重连；中途关闭该开关（`PhoneSyncConfig` 不递增配置版本、不断开现有连接）会在下一轮循环的 5.1 步取消尚未执行的自动断开。
- 自动连接连续失败 3 次后（非手动发起），不再直接 `exhausted`：进入 `btWait` 状态，每约 800 ms 调用 `PhoneBt.IsConnected(devId)`（C# P/Invoke / C++ 动态 `LoadLibraryW(L"bthprops.cpl")` 的 `BluetoothFindFirstDevice/Next/Close`，只枚举已记住设备，`fIssueInquiry=FALSE`，不主动扫描/连接）。从设备 ID 中 `&0&` 后的 12 位十六进制解析蓝牙地址（`PhoneBt.TryParseAddress` / `PhoneParseHex12At`），与 `BLUETOOTH_DEVICE_INFO.Address` 比对读取 `fConnected`。
  - 失败时手机蓝牙**未连接**（`btNeedDrop=false`）：状态显示「等待手机蓝牙连接…」，检测到 `fConnected` 后自动重试连接。
  - 失败时手机蓝牙**已连接**（`btNeedDrop=true`）：状态显示「连接失败，等待手机蓝牙重新连接…」，必须先检测到它断开再重新连接，之后才自动重试，避免手机没开蓝牙音频时无限循环。
  - 等待期间用户手动「立即连接」会立刻跳出等待并尝试（并令 `reconnectDone=true` 不触发首次自动重连）；「立即断开」、耳机断开/重连、暂停、配置变更都会清空 `btWait/btNeedDrop/reconnectStage`。
  - **该蓝牙检测绝不能放到 UI 或 HID 探针线程**；它仍运行在手机音频后台线程里，调用耗时很小（实测返回 iPhone `fConnected=32`），枚举失败/找不到设备只返回 false，不抛异常、不影响原有连接流程。
- `PhoneSyncConfig` / `PhoneAudio.Configure` 的「核心配置变更才断开」判断不要包含 `reconnectOnce`，否则用户勾选/取消复选框会把正在播放的手机音频断掉。
- C++ `WM_COMMAND` 中 `id == 2015` 点击会翻转 `g_uiPhoneReconnect`、写 `g_pref.PhoneAudioReconnectOnce`、`PrefsSave()`、`PhoneSyncConfig()`、写日志并重绘；诊断包 `settings-redacted.ini` 与 `audio.txt` 汇总行也已包含该项。

**关于设备记忆与麦克风联动（v1.2.0，与型号部分相关）**：默认播放/录音端点身份仍按端点名称匹配。当前识别 MCHOSE 耳机播放端点用名称含 `MCHOSE`（并排除 Hands-Free 优先级由 `FindHeadsetId` 决定），识别 2.4G 耳机麦克风用 `FindHeadsetMicId()` / `IsAnyMchoseCapture()`：名称含 `MCHOSE` 且不含 `HANDS-FREE` / `HANDSFREE` / `免提`。换别的型号时，如果 Windows 里的端点显示名不含 `MCHOSE`，要同步改这几处匹配，否则断连恢复和麦克风联动不会生效（核心的断连切扬声器仍能跑）。录音端点枚举来自注册表 `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Capture`，ID 前缀是 `{0.0.1.00000000}.`（播放是 `{0.0.0.00000000}.`）；默认播放/录音都通过 `IPolicyConfig::SetDefaultEndpoint` 对三个 role 调用（对 Capture 端点同样有效，已实测）；解除静音用 `IAudioEndpointVolume`（IID `5CDF2C82-841E-4546-9722-0CF74078229A`，vtable 前 13 个方法），只在 `GetMute()==TRUE` 时 `SetMute(FALSE)` 一次，已开启不动。适配新机型时不要假设录音端点名字或静音能力一致，但保留「只在线时切、只恢复 MCHOSE 端点、不抢用户手选设备」的策略。

**关于 v1.3.0 新功能（与型号部分相关）**：

- **耳机麦克风卡片**：C# `MicLevelMonitor` / `MicLevelBar` / `VolumeSlider` + `ui.cs` 布局；C++ `MicWaveStart/Stop`（winmm `waveIn` 16 kHz/16 bit/单声道，2×800 采样约 50 ms 回调）、`MicTimerTick`（50 ms timer 3）、`MicDrawCard`、`MicRepaintCard`、`MicRepaintLevel`、`MicSetVolFromX`。只在主窗口可见且未最小化时采集（`WM_SHOWWINDOW`/`WM_SIZE` 启停）；当前默认录音端点不是 MCHOSE 2.4G 麦克风时整卡置灰。电平只重画电平条与百分比文字到独立内存位图再一次 `BitBlt`，卡片其它部分由 WM_PAINT 的整窗内存位图重绘；绝不能直接往窗口 DC 上画（会闪）。音量/静音通过 `IAudioEndpointVolume::SetMasterVolumeLevelScalar` / `SetMute`，手动静音后不要自动解除。换型号时若录音端点名称不含 `MCHOSE`，卡片会一直置灰，需要同步改 `IsHeadsetMic` / `FindHeadsetMicId` 的匹配。
- **诊断包**：C# `Diagnostics.Export`（`Program.cs` 约 2315 行起），C++ `ExportDiagnostics`（`mchose.cpp` 约 4590~4830 行）+ `DiagCopyLogRedacted`。手机设备名称/ID 的脱敏范围**必须**覆盖 `settings-redacted.ini`、`app.log`/`app.log.1`、`audio.txt` 的端点名称和 `Phone.Detail`，否则会泄露手机名；改日志格式或诊断字段时别忘了同步。C++ 另有 `--export-diagnostics` 命令行入口（在单实例检查之前），退出码 0/1。
- **自动更新**：C# 约 `Program.cs` 2650 行起 / 更新逻辑约 2850~3260；C++ `UpdateCheckThread`/`UpdateDownloadThread`/`StartUpdateHelperAndExit`/`StartUpdateDownload`（约 4830~5350）。检查 GitHub latest，按 `vX.Y.Z` 数字比较，先询问再下载；下载当前版本 exe 到 `%TEMP%\MCHOSE-Update-<pid>\` 并校验同名 `.sha256`（SHA-256），失败立即删除并报错；PowerShell 临时助手等待旧进程退出→`.old` 备份→替换→启动新版，失败回滚并写 `%APPDATA%\MCHOSE-AutoSwitch[-Cpp]\update-failed.txt`，下次启动弹窗提示。每日检查开关 `AutoUpdateCheck` 默认开，`LastUpdateCheck` 记录日期，每天最多静默检查一次。发布资产名必须是 `MCHOSE-AutoSwitch.exe` / `MCHOSE-AutoSwitch-Cpp.exe` 及各自 `.sha256`。

---

## 4. 抓包找探针命令的完整步骤

### 4.1 先确认接收器挂在哪个 HID 集合上

设备管理器 → 找到你的接收器（名字通常是 `<耳机型号>` 或 `USB Input Device`）→ 属性 → 详细信息 → 硬件 ID：

```
USB\VID_1B1C&PID_0A0B\...
```

然后列出它的所有 HID 接口，找 UsagePage 是厂商自定义段（通常 `0xFF00`~`0xFFFF`）且 in/out 各 64 字节的那个。用项目自带的 `hidlog.exe` 或者随便写 20 行代码调 `HidD_GetPreparsedData` + `HidP_GetCaps` 就能看到。

**注意**：不要选 UsagePage 是 `0x01`（Generic Desktop）或 `0x0C`（Consumer）的集合，那些是鼠标键盘 / 多媒体键，不会有你要的东西。

### 4.2 用 USBPcap 抓流量

1. 装 USBPcap（会要求重启，因为要挂 USB 类过滤驱动）
2. Wireshark 里选 `USBPcap1/2/3...`，逐个试，直到看到一个周期性出现 64 字节的 `URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER` 输出
3. 静置记录 30 秒，找到**重复出现的固定内容**

### 4.3 判定这条命令是不是探针（关键判据）

必须同时满足：

- ✅ 耳机**开机**时发出去有回包
- ✅ 耳机**断电**后回包立刻消失（1 秒内）
- ✅ 回包内容是命令原样回显（不是固定值）
- ✅ 收发周期稳定，不依赖是否有音频在播放
- ❌ 只在播放声音时才发的命令 —— 不能用
- ❌ 只在按键时发的一次性命令 —— 不能用

拿 MCHOSE V9 PRO 举例：输出 `55 11 02 00` + 60 字节零填充，回包是 `55 11 02 00 ...`，往返 0~2 ms，断电后立即零应答。

### 4.4 验证你找到的命令

改完 ③④ 之后，直接看 `%APPDATA%\<程序名>\app.log`：

```
[2026-12-18 23:30:12.345] [心跳] 判定在线，本次应答=有
[2026-12-18 23:33:45.176] 检测到耳机断开（判定 296 ms，距最后一次应答 190 ms）
```

断电 → 心跳变「无」、日志 300ms 内出现「检测到耳机断开」→ 成功。

---

## 5. 时序参数怎么调

| 参数 | 位置 | 默认 | 作用与调节方向 |
|---|---|---|---|
| `PollMs` | `settings.ini`（界面可改，范围 60~3000） | 100 | 轮询间隔。调小更快但更吃 CPU 和 USB 带宽；60 是实测下限 |
| 首次读超时 | `Loop()` 内 `readTo = (fail > 0) ? 100 : 50` | 50 ms | 正常态读超时。**这是断连延迟的主要来源** |
| 失败后再读超时 | 同上，`fail > 0` 分支 | 100 ms | 已怀疑断连时的复查超时，给多点时间防误判 |
| `Debounce` | `Engine` 字段 | 2 | 连续几次结果一致才翻转状态。调大更稳但更慢 |
| 写命令超时 | `Hid.WriteCmd(..., 120)` | 120 ms | 写命令超时 |
| `BatteryPollMin` | `settings.ini`（界面可改，范围 0~1440） | 15 | 自动查询电量的分钟数；`0` = 关闭自动查询（仍可手动「立即获取」）。只在耳机在线时查 |
| 失败后 sleep | `Loop()` 内 `if (!answered) sleepMs = 0` | 0 | 没应答就立刻复查，不空等一整轮 —— 这是把延迟从 700ms 压到 300ms 的关键 |
| 恢复后 sleep | `sleepMs = 40` | 40 ms | 刚恢复应答时尽快确认连上 |
| 切换后唤醒 | `Sleep(60)` + `PlaySound(NULL, NULL, 0)` | — | 切完默认设备后发一次静音唤醒，让音频栈立刻生效，不加会有 100~200ms 额外延迟 |

**实测基准（MCHOSE V9 PRO）**：断连判定到切换完成 296~370 ms；重连 66 + 4 + 188 ms。

**调优原则**：先保证不误判（抖动导致的假断连比慢 100ms 更烦人），再往快压。压的时候一次只改一个参数，改完拔耳机电源实测。

---

## 6. 配置与数据目录

C# 版 `%APPDATA%\MCHOSE-AutoSwitch\`，C++ 版 `%APPDATA%\MCHOSE-AutoSwitch-Cpp\`（两版独立，互不干扰）。

`settings.ini`：

```ini
[cfg]
OfflineId={0.0.0.00000000}.{...}     ; 耳机断开后切到这个端点
OfflineName=Realtek(R) Audio (扬声器)  ; 仅用于界面显示
OnlineId=                             ; 耳机连上后切到的端点，留空 = 自动识别耳机端点
PollMs=100
PauseMonitor=0
BatteryPollMin=15                  ; 自动查电量的分钟数，0=关闭自动查询
ShowBatteryTray=1                  ; 第二个托盘电量图标
LowBatteryNotify=1                 ; 20% / 10% 低电量气泡
PhoneAudioAuto=0                   ; 耳机连上时自动检测并连接手机蓝牙音频（0=只手动；失败 3 次后等待检测到手机蓝牙连接再自动重试）
PhoneAudioDeviceId=                ; 已选手机的 WinRT 设备 ID（界面选择后自动保存）
PhoneAudioDeviceName=              ; 已选手机显示名
PhoneAudioDisconnectOffline=1      ; 耳机断开时同时断开手机音频
PhoneAudioReconnectOnce=0          ; 自动连接首次成功后约 1 秒断开、约 1.5 秒后重连一次（修复首次无声；默认关；v1.4.0）
SpeakerRestoreId=                  ; 连上耳机前记住的默认扬声器 ID（v1.2.0）
SpeakerRestoreName=                ; 仅用于显示/日志
MicRestoreId=                      ; 连上耳机前记住的默认麦克风 ID（v1.2.0）
MicRestoreName=                    ; 仅用于显示/日志
MicAutoSwitch=1                    ; 耳机连上自动切 2.4G 麦克风并解除静音一次（默认 1）
AutoUpdateCheck=1                  ; 启动时每天检查一次更新（只提示，不自动安装；v1.3.0）
LastUpdateCheck=2027-01-01        ; 上次静默检查更新的日期（v1.3.0）
UiDark=0                           ; 旧版自绘备用界面主题：0=浅色（默认），1=深色（v1.5.1）
```

端点 ID 可以从「声音设置」的注册表看，也可以直接在界面下拉框里选（推荐，不用手写 GUID）。

---

## 7. 构建

### C# 版（不需要装 SDK，用系统自带的编译器）

```powershell
& "$env:SystemRoot\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /platform:anycpu /optimize+ `
  /win32icon:"app.ico" /win32manifest:"app.manifest" `
  /out:"MCHOSE-AutoSwitch.exe" `
  /r:System.dll /r:System.Core.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll /r:System.Runtime.WindowsRuntime.dll `
  /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll `
  Program.cs ui.cs
```

**三个必须注意的点**：

1. **`/win32manifest:app.manifest` 不能省**。只用 P/Invoke 调 `SetProcessDpiAwarenessContext` 而不嵌 manifest，窗口仍会按 100% 布局在 150% 屏幕上被位图拉伸 —— 字体就是糊的。
2. **编译前先杀掉正在运行的进程**，否则文件被占用会编译失败。
3. **`/r:System.Runtime.WindowsRuntime.dll` 不能省**（v1.1.0 起）：手机音频用 `System.WindowsRuntimeSystemExtensions.AsTask<T>` 等待 WinRT 异步枚举，该类型在这个程序集里；本机 `C:\Windows\Microsoft.NET\Framework64\v4.0.30319\` 和 `windows-latest` 都有。**`/r:System.IO.Compression.dll` 和 `/r:System.IO.Compression.FileSystem.dll` 不能省**（v1.3.0 起）：诊断包用 `ZipFile.CreateFromDirectory` 打包。

编译器是 .NET Framework 4.x 的 csc，语法上限约 **C# 5**：不能用字符串插值 `$"..."`、不能用 `?.`、不能用 `nameof`。手机音频的 WinRT 调用全部走反射（`WinRtPhone`），不要直接写 `AudioPlaybackConnection` 类型名——本地没有完整 WinRT 元数据，csc 编不过。

### C++ 版（MinGW-w64 / MSYS2 / w64devkit）

```bat
windres res.rc -O coff -o res.o
g++ mchose.cpp res.o -o MCHOSE-AutoSwitch-Cpp.exe -std=c++17 -O2 -municode -mwindows -static -s ^
  -lgdiplus -lcomctl32 -lshell32 -lsetupapi -lhid -lole32 -loleaut32 -luuid ^
  -luser32 -lgdi32 -ladvapi32 -lwinmm -lpsapi -lwinhttp
```

`-municode` 必需（入口是 `wWinMain`），`-static` 保证不依赖 libgcc/libstdc++ DLL，`-lwinhttp` 是「检查更新」用的 WinHTTP。手机音频不需要新增链接库：WinRT 函数是运行时 `LoadLibraryW(L"combase.dll")` + `GetProcAddress` 取的；v1.4.0 的蓝牙状态检测同样运行时 `LoadLibraryW(L"bthprops.cpl")` 动态取函数。诊断/更新用到的 advapi32（注册表、CryptoAPI SHA-256）、winmm（waveIn 电平）、winhttp 都已在链接项里，v1.4.0 不需要新增库。

### 没有编译器怎么办

推 GitHub，`.github/workflows/build.yml` 已配好双 job（`windows-latest` 自带 csc；`msys2/setup-msys2` 装 MINGW64）。打 `v*` tag 会自动发 Release。v1.3.0 起 CI 在两个 job 的「代码签名」步骤后都会生成 `<exe>.sha256`（小写十六进制 + 两个空格 + 文件名 + 换行），artifact 和 Release 都会同时上传 exe 与 `.sha256`。

### 代码签名

CI 两个 job 在编译后各有一个「代码签名」步骤：读 secrets `SIGN_PFX_BASE64` / `SIGN_PFX_PASSWORD`，解码 `.pfx`，用 Windows Kits 自带的 `signtool.exe`（SHA-256 + DigiCert/Sectigo 时间戳）签名。secrets 没配时该步骤自动跳过。当前证书是自签的（发布者 `CN=yss161`），根证书见 `docs/codesign-root.cer`，本机导入「受信任的根证书颁发机构」后 `Get-AuthenticodeSignature` 显示 Valid。

---

## 8. 调试工具箱

| 需求 | 手段 |
|---|---|
| 看原始 HID 报文 | `hidlog.exe <输出csv> <抓取秒数>` —— **必须先退出主程序**，HID 通道是独占的，不退出打不开 |
| 验证音频切换链路 | `MCHOSE-AutoSwitch.exe --test-switch`：立即切一次默认设备后退出，日志里会打印目标 / 当前 / 返回值 / 是否生效 |
| 验证 COM 接口（仅 C++） | `MCHOSE-AutoSwitch-Cpp.exe --selftest`：把自己设为默认端点再读回确认，打印 `SetDefaultEndpoint(自身) => r0=... r1=... r2=...`，`0x00000000` 是 S_OK |
| 诊断 V9 PRO 电量协议 | 先退出主程序，再运行 `MCHOSE-AutoSwitch.exe --probe-battery` 或 `MCHOSE-AutoSwitch-Cpp.exe --probe-battery`：发一次 `55 65 01`，日志写入原始回复/电量/状态，退出码 0 成功 / 2 未找到或不支持 / 3 无有效回复 |
| 验证手机音频（A2DP Sink） | 主界面「手机蓝牙音频」卡片点「刷新」应枚举到已配对手机；点「立即连接」/勾选自动连接后日志出现 `[手机音频] 开始连接：<手机名>` → `[手机音频] 已连接：<手机名>`；暂停监控或退出时出现断开日志。测试时先退出 `AudioPlaybackConnector64.exe`，避免双方抢同一个手机 A2DP Sink |
| 验证 v1.4.0 手机首次自动重连 | 勾选「首次连接后自动断开重连一次（修复首次无声）」→ 关闭再重新勾选「耳机连上时自动检测并连接手机」（或让耳机重新上线）→ 日志依次出现 `已连接` → `首次连接成功，约 1 秒后自动断开重连一次（修复首次无声）` →（约 1s）`首次连接后自动重连：已断开，约 1.5 秒后重新连接` →（约 1.5s）`开始自动重连手机音频` → `已连接`，之后不再循环；手动点「立即连接」不出现上述三行；`settings.ini` 中 `PhoneAudioReconnectOnce` 随之保存；关闭该复选框后当前播放不断开 |
| 验证 v1.4.0 蓝牙检测等待自动重连 | 选一个有效但当前未连接的设备 ID（或让手机蓝牙关闭）使自动连接连续失败 3 次，日志应出现 `已重试 3 次仍未成功，等待检测到手机蓝牙连接后自动重试`，界面状态「等待手机蓝牙连接…」；保持耳机在线并打开手机蓝牙/让手机重新连接电脑蓝牙后，日志出现 `检测到手机蓝牙已连接，自动连接手机音频` 并重新尝试；若失败时手机蓝牙本来已连接，则状态为「连接失败，等待手机蓝牙重新连接…」，需等手机蓝牙断开再连上才触发；等待期间点「立即连接」立即尝试且不触发首次自动重连 |
| 验证设备记忆与麦克风联动 | 先退出程序，把 Windows 默认扬声器/麦克风切成非耳机设备，再启动程序连上耳机，日志应出现「已记住原扬声器」「[麦克风] 已记住原默认麦克风」→「[麦克风] 切换 -> Mic (MCHOSE V9 PRO)」；把耳机麦克风先静音再连上应出现「[麦克风] 已取消静音」，已开启时出现「[麦克风] 麦克风已处于开启状态」；耳机断开或退出程序后，日志出现「[麦克风] 恢复默认麦克风 -> <原设备>」且默认播放恢复原扬声器；原扬声器被拔掉时应回退到兜底输出设备。也可直接看 `%APPDATA%\MCHOSE-AutoSwitch*\app.log` 里的 `[麦克风]` 行 |
| 验证耳机麦克风卡片（v1.3.0） | 连上耳机并让默认录音成为 2.4G 麦克风，打开主界面卡片的电平条应随机房声音/说话起伏、数字与条一致且不卡顿；点静音按钮应写日志「已手动静音」且按钮变红「取消静音」，再点取消；拖音量滑条/滚轮应显示百分比并立即改变系统耳麦音量；关闭主界面后日志应出现「实时电平采集已停止」，重开恢复；默认录音切到别的麦克风后整卡应置灰且不响应点击 |
| 验证诊断包（v1.3.0） | 点主界面「导出诊断包」或运行 `MCHOSE-AutoSwitch-Cpp.exe --export-diagnostics`，桌面生成 `MCHOSE-Diag-*.zip`，里面应有 `app.log`、`app.log.1`、`settings-redacted.ini`、`system.txt`、`audio.txt`；用文本搜索确认手机名/手机设备 ID 全部是 `<已脱敏>`，且 `audio.txt` 中端点枚举完整 |
| 验证自动更新（v1.3.0） | 手动「检查更新」应请求 GitHub API 并在有新版本时弹窗询问，点「否」不下载；启动后若 `LastUpdateCheck` 不是今天应看到「自动检查更新（每日一次）」日志；Release 资产应同时有 exe 与 `.sha256`，校验值一致 |
| 验证新版 WPF 界面（v1.5.0） | 先退出旧引擎/界面；把 `MCHOSE-AutoSwitch-Cpp.exe` 与 `MCHOSE-AutoSwitch-UI.exe` 放同一目录：①单独启动 UI 应在约 1~3s 自动拉起同目录引擎并显示「已连接引擎」；②启动后默认 960×680 深色（跟随系统），标题栏/控件/下拉列表均深色，所有下拉框显示当前选中项；③主题切浅色/深色/跟随系统即时生效并写入 `%APPDATA%\MCHOSE-AutoSwitch-Cpp\ui.ini`；④开关任意一项出现「有未保存的更改」，点「保存并应用」写 `settings.ini` 并提示成功；⑤「运行日志」展开显示最近 500 行并实时追加，复制日志/打开数据目录/导出诊断包可用且弹出自定义深色/浅色结果对话框；⑥麦克风卡片电平随说话起伏，关/最小化界面后日志出现 `实时电平采集已停止`，恢复可见重新启动；⑦「打开旧版界面（备用）」或引擎加 `--classic-ui` 可回退旧自绘界面；⑧托盘双击/菜单唤出新界面，关闭新界面后引擎与托盘继续运行；⑨重复启动 UI 只唤出已有窗口（进程数仍为 1） |
| 验证 v1.5.0 自动更新双文件 | Release 同时包含三个 exe 与 `.sha256`；`ParseReleaseJson` 能拿到 Cpp 与 UI 的 exe/sha URL；下载校验通过后更新助手同时替换引擎和界面（可以临时用假安装目录 + 真实 exe 文件名模拟 `apply-update.ps1`，验证成功替换、清理临时目录、失败回滚两个 `.old` 并写 `update-failed.txt`）；更新前新界面开着时更新后自动重启界面，没开界面时只重启引擎 |
| 验证 v1.5.0 管道协议 | 用 `NamedPipeClientStream` 连接 `MCHOSE-AutoSwitch-UI-v1` 发 `{"id":1,"cmd":"state"}\n` 应返回完整 state JSON（注意 UI 连接时管道单连接被占用，需先关界面或让界面断开）；`save` 后 `settings.ini` 更新；`mic_monitor on:true` 后 `mic_state` 的 `level` 随输入变化；`check_update` 走 GitHub latest 比较并弹结果框 |
| 验证 v1.5.1 界面改进 | 新版 WPF 界面：顶部状态行显示 `v1.5.1` 版本徽标（连引擎才有值），接收器/电量/默认播放/手机/麦克风按状态变色，150% DPI 下顶部按钮四边边框完整；旧版 `--classic-ui`：点击「启动与运行」卡片右上角「深色模式」按钮，整窗（含标题栏/卡片/复选框/步进器/下拉框/麦克风卡片/日志框与滚动条）立即切深色并写 `settings.ini` 的 `UiDark=1`，重启仍保持；再点「浅色模式」恢复浅色并写 `UiDark=0`；状态卡片标题旁显示版本号胶囊；下拉框点开/选中/关闭正常，日志自动滚底正常 |
| 看运行状态 | `%APPDATA%\<程序名>\app.log`，每约 60 秒一行 `[心跳]` |
| 抓界面截图（自动化） | 先给 PowerShell 宿主调 `SetProcessDpiAwarenessContext(-4)`，再 `PrintWindow(hwnd, hdc, 0)`；`FindWindowW` 传 class 必须用 `[NullString]::Value`（传 `$null` 会变空串匹配不到） |

---

## 9. 已知的坑（省你几个小时）

1. **HID 通道独占**：主程序跑着的时候，`hidlog.exe` 打不开同一个集合。抓包前先退出程序。
2. **只允许发探针命令 `55 11 xx 00` 和电量只读命令 `55 65 01`**：往这个通道写别的操作码很可能把它打死（返回错误 1167），只能拔插接收器恢复。
3. **`55 65` 不是纯心跳，而是电量报告**：格式 `55 65 <percent> <status>`，`percent` 0~100，状态 `2=使用中 / 3=充电中 / 4=已充满 / 26=休眠`；但断电瞬间它比 `55 11` 回显中断晚约 0.7 秒，**只能用来显示电量，不能替代探针判定在线/离线**。读取探针应答时若先收到 `55 65`，解析后要继续等 `55 11`，不能把它当成本轮应答。
4. **改图标后必须清 iconcache**：Windows 按文件路径缓存图标，不认内容变化。要杀 explorer → 删 `%LOCALAPPDATA%\Microsoft\Windows\Explorer\iconcache_*.db` 和 `IconCache.db` → 重启 explorer，否则任务栏/快捷方式还是旧图标。
5. **自绘控件必须清底**：`OnPaint` 第一行 `g.Clear(BackColor)`，否则圆角外侧的像素不画，会透出壁纸形成「奇奇怪怪的色块」。
6. **ComboBox 高度给大会吃掉点击**：Win32 的 ComboBox 高度只影响下拉列表，但给成 200 会把下方控件的点击全挡住。用 28 并 `CB_SETMINVISIBLE` 撑开下拉。
7. **两版不能同时跑**：抢同一个 HID 通道和同一个默认设备。已用共享命名互斥量 `Global\MCHOSE-AutoSwitch-Common-v1` 做启动拦截，界面还有 3 秒轮询的运行中提示。
8. **`CreateMutexW` 不写 last error**：新建成功时 `GetLastError()` 保留之前的值，判断「是否已存在」前必须先 `SetLastError(0)`。
9. **ApplyOffline 的策略是「只抢耳机」**：切换前会检查当前默认设备确实是耳机端点，是的话才切。不要改成无条件切换，否则会抢走用户手动选的设备。
10. **`EventWaitHandle` / `SynchronizationContext` 唤出窗体不可靠**：单实例第二进程唤醒已有实例的做法，最后用的是「UI 线程 500ms 轮询 `show.request` 文件」，这是唯一稳定跑通的方案。
11. **C++ 自绘主窗口必须带 `WS_CLIPCHILDREN`**：主窗口是整窗内存位图 BitBlt，不带这个风格会盖掉 ComboBox / CheckBox / Edit 等子控件再让它们自己重画，鼠标悬停触发重绘时文字就会闪。悬停、按下这类局部变化只 `InvalidateRect` 对应按钮的矩形，别整窗 Invalidate。
12. **探针「报错」要和「超时」分开处理**：超时（耳机关机、接收器还在）才能 `sleepMs = 0` 立即复查；写/读直接失败（接收器被拔）必须关掉通道走 Open 失败分支的 500ms 退避，否则会忙等刷屏心跳日志（12ms 内能刷 9 条）。
13. **两版的下拉列表都是自绘弹窗，不是系统下拉**：C++ 版用 `SetWindowSubclass` + `MCHOSEDropdown` 弹窗（`g_dd` 状态），C# 版用 `NativeWindow` 子类化（`ComboHook`）+ `SmoothDropPopup` 弹窗（`MainForm._drop`）。像素级滚动 + 缓动，弹窗只在展开期间存在、关闭即销毁/Dispose。选项数据照常用 ComboBox 的 Items / `CB_ADDSTRING` 等消息，选中仍是 `SelectedIndex` / `CB_SETCURSEL`；别在外面再调用原生下拉，弹窗与状态会不同步。
14. **托盘状态圆点是程序动态画的**：C# `TrayApp.ApplyTrayIcon(state)` / C++ `MakeTrayIcon(state)` 在 `app.ico` 上叠加白环+彩色圆点（绿在线 #10986A / 红断开 #E0533C / 橙暂停 #D99A2B / 灰检测中 #8A94A6），旧 HICON 每次更新后要 `DestroyIcon`/Dispose，否则泄漏。`Bitmap.GetHicon()` / GDI+ `Bitmap::GetHICON` 在当前 Windows 上实测保留 32bpp alpha。
15. **跨屏 DPI 变化要自己重排**：两版都处理 `WM_DPICHANGED`（0x02E0）。C# 用 `B()` 存进 `Tag` 的逻辑坐标递归重设 bounds 并更新 `Dpi.Scale`；C++ 更新 `g_dpi/g_scale`、`BuildFonts()`、给子控件重发 `WM_SETFONT` 再 `LayoutControls()`。新增控件时两种布局逻辑都要同步，否则换屏后会错位。
16. **日志轮转上限 512 KB**：C# `Prefs.Log` / C++ `Log()` 都检查大小，超限把 `app.log` 挪成 `app.log.1` 后重开。改日志逻辑别把这一步删掉，否则后台程序日志会无限增长。
17. **别用 WinForms `Graphics.DrawIcon` / `Icon.ToBitmap()` 画带状态圆点的托盘图标**：在 150% DPI（24px 图标）下，把 32bpp 多尺寸 `app.ico` 画进 `Format32bppArgb` 位图会得到彩色噪点花屏（`GdipCreateBitmapFromHICON` 相关路径的坑）。正确做法是 `g.GetHdc()` → P/Invoke `DrawIconEx(hdc, 0, 0, icon.Handle, w, h, 0, IntPtr.Zero, DI_NORMAL)` → `g.ReleaseHdc(hdc)`，C++ 版本来就是 `DrawIconEx(Graphics::GetHDC())` 所以不受影响；两版状态圆点几何和配色保持一致。
18. **C# 自绘下拉弹窗的鼠标捕获不能用 WinForms 默认的鼠标抬起处理**：`SmoothDropPopup` 在 `OnShown` 里 `Capture = true` 后，WinForms `Control.WmMouseUp` 会在松开左键时自动 `Capture = false`，触发 `WM_CAPTURECHANGED(lParam=0)` 被弹窗误判成「捕获被抢走」→ 刚拉开就 `CloseDrop()`（现象：点下拉框闪一下又关闭）。修法是 `SmoothDropPopup.WndProc` 自己拦截 `WM_LBUTTONUP (0x0202)`，从 `lParam` 解出坐标调 `HandleMouseUp(x, y)` 做选项选中/拖拽结束，**不要调用 base.WndProc**，这样捕获会保持到弹窗关闭或点到外面。C++ 的 `MCHOSEDropdown` 是原生 `SetCapture` 自己处理抬起，不存在此问题。
19. **「先开耳机、后插接收器」时端点注册有延迟，别只切一次**：接收器插入后 HID 探针通道立刻可用、程序马上判定「耳机已连上」，但 Windows 的 USB 音频端点要过几百毫秒到几秒才注册进 `MMDevices\Audio\Render`。此时 `FindHeadsetId()` 找不到 MCHOSE 端点（日志「没找到耳机的输出端点，跳过」），如果之后不再重试，就会一直停在线状态但默认设备没切过去。两版现在都用 `ScheduleOnlineRetry()` / `TickOnlineRetry()`：切换失败（端点未出现或 `SetDefaultEndpoint` 暂未生效）后 10 秒内每 300 ms 重试，成功/用户改选别的设备/超时才停止；重试期间用 quiet 参数压掉重复日志。改切换逻辑时别把这个重试删掉。
20. **接收器状态和耳机状态是分开的**：C# `Engine.ReceiverOnline` / C++ `g_receiver`（`ST_UNKNOWN/ST_OFFLINE/ST_ONLINE`）单独记录 HID 通道是否打开；界面状态卡片同时显示耳机状态和接收器状态，托盘在接收器未检测到时用灰点+「接收器：未检测到」，耳机断开才用红点。打开失败分支必须按 `ReceiverOnline != false` / `g_receiver != ST_OFFLINE` 判断是否首次变为「接收器不在」，否则耳机本来就离线时再拔接收器不会刷新状态（旧代码只判断 `Online`，会漏掉）。
21. **电量查询必须与探针串行共用同一句柄**：不要另开第二个 HID 句柄并行查询，否则和每 100ms 的探针抢通道。主循环里先完成本轮探针，再判断是否到电量查询时间/有手动请求；查询超时只设 300ms，失败只更新 `BatteryError`，绝不能改动 `fail/ok` 或触发断连切换。
22. **只有 `PID_385D` 才发 `55 65 01`**：两版都通过 HID 路径里是否含 `pid_385d` 设置 `batteryOk`/`_batterySupported`。其它型号接收器可能不认这条命令甚至打死通道；未知型号适配时先抓包确认，或把电量辅助功能禁用。旧固件/耳机休眠可能 800ms 无回复，属于正常降级。
23. **`55 65` 状态字节 26 是休眠**：这时百分比不可信，界面显示「休眠」，托盘图标回到 `--`；充电中（3）/已充满（4）仍显示百分比但颜色改为青色。
24. **C++ 自绘步进器每个 HWND 各自保存状态**：v1.0.16 有「检测间隔」和「电量间隔」两个步进器，原来的全局 `g_step` 会让两个控件互相改值。现在状态挂在 `GWLP_USERDATA`，`Step_Init()` 初始化、`WM_NCDESTROY` 释放，新增步进器必须调用 `Step_Init`，取值用 `Step_GetValue(hwnd)`；C# 版是 `Stepper` 控件实例各管各的。
25. **电量时间显示用本地时间**：C# 存 `DateTime.Now.Ticks`（别用 `UtcNow`，否则界面会显示成 UTC 时间且被误判为过期）；C++ 用 `GetLocalTime` 的当日秒数 + `GetTickCount64()/1000` 判断过期。过期阈值 `max(BatteryPollMin*2, 30)` 分钟。
26. **第二个托盘图标要处理任务栏重建和退出**：C# 用 `_niBattery`，退出时必须 `Visible = false` + `Dispose()` 并 `Dispose()` 旧 `_battIcon`；C++ 在 `TrayAdd()` 里把 `g_battAdded` 重置为 false，`TaskbarCreated` 后才会重新 `NIM_ADD` 第二个图标，退出时 `NIM_DELETE` + `DestroyIcon(g_battIcon)`，否则残留幽灵图标或泄漏 HICON。低电量提醒在充满/充电/电量回到 25% 以上后要复位，否则下次低电量不再提醒。
27. **手机音频不能拖慢 HID 探针**：WinRT 枚举/连接/断开全部放在独立后台线程（C# `PhoneAudio` / C++ `PhoneAudioProc`），不要放到 `Loop()` / `EngineProc` 里同步调用。`Open()` 可能因手机不在附近而阻塞数秒；`ApplyOnline` 只在确认耳机就绪后 `SetHeadsetReady(true)`，`ApplyOffline` 开头先 `SetHeadsetReady(false)`，两者都不等手机音频结果。手机音频失败只更新状态/日志，绝不能改 `g_online` / `fail`。
28. **C# 反射调 WinRT 的坑**：`Type.GetType` 必须用完整命名空间 `ns + "." + name + ", " + ns + ", ContentType=WindowsRuntime"`，只写 `name, ns` 返回 null；`DeviceInformation.FindAllAsync` 在投影里有多个同名重载（`DeviceClass` / `string`），必须按 `ParameterType.IsInstanceOfType(arg)` 选参数匹配的重载，不能只按参数个数；`AudioPlaybackConnection.GetDeviceSelector()` 返回 AQS 字符串，用 `FindAllAsync(string)`；异步结果用 `System.WindowsRuntimeSystemExtensions.AsTask<T>` 的泛型反射等待。
29. **C++ 调 WinRT 的 ABI 坑**：MinGW 没有 `windows.media.audio.h`，不要 include；IID 见 `mchose.cpp` 手机音频区段（`IAudioPlaybackConnectionStatics` / `IDeviceInformationStatics` / `IAsyncInfo` / `IClosable`）；`AudioPlaybackConnection` 的 `Open()` 是同步方法，返回 `IAudioPlaybackConnectionOpenResult`，`Status` 0=成功 / 1=请求超时 / 2=系统拒绝 / 3=未知失败；关闭用 `IClosable::Close()`；`DeviceInformationCollection` 默认接口是 `IVectorView<DeviceInformation>`（GetAt 槽 6、Size 槽 7）；`IAsyncOperation<T>` 不继承 `IAsyncInfo`，要 QI `IAsyncInfo` 后轮询 `Status`（0=Started/1=Completed/2=Canceled/3=Error），再调槽 8 `GetResults`。改 ABI 声明后务必核对 windows-rs 的 `*_Vtbl` 槽位顺序，**每个方法签名/槽位错一个都会崩**。
30. **音频 A2DP Sink 只能有一个程序在抢**：`AudioPlaybackConnector64.exe` 如果也连着同一部手机，两边同时连接/断开可能互相踢掉或连接超时。程序启动/连接前不要依赖另一个程序；文档里已提醒用户退出并取消它的开机自启。手机音频默认关闭（`PhoneAudioAuto=0`），用户勾选一次后写入各自配置；刷新枚举手机时不要在主线程阻塞，C# 用线程池 + `BeginInvoke`，C++ 用临时线程 + `WM_APP_PHONE_DEVS`（`WM_APP+5`）回主线程更新下拉框。
31. **恢复设备只恢复 MCHOSE 端点，不无条件切**：`ApplyOfflinePlayback` / `ApplyOfflineMic` 先看当前默认设备是不是 MCHOSE 耳机扬声器 / 任一 MCHOSE 录音端点（含 Hands-Free，用 `IsAnyMchoseCapture`），不是就直接返回。用户手动选的 Realtek、虚拟声卡、HDMI 等设备绝不能被抢。播放兜底顺序：`SpeakerRestoreId`（仍活跃）→ `OfflineId`（仍活跃）→ `PickDefaultOffline()` 自动挑内置扬声器 → 最后原样尝试 `OfflineId`；麦克风恢复顺序：`MicRestoreId`（仍活跃且不是 MCHOSE）→ `PickDefaultMic()`（优先 Realtek，排除 MCHOSE/MIXLINE/网易/NVIDIA/Hands-Free）。改这段时保留两个恢复互相独立、不短路（旧版 `ApplyOffline` 提前 return 会跳过麦克风恢复）。
32. **记住原设备只在「当前默认是非耳机设备」时覆盖**：`ApplyOnlinePlayback` 只有当 `cur != target && !IsHeadset(cur)` 时才把 `cur` 写进 `SpeakerRestoreId/SpeakerRestoreName`；`ApplyOnlineMic` 类似，`cur != target && !IsAnyMchoseCapture(cur)` 才写 `MicRestoreId/MicRestoreName`。如果当前默认已经是耳机（例如上次异常退出留在耳机上），不要用耳机 ID 覆盖记忆值，否则断开时会「恢复」到耳机。
33. **手机音频就绪与麦克风重试解耦**：`ApplyOnline` 先执行 `ApplyOnlinePlayback`，只要播放切换命中（已切换 / 已是耳机 / 用户选了别的设备不抢）就立刻 `PhoneSetHeadsetReady(true)`，然后再执行 `ApplyOnlineMic`；麦克风端点暂时缺失返回 `false` 会触发 10 秒/300 ms 重试（`ScheduleOnlineRetry`），但不能拖延或阻止手机音频自动连接。`ApplyOnline` 的返回值改为 `playDone && micDone`，重试超时日志要区分「找不到输出端点」「找不到麦克风端点」「切换未生效」。
34. **退出程序会恢复设备，暂停监控不会**：C# `Engine.Stop()` / C++ `EngineStop()` 在线程 join 后调用 `RestoreDevices` / `ApplyOffline` 并置 `_exitRestored` / `g_exitRestored` 防重复；暂停逻辑（`PauseMonitor`）只停探针，不调用恢复。关闭主窗口只是隐藏更不能恢复。界面保存设置或打开「麦克风联动」开关时会请求 `RequestOnlineRecheck()` / `g_onlineRecheck`，在主循环 `TickOnlineRetry` 之后按当前在线状态重新应用一次（含 `ApplyOnlineMic`）；改循环时别把这个检查漏掉。
35. **麦克风切换会多等 60 ms，但仍在引擎线程**：`ApplyOnlineMic` 切换后 `Sleep(60)` 再读默认端点确认生效，并调用 `IAudioEndpointVolume::GetMute/SetMute`，只在 `MCHOSE` 麦克风上操作；C++ 的 `IAudioEndpointVolumeX` vtable 顺序必须与 SDK 一致（IUnknown 后前 13 个方法：Register/Unregister、GetChannelCount、Set/GetMasterVolumeLevel、Set/GetMasterVolumeLevelScalar、Set/GetChannelVolumeLevel、Set/GetChannelVolumeLevelScalar、SetMute、GetMute）。这些调用不能放到 UI 线程，也不要在 HID 探针收发期间并行操作音频端点；C# 里 `Audio.IsActiveCapture` 等读注册表操作耗时很短但仍应在引擎线程执行。
36. **端点名称决定识别，换型号/语言要改匹配**：`FindHeadsetMicId` 识别名称含 `MCHOSE` 且不含 `HANDS-FREE` / `HANDSFREE` / `免提` 的活动录音端点；`IsAnyMchoseCapture` 只看名称含 `MCHOSE`（用于判断当前默认麦克风是否属于耳机、能否恢复）；`FindHeadsetId` / `IsHeadset` 对播放端点也是类似 `MCHOSE` 匹配。不要把蓝牙 Hands-Free/免提端点当成 2.4G 麦克风，也不要给其它 MCHOSE 端点发电量命令。
37. **C++ 别直接往窗口 DC 画自绘卡片（电平闪烁的根因）**：v1.3.0 之前 `MicRepaintCard` 用 `GetDC(hwnd)` 直接在屏幕上画整个麦克风卡片，电平每 50 ms 变化一次就逐元素重画一次，文字/按钮/滑条跟着闪。现在 `MicRepaintCard` 只 `InvalidateRect` 卡片区域，由 `WM_PAINT` 的整窗内存位图统一 `BitBlt`；电平变化走 `MicRepaintLevel`：只把电平条 + 百分比文字画进一个很小的内存位图，再一次 `BitBlt` 更新那一块。改这里时保持「画进内存位图→一次 BitBlt」，不要 `GetDC` 直接在屏幕上画。
38. **麦克风电平采集只跟 UI 可见性绑定，不能拖慢探针**：C# 用独立后台采集线程/事件，C++ 用 50 ms `WM_TIMER`（timer 3）读 `waveIn` 回调缓冲；`WM_SHOWWINDOW` / `WM_SIZE`（最小化）时必须停掉 `MicWaveStop` 并在恢复可见时重启。卡片控件和 `waveIn` 都绝不能放进 HID 探针线程或阻塞 `ApplyOnline/ApplyOffline`；当前默认录音不是 MCHOSE 2.4G 麦克风时整卡置灰且不响应点击/滑条，避免误改其它麦克风。
39. **诊断包脱敏必须覆盖日志和端点名**：`settings-redacted.ini` 只是第一层；`app.log`/`app.log.1` 里的 `[手机音频] 开始连接：<手机名>` 和 `audio.txt` 的端点枚举（例如 `<手机名> Hands-Free HF Audio`、`Phone.Detail`）同样包含手机名称，必须在导出时替换成 `<已脱敏>`。C# 用 `Diagnostics.RedactPhone` 并重写日志；C++ 用 `DiagRedact` + `DiagCopyLogRedacted`（日志最多读到 2 MB，按 UTF-8 解码后再替换）。C++ `audio.txt` 里默认设备名/自动识别端点名/枚举列表/`PhoneGetUiState` 的 `pdet` 都要过 `DiagRedact`。不要直接 `CopyFileW` 原始日志或直接输出 `Endpoint.Name`。
40. **自动更新必须校验 SHA-256 后再替换，且失败要能回滚**：CI 生成的 `.sha256` 格式是「小写十六进制 + 两个空格 + 文件名 + 换行」，C#/C++ 解析时取第一段十六进制比较；下载的 exe 与 `.sha256` 都要落在 `%TEMP%\MCHOSE-Update-<pid>\`，校验不一致立即删除并报错，绝不启动替换。PowerShell 助手必须 `Wait-Process` 旧 PID 退出后再 `Copy-Item`，先把旧 exe 备份为 `.old`，替换失败时用 `.old` 回滚并写 `update-failed.txt`，下一次启动检查到该文件要弹窗提示后删除。自动检查只提示、不能静默安装；每日检查用 `AutoUpdateCheck` + `LastUpdateCheck` 控制，每天最多一次。
41. **Release 资产名和 `.sha256` 是自动更新的硬约定**：C# 版资产名必须是 `MCHOSE-AutoSwitch.exe` + `MCHOSE-AutoSwitch.exe.sha256`，C++ 版必须是 `MCHOSE-AutoSwitch-Cpp.exe` + `MCHOSE-AutoSwitch-Cpp.exe.sha256`。缺某个资产时不能下载，只能询问用户是否打开 Release 页面手动下载。旧 tag（例如 v1.2.0）没有 `.sha256`，所以旧版客户端升级到 v1.3.0 应走「缺资产→打开 Release 页」分支，这是预期行为。
42. **C# 诊断包需要压缩程序集引用，C++ 诊断包依赖系统 tar.exe**：C# `ZipFile.CreateFromDirectory` 需要 `/r:System.IO.Compression.dll` 和 `/r:System.IO.Compression.FileSystem.dll`，`build.bat` 和 CI 都要保留；C++ 用 `tar.exe -a -c -f` 打包，失败时保留临时文件夹并返回路径，不把它当致命错误。
43. **C++ 自绘麦克风卡片的鼠标状态要清理干净**：`WM_LBUTTONDOWN` 在滑条区域要 `SetCapture`，`WM_LBUTTONUP` / `WM_CAPTURECHANGED` 要释放捕获并结束拖动；滑条区域 `MicSliderRect` 与静音按钮 `MicMuteRect` 严格分开，静音悬停只在按钮区域触发，滚轮在滑条区域调 ±2%。`MicTimerTick` 只在状态变化时全卡刷新、仅电平变化时走 `MicRepaintLevel`，别每次定时都全窗刷新。
44. **首次自动重连只对自动连接生效，且每个耳机上线周期只做一次（v1.4.0）**：`reconnectStage` 1=等待断开、2=等待重连，900 ms / 1500 ms 两段时间要用 `reconnectDone`/`reconnectAt` 守护；手动「立即连接/立即断开」把 `reconnectDone=true` 并清 stage/wait，耳机关联状态变化或暂停时重置；切换 `PhoneAudioReconnectOnce` 不能递增手机配置版本（否则会断开正在播放的连接），但若正处于 stage 1，下一轮循环必须立刻取消。改这个流程时别把 `btWait` 的检测放到 HID 探针线程或 UI 线程。
45. **蓝牙状态检测用 `bthprops.cpl` 枚举已记住设备**：不要用 `DeviceInterface` 的 AEP 属性（实测为空），也不要主动 inquiry/连接（`fIssueInquiry=FALSE`）；从 `PhoneAudioDeviceId` 的 `&0&<12hex>` 解析经典蓝牙地址，比对 `BLUETOOTH_DEVICE_INFO.Address` 读 `fConnected`。C++ 结构体布局按 x64 校准了 `sizeof(SEARCH)=40`、`sizeof(INFO)=560`；C# 用 `[StructLayout]` 保持同样布局。动态加载失败、地址解析失败或枚举失败一律返回 false，不得抛异常或改变连接状态；只有手机只维持 BLE 连接时可能检测为未连接，属已知限制。
46. **自动连接失败 3 次后进入等待而不是永久停止（v1.4.0）**：仅在非手动、自动开关开启且未被手动断开时进入 `btWait`；如果失败时手机蓝牙已连接，必须置 `btNeedDrop=true` 等断开后重新连上再试，否则手机会无限重试。手动连接/断开、耳机状态变化、暂停、配置变更、退出都要清 `btWait/btNeedDrop/reconnectStage`；等待状态要用橙色/清晰文字提示，并且仍由手机音频后台线程串行处理（不新增线程）。
47. **新版界面（v1.5.0）不要改回「把 UI 塞进引擎进程」**：`OpenMainUI` 默认 `ShellExecuteW` 拉起同目录 `MCHOSE-AutoSwitch-UI.exe`，不要直接调 `ShowMainWindow` 代替它（除非 `--classic-ui`、找不到 UI exe 或启动失败）；托盘菜单/双击托盘/`show.request` 都走 `OpenMainUI`，`ShowMainWindow` 只作为回退和 `open_classic` 使用。`g_classicUiMode` 在 `wWinMain` 参数解析时设置，`IpcStart()` 要在窗口创建后尽早调用。
48. **WPF 界面运行时的 XAML 限制**：不能有事件属性，`Setter` 的 `Template` 必须用 `<Setter.Value>` 包裹；ComboBox 用字符串 `ItemsSource` + 平行 `ComboItem` 列表（`SelectedIndex` 映射 ID），不要依赖 `DisplayMemberPath`/`SelectedItem as ComboItem`（运行时 XAML 下显示空白或类型不对）；`SelectedIndex` 设置必须包在 `_syncing=true` 里防止触发 `SelectionChanged` 把界面标脏。CheckBox 的脏标记挂 `Checked/Unchecked` 而不是只挂 `Click`，`ApplySettingsToControls` 里所有赋值都必须在 `_syncing` 守卫内。
49. **新界面麦克风桥接（timer 5）不能和旧界面（timer 3）同时跑**：`WM_SHOWWINDOW` 中旧窗口可见时 `MicBridgeOff`；新界面关闭/最小化发 `mic_monitor on:false` 或断管道后 `WM_APP_IPC(wp=1)` 调 `MicBridgeOff`；`MicBridgeOff` 只在 `g_bridgeMicOn` 为真时 `MicWaveStop`，不能停掉旧界面的采集。`MicBridgeTick` 不碰旧界面控件，`g_bridgeMicOn` 为假时直接返回。
50. **自动更新双文件（v1.5.0）**：`ParseReleaseJson` 要同时解析 `MCHOSE-AutoSwitch-Cpp.exe(.sha256)` 与 `MCHOSE-AutoSwitch-UI.exe(.sha256)`；两个 exe 都校验通过才写临时目录；PowerShell 助手参数是 `(tempDir, newFile, newFileUi, restartUi)`，`newFileUi` 为空表示旧 Release 只更新引擎。助手 `finally` 必须用 `$failed` 变量决定是否清理，不能靠 `update-failed.txt` 的时间戳；替换 UI 前要 `Stop-Process -Name 'MCHOSE-AutoSwitch-UI'`（UI 进程锁着 exe 文件）；回滚要同时恢复引擎和 UI 的 `.old`；`$restartUi` 来自下载开始时的 `g_uiPipeConnected`（用户更新前开着界面才重启界面）。
51. **旧版自绘界面深色模式（v1.5.1）不要写死颜色**：所有绘制必须引用 `ApplyUiPalette` 设置的全局 `C_*` 变量（`C_CARD/C_INPUT_BG/C_TRACK/C_TEXT_*/C_SUCCESS/C_WARN/C_DANGER/C_INFO/C_ON_PRIMARY/C_DANGER_BG...`）；浅色 `C_ON_PRIMARY` 是白、深色是深墨绿（按 `C_PRIMARY` 底色选对比色），不能给主按钮/勾选写死白色。关闭态 ComboBox 必须保留 `ComboSubclassProc` 的 `WM_PAINT` 自绘（`ComboPaintClosed`），否则深色下原生控件仍画白底；`WM_CTLCOLOR*` 返回的 brush 用 `UiBrushLog/UiBrushInput/UiBrushCard` 动态重建，不能再用静态 `whiteBrush`。主题切换走 `ToggleClassicTheme`，写 `settings.ini` 的 `UiDark`（与新版 UI 的 `ui.ini` Theme 独立，互不覆盖），并刷新所有子控件；日志框的 `WS_EX_CLIENTEDGE` 已去掉，由 `PaintWindow` 的 `rLogFrame` 画边框。uxtheme 序数接口（`SetPreferredAppMode` 135 / `AllowDarkModeForWindow` 133）全部动态 `GetProcAddress`，失败直接忽略，不能影响浅色主题和原有进程。

---

## 10. 验收清单

改完适配之后，按这个顺序验：

- [ ] `--test-switch` 输出里「生效=是」
- [ ] 启动后 `app.log` 出现「探针通道已打开」+「初始状态：耳机已连接」
- [ ] 拔耳机电源（或长按关机），**1 秒内**日志出现「检测到耳机断开」，默认设备变成配置的扬声器
- [ ] 耳机重新开机，日志出现「检测到耳机已连上」，默认设备变回耳机
- [ ] 反复 3 次，不出现「假断连」（戴着耳机没断电却切走了）
- [ ] 手动在系统里选另一个输出设备，程序**不应该**把它抢回来
- [ ] 关闭主界面再打开，日志停在最新一行，内存不持续涨
- [ ] 开机自启勾上后，重启电脑托盘有图标
- [ ] 电量辅助（V9 PRO）：`--probe-battery` 退出码 0 且日志有 `55 65 xx xx`；主界面显示电量/状态/更新时间；等一个间隔或点「立即获取」能刷新；第二个托盘电量图标数字与界面一致；关闭「托盘显示电量图标」后第二图标消失；断连/重连延迟不受影响（仍约 300~400 ms）；暂停监控、接收器未插、「电量间隔=0」时提示正确；`复制日志`能写入剪贴板
- [ ] 手机蓝牙音频：界面能枚举到已配对手机；勾选自动连接（或点立即连接）后日志出现「开始连接」→「已连接」，状态变绿、按钮变「立即断开」；耳机关机断开后日志出现「耳机已断开，已断开手机音频」（若关闭「耳机断开时同时断开」则保留连接并显示「已保留连接」）；耳机恢复后自动重连；暂停监控/退出时断开；暂停或退出后再看默认播放设备，手机音频不应占用；探测断连延迟仍约 300~400 ms；无手机/不支持系统时只显示提示不影响原功能
- [ ] 设备记忆与麦克风联动（v1.2.0）：先选非耳机的默认扬声器和默认麦克风，再连上耳机，日志出现「已记住原扬声器」「[麦克风] 已记住原默认麦克风」「[麦克风] 切换 -> Mic (MCHOSE V9 PRO)」，系统默认录音设备变成 2.4G 麦克风（不是 `Hands-Free` / `免提`）；先把耳麦静音再连上应自动取消静音，已开启时日志显示「麦克风已处于开启状态」；断开耳机后默认播放/录音分别恢复连接前的扬声器和麦克风；退出程序也恢复，暂停监控不恢复；手动切到其它扬声器/麦克风后断开不抢回；关闭「耳机连上自动切麦克风并解除静音」后只切播放不碰麦克风；原扬声器被拔掉时回退兜底输出设备；断连/重连延迟仍约 300~400 ms；主界面「切换规则」右上角开关与提示文案在两版都可见且点击正常
- [ ] 耳机麦克风卡片（v1.3.0）：主界面显示「耳机麦克风」卡片且电平随声音变化时卡片内其它控件不闪；电平条/百分比同步、静音按钮切换并写日志、滑条拖动和滚轮生效且系统音量同步；关闭主界面停止采集、重开恢复；默认录音非耳机麦克风时整卡置灰；断连/重连延迟仍约 300~400 ms
- [ ] 诊断包（v1.3.0）：两版都能导出桌面 zip，`tar.exe` 正常；zip 内 5 个文本文件完整；搜索手机名/手机 ID 均为 `<已脱敏>`；C++ `--export-diagnostics` 退出码 0/1 正确
- [ ] 自动更新（v1.3.0）：每日检查只在 `LastUpdateCheck` 不是今天时触发一次并写日志；手动检查能解析最新 tag；Release 资产同时包含两个 exe 与各自 `.sha256`，本地 `sha256sum`/PowerShell `Get-FileHash` 与 `.sha256` 一致；无新版本/网络失败不崩溃不阻塞探针
- [ ] 手机音频增强（v1.4.0）：两版勾选「首次连接后自动断开重连一次（修复首次无声）」并在自动连接成功后，日志按 900 ms/1500 ms 自动断开重连一次且不循环，`PhoneAudioReconnectOnce=1` 已保存，手动连接不触发；界面新复选框文案完整、不遮挡；连续失败 3 次后进入等待检测手机蓝牙连接状态而非永久停用，等待期间 HID 探针 100 ms 心跳与断连切换延迟（约 300~400 ms）不受影响；诊断包 `settings-redacted.ini` 含 `PhoneAudioReconnectOnce`、`audio.txt` 含对应汇总说明
- [ ] 新版独立界面（v1.5.0）：两个 exe 同目录时双击 UI 能自动拉起引擎并连接；960×680 两栏布局在默认尺寸下完整显示（无明显截断，小屏可滚动）；下拉框显示当前选中项；深色/浅色/跟随系统切换正常并写入 `ui.ini`；未保存标记、保存应用、暂停/恢复、立即获取电量、刷新列表、测试切换、复制日志、导出诊断包（弹窗可确认）、检查更新可用；麦克风电平可见时随声音变化、关闭/最小化后停止采集；运行日志抽屉实时刷新；重复启动 UI 只保留一个进程并唤出已有窗口；`--classic-ui` 或「打开旧版界面（备用）」能回退旧自绘界面，关闭新界面后引擎和托盘仍在；CI 三个 job 成功、Release 资产包含三个 exe 与各自 `.sha256`
- [ ] v1.5.0 自动更新：下载并分别校验引擎和 UI 的 exe，更新助手替换两个文件且失败能回滚两个 `.old`，更新前界面开着时更新后自动重启界面

---

## 11. 参考

- 协议结论的抓包复现过程见 README「抓包复现」章节
- 两版实现差异、实测内存/体积对比见 README「两个版本的区别」
- License: MIT
