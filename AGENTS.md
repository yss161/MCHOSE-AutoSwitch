# AGENTS.md —— 给接手这个项目的 AI Agent

> 你大概率是被用户丢了一个压缩包，然后说「我这个耳机也想实现断连自动切扬声器」。
> 这份文件就是接手说明。**先读完，再动手。** 里面每一条「不要试」都是踩过的坑。

---

## 0. 一句话说明这个项目

一个 Windows 托盘小工具：**2.4G 无线耳机断电（关机 / 没电 / 走远）时，自动把系统默认播放设备切回原扬声器；耳机重新开机后，自动切回耳机。v1.2.0 起还会记住连接前的默认扬声器/麦克风，并在连上时自动切到 2.4G 耳机麦克风（静音则解除一次）、断开或退出时恢复。**

它由这几部分能力组成：

1. **检测耳机在不在线** —— 这部分 Windows 自己做不到，必须靠私有 HID 命令问接收器（核心难点，见第 2 节）
2. **切换默认播放/录音设备** —— 用 `IPolicyConfig::SetDefaultEndpoint` 实现，播放和录音都是通用手段，任何型号都一样
3. **设备记忆与辅助功能** —— 记住连接前的默认播放/麦克风设备并在断开/退出时恢复；手机蓝牙音频（A2DP Sink）、V9 PRO 电量显示

**你接手后要做的事主要是把第 1 部分的探针命令换成你那个型号的。** 第 2 部分不用动；如果新型号的音频端点名称不含 `MCHOSE`，还需要同步调整第 3 节末尾提到的端点名称匹配。

---

## 1. 目录结构

```
CSharp/Program.cs        引擎：HID 探针、音频端点 COM、手机音频 WinRT 反射、配置、托盘、日志、单实例
CSharp/ui.cs             WinForms 主界面（卡片布局、自绘圆角按钮、日志框）
CSharp/app.manifest      DPI 感知声明（permonitorv2）—— 缺了它 150% 缩放下字体整个发虚
CSharp/app.ico           图标（9 档尺寸）
CSharp/build.bat         本地编译脚本

Cpp/mchose.cpp           单文件 C++ 版，功能与 C# 版等价（Win32 + WinRT ABI 手写调用）
Cpp/res.rc               图标资源
Cpp/build.bat            MinGW 编译脚本

.github/workflows/build.yml   双 job 云编译 + 打 tag 自动发 Release + 可选代码签名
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

**关于设备记忆与麦克风联动（v1.2.0，与型号部分相关）**：默认播放/录音端点身份仍按端点名称匹配。当前识别 MCHOSE 耳机播放端点用名称含 `MCHOSE`（并排除 Hands-Free 优先级由 `FindHeadsetId` 决定），识别 2.4G 耳机麦克风用 `FindHeadsetMicId()` / `IsAnyMchoseCapture()`：名称含 `MCHOSE` 且不含 `HANDS-FREE` / `HANDSFREE` / `免提`。换别的型号时，如果 Windows 里的端点显示名不含 `MCHOSE`，要同步改这几处匹配，否则断连恢复和麦克风联动不会生效（核心的断连切扬声器仍能跑）。录音端点枚举来自注册表 `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Capture`，ID 前缀是 `{0.0.1.00000000}.`（播放是 `{0.0.0.00000000}.`）；默认播放/录音都通过 `IPolicyConfig::SetDefaultEndpoint` 对三个 role 调用（对 Capture 端点同样有效，已实测）；解除静音用 `IAudioEndpointVolume`（IID `5CDF2C82-841E-4546-9722-0CF74078229A`，vtable 前 13 个方法），只在 `GetMute()==TRUE` 时 `SetMute(FALSE)` 一次，已开启不动。适配新机型时不要假设录音端点名字或静音能力一致，但保留「只在线时切、只恢复 MCHOSE 端点、不抢用户手选设备」的策略。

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
PhoneAudioAuto=0                   ; 耳机连上时自动连接手机蓝牙音频（0=只手动）
PhoneAudioDeviceId=                ; 已选手机的 WinRT 设备 ID（界面选择后自动保存）
PhoneAudioDeviceName=              ; 已选手机显示名
PhoneAudioDisconnectOffline=1      ; 耳机断开时同时断开手机音频
SpeakerRestoreId=                  ; 连上耳机前记住的默认扬声器 ID（v1.2.0）
SpeakerRestoreName=                ; 仅用于显示/日志
MicRestoreId=                      ; 连上耳机前记住的默认麦克风 ID（v1.2.0）
MicRestoreName=                    ; 仅用于显示/日志
MicAutoSwitch=1                    ; 耳机连上自动切 2.4G 麦克风并解除静音一次（默认 1）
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
  Program.cs ui.cs
```

**三个必须注意的点**：

1. **`/win32manifest:app.manifest` 不能省**。只用 P/Invoke 调 `SetProcessDpiAwarenessContext` 而不嵌 manifest，窗口仍会按 100% 布局在 150% 屏幕上被位图拉伸 —— 字体就是糊的。
2. **编译前先杀掉正在运行的进程**，否则文件被占用会编译失败。
3. **`/r:System.Runtime.WindowsRuntime.dll` 不能省**（v1.1.0 起）：手机音频用 `System.WindowsRuntimeSystemExtensions.AsTask<T>` 等待 WinRT 异步枚举，该类型在这个程序集里；本机 `C:\Windows\Microsoft.NET\Framework64\v4.0.30319\` 和 `windows-latest` 都有。

编译器是 .NET Framework 4.x 的 csc，语法上限约 **C# 5**：不能用字符串插值 `$"..."`、不能用 `?.`、不能用 `nameof`。手机音频的 WinRT 调用全部走反射（`WinRtPhone`），不要直接写 `AudioPlaybackConnection` 类型名——本地没有完整 WinRT 元数据，csc 编不过。

### C++ 版（MinGW-w64 / MSYS2 / w64devkit）

```bat
windres res.rc -O coff -o res.o
g++ mchose.cpp res.o -o MCHOSE-AutoSwitch-Cpp.exe -std=c++17 -O2 -municode -mwindows -static -s ^
  -lgdiplus -lcomctl32 -lshell32 -lsetupapi -lhid -lole32 -loleaut32 -luuid ^
  -luser32 -lgdi32 -ladvapi32 -lwinmm -lpsapi -lwinhttp
```

`-municode` 必需（入口是 `wWinMain`），`-static` 保证不依赖 libgcc/libstdc++ DLL，`-lwinhttp` 是「检查更新」用的 WinHTTP。手机音频不需要新增链接库：WinRT 函数是运行时 `LoadLibraryW(L"combase.dll")` + `GetProcAddress` 取的。

### 没有编译器怎么办

推 GitHub，`.github/workflows/build.yml` 已配好双 job（`windows-latest` 自带 csc；`msys2/setup-msys2` 装 MINGW64）。打 `v*` tag 会自动发 Release。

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
| 验证设备记忆与麦克风联动 | 先退出程序，把 Windows 默认扬声器/麦克风切成非耳机设备，再启动程序连上耳机，日志应出现「已记住原扬声器」「[麦克风] 已记住原默认麦克风」→「[麦克风] 切换 -> Mic (MCHOSE V9 PRO)」；把耳机麦克风先静音再连上应出现「[麦克风] 已取消静音」，已开启时出现「[麦克风] 麦克风已处于开启状态」；耳机断开或退出程序后，日志出现「[麦克风] 恢复默认麦克风 -> <原设备>」且默认播放恢复原扬声器；原扬声器被拔掉时应回退到兜底输出设备。也可直接看 `%APPDATA%\MCHOSE-AutoSwitch*\app.log` 里的 `[麦克风]` 行 |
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

---

## 11. 参考

- 协议结论的抓包复现过程见 README「抓包复现」章节
- 两版实现差异、实测内存/体积对比见 README「两个版本的区别」
- License: MIT
