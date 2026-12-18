<div align="center">

<img src="docs/logo.png" width="120" alt="logo">

# MCHOSE AutoSwitch

**MCHOSE V9 PRO（2.4G）耳机断开时自动切回电脑扬声器，重新开机时自动切回耳机。**

不用手动点声音图标，戴上就用耳机，关机就用外放。

[![build](https://github.com/yss161/MCHOSE-AutoSwitch/actions/workflows/build.yml/badge.svg)](https://github.com/yss161/MCHOSE-AutoSwitch/actions/workflows/build.yml)

</div>

<img src="docs/screenshot.png" width="470" alt="C# 版主界面"> <img src="docs/screenshot-cpp.png" width="470" alt="C++ 版主界面">

*左：C# 版（GDI+） 右：C++ 版（GDI ClearType + 全自绘控件）*

---

## 它解决什么问题

MCHOSE V9 PRO 这类 2.4G 无线耳机关机后，Windows **不会**自动把默认播放设备切回扬声器——声音就这么没了，得手动去点声音图标选设备。反过来开机也要手动切回来。

这个工具做的事很简单：盯着耳机在不在，不在就切到扬声器，回来了就切回耳机。**只在你当前默认设备确实是被监控的耳机时才动手**，你手动选的其它设备不会被抢。

## 为什么必须用 HID 探针（技术背景）

这是本项目最花时间的部分，结论先写在这里，省得后来人重走一遍：

| 检测手段 | 结果 |
|---|---|
| 音频渲染端点状态（`MMDevice::GetState`） | ❌ 耳机关机后端点仍是 `ACTIVE`，几十分钟都不变 |
| PnP 设备变更通知（`WM_DEVICECHANGE`） | ❌ 接收器一直插着，没有任何事件 |
| HID 输入报告（`ReadFile` 阻塞等上报） | ❌ 接收器不主动上报任何东西（240 秒实测 0 报文） |
| `HidD_GetFeature` / `HidD_GetInputReport` | ❌ report id 0~15 全部失败；0xAA 特性报告三种 IOCTL 均 err=31/87/1 |
| 现成工具（SoundSwitch / Monitor Audio Switcher / AudioDeviceCmdlets / dcAudioPriorityAdjuster） | ❌ 都只监听端点状态，同样感知不到 |

可行方案只有一个：**往厂商自定义 HID 集合（UsagePage `0xFF90`）写探测命令，看有没有应答。**

```
写:  55 11 02 00 + 60 字节 0x00    (64 字节输出报告)
收:  55 11 ...                     → 接收器在线（耳机开机）
超时无应答                          → 接收器离线（耳机关机）
```

几点实测细节：

- 这个应答本质是**命令原样回显**（`551102000000…`），**不含耳机状态位**，所以除了「有没有回显」拿不到更多信息。
- 耳机关机瞬间接收器会自己发 `55 65 00 1A` / `55 65 3C 02`（接收器自答心跳），比回显中断晚约 0.7 秒，**没有提前预警价值**，不能用来判在线。
- 除 `55 11 xx 00` 以外的操作码会把通道打死（`err=1167`），别乱试。
- 打开设备必须带 `FILE_SHARE_READ | FILE_SHARE_WRITE`，否则会和官方 MCHOSE HUB 抢设备。

## 断连判定有多快

耳机关机 → 系统切回扬声器，**实测 296~370 ms**：

| 阶段 | 耗时 |
|---|---|
| 两次探测无应答（100ms 间隔 + 50ms 超时 + 100ms 二次确认） | 约 101 ms（距最后一次应答约 202 ms） |
| 判定 → 发起切换调用 | 8~17 ms |
| `SetDefaultEndpoint` 调用本身 | 119~167 ms |

重连方向更快：判定 66 ms + 切换 188 ms。

耳机关机后接收器会**立刻**停止回显并持续零应答（实测连续 46 秒 TIMEOUT），所以判据本身是可靠的，剩下的延迟全在探测周期和系统切换调用上。

## 下载

到 [Releases](../../releases) 下载，两个版本任选其一，都是免安装单文件：

| | `MCHOSE-AutoSwitch.exe`（C#） | `MCHOSE-AutoSwitch-Cpp.exe`（C++） |
|---|---|---|
| 运行依赖 | .NET Framework 4.x（Win10/11 自带） | 无，静态链接，拷走就能跑 |
| 体积 | 159 KB | 454 KB（静态链接的代价） |
| 内存（未开界面） | 33.6 MB 工作集 | **16.6 MB** 工作集 / 2.6 MB 私有 |
| 内存（开过界面） | 43~62 MB | **19~21 MB** 工作集 / 3.1 MB 私有 |
| 线程 / 句柄 | 10 / 430 | 6 / 254 |
| 字体渲染 | GDI+ 抗锯齿 | GDI ClearType，小字更实 |
| 界面观感 | 标准 WinForms 控件 | 卡片、按钮、复选框全部自绘 |

> C++ 版体积更大是因为静态链接了整个运行库和 GDI+，换来的是不依赖 .NET、内存低一个数量级。

功能完全一致，配置目录各自独立：

- C# 版：`%APPDATA%\MCHOSE-AutoSwitch\`
- C++ 版：`%APPDATA%\MCHOSE-AutoSwitch-Cpp\`

> ⚠️ **两个版本不要同时运行**，会抢同一个 HID 通道和默认播放设备。

## 使用

1. 双击 exe，程序缩到托盘（右下角耳机图标），无窗口。
2. **双击托盘图标**打开主界面（界面是懒加载的，第一次点才创建窗口）。
3. 在「切换规则」里选好「断连后切到」（默认自动挑第一个非耳机的活动设备）和「回连后切到」（留空 = 自动识别耳机）。
4. 勾上「开机自动启动」，点「保存并应用」。

托盘右键菜单：打开主界面 / 暂停监控 / 开机自动启动 / 退出。关窗口不会退出程序，只隐藏。

### 参数说明

| 参数 | 含义 |
|---|---|
| 检测间隔 | 两次探针之间的间隔，默认 **100 ms**。越小越灵敏，但 USB 请求越频繁；下限 60 ms |
| 暂停监控 | 临时停止探测，不动默认设备 |
| 开机自动启动 | 写入 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` |

配置文件 `settings.ini` 就在上面说的数据目录里，键位：`OfflineId` / `OfflineName` / `OnlineId` / `PollMs` / `PauseMonitor`。

## 从源码构建

### C# 版

不需要装 SDK，用系统自带的 `csc.exe` 就够（注意源码是 C# 5 语法，别用字符串插值 / `?.`）：

```bat
cd CSharp
build.bat
```

等价命令：

```bat
%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /target:winexe ^
  /platform:anycpu /optimize+ /win32icon:"app.ico" /win32manifest:"app.manifest" ^
  /out:"..\MCHOSE-AutoSwitch.exe" ^
  /r:System.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll Program.cs ui.cs
```

> `/win32manifest` 那一段不能省。只靠代码里 P/Invoke `SetProcessDpiAwarenessContext` 不够，在高 DPI 下整个窗口会被位图拉伸，字体发虚。

### C++ 版

需要 MinGW-w64（[w64devkit](https://github.com/skeeto/w64devkit) 最省事，解压即用）：

```bat
cd Cpp
build.bat
```

### 云编译

仓库已配好 GitHub Actions（`.github/workflows/build.yml`），push 到 `main` 或手动 `Run workflow` 就会编译两版并上传 artifact；**打 `v*` 标签会自动发 Release 并附上两个 exe**。

## 已知限制

- 只针对 **MCHOSE V9 PRO 的 2.4G 接收器**（`USB\VID_291D&PID_385D`，HID 集合 UsagePage `0xFF90`）。其它型号的探针命令不一样，需要自己抓包确认。
- 依赖厂商固件行为，**固件升级后协议可能失效**。
- 耳机开机后接收器要几秒才恢复回显，这段时间程序会认为「离线」，属于正常现象。
- 界面用自绘卡片 + 系统原生下拉框/复选框混搭，观感上不算完全统一。

## 自检

C++ 版带一个不改变听感的自检开关：切到「当前本来就默认的设备」，验证 COM 通道与 `SetDefaultEndpoint` 是否正常，结果写进日志后立即退出。

```bat
MCHOSE-AutoSwitch-Cpp.exe --selftest
```

日志会输出类似：

```
[自检] 当前默认端点: {0.0.0.00000000}.{...}  MCHOSE V9 PRO (扬声器)
[自检] SetDefaultEndpoint(自身) => r0=0x00000000 r1=0x00000000 r2=0x00000000
[自检] 调用后默认端点 = {0.0.0.00000000}.{...}，与之前一致: 是
[自检] 枚举到 19 个播放端点
```

`0x00000000` 是 S_OK；三个 role（Console / Multimedia / Communications）都会设一遍。

## 抓包复现

项目里的协议结论是用 USBPcap + 一个自写的采样器抓出来的。如果你想给自己的设备做适配，思路是：用 USBPcap 抓 `MCHOSE HUB` 与接收器的全部 HID 流量，找出周期性出现的 64 字节输出报告，那就是探针命令；再确认它的应答模式（回显 / 固定值 / 带状态位）。

## License

[MIT](LICENSE)

## 更新记录

- **v1.0.4** — 两版加防呆：新增共享命名互斥量，先启动的那个独占，后启动的直接弹窗提示并退出，不再出现两个版本抢同一个接收器通道的情况。另外加了运行中兜底——界面每 3 秒探一次对方的互斥量，如果确实同时在跑（比如旧版程序没有这个检查），「运行状态」卡片会整块换成红底红字的警告，关掉多余的那个后自动恢复。开销：一个内核互斥量 + 每 3 秒一次 `OpenMutex`，内存不变。
- **v1.0.3** — C# 版关闭主界面后真正归还内存：窗体字段引用清空（之前 `_form` 一直持有已关闭窗体，整棵控件树回收不掉）、字体改为全进程缓存（每次开界面 new 十几个 Font 会累积 GDI 句柄）、`Trim()` 改成阻塞式全量回收 + 300ms 后再收一次。实测反复开关三次，私有内存稳定在 25.1 MB 不增长（旧版开过一次就停在 43.5 MB）。
- **v1.0.2** — 日志体验修正：两版打开界面都直接停在最新一行（C# 改一次性赋值 + `ScrollToCaret`，C++ 补 `EM_SCROLLCARET`）；界面时间戳统一成 `yyyy-MM-dd HH:mm:ss.fff`，与日志文件一致；日志框超过 400 行自动裁掉最前面的 200 行，长时间开着界面也不会无限增长；C# 版关闭窗口时退订引擎事件，反复开关不再重复挂订阅。
- **v1.0.1** — C++ 版修正控件坐标（之前卡片内容整体错位）、下拉框改用显示高度 + `CB_SETMINVISIBLE` 避免遮挡点击、复选框改自绘去掉系统灰底、日志实时同步到界面（带毫秒时间戳）、新增 `--selftest`。
- **v1.0.0** — 首个版本，C# 与 C++ 双版本。