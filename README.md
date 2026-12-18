<div align="center">

<img src="docs/logo.png" width="120" alt="logo">

# MCHOSE AutoSwitch

**MCHOSE V9 PRO（2.4G）耳机断开时自动切回电脑扬声器，重新开机时自动切回耳机。**

不用手动点声音图标，戴上就用耳机，关机就用外放。

[![build](https://github.com/yss161/MCHOSE-AutoSwitch/actions/workflows/build.yml/badge.svg)](https://github.com/yss161/MCHOSE-AutoSwitch/actions/workflows/build.yml)

</div>

<img src="docs/screenshot.png" width="520" alt="主界面">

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
| 运行依赖 | .NET Framework 4.x（Win10/11 自带） | 无，静态链接 |
| 内存占用 | 34~62 MB | 6~10 MB |
| 体积 | 约 160 KB | 约 150 KB |
| 启动 | 100~300 ms | 30~60 ms |
| 字体渲染 | GDI+ | GDI ClearType（小字更锐利） |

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

## 抓包复现

项目里的协议结论是用 USBPcap + 一个自写的采样器抓出来的。如果你想给自己的设备做适配，思路是：用 USBPcap 抓 `MCHOSE HUB` 与接收器的全部 HID 流量，找出周期性出现的 64 字节输出报告，那就是探针命令；再确认它的应答模式（回显 / 固定值 / 带状态位）。

## License

[MIT](LICENSE)
