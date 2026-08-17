# RK3506 动态环境监控系统

当前进度：阶段7工程整理完成；软件协议链路与RK3506实机联调通过。

## 已实现

- 公共大端读写、CRC-8/SMBUS、CRC-16/CCITT-FALSE。
- 0x01设备状态帧和0x21环境状态帧编码/校验。
- Linux真实系统时间、CPU、内存空闲率和磁盘使用率采集。
- 固定种子、平滑变化、范围受限的环境数据模拟器。
- Linux串口打开、1秒重连、周期发送和可停止主循环。
- Python长帧解析、CRC校验、半包/粘包自检工具。
- Qt 6主页面、串口连接、流式解析、数据显示和日志区域。
- 0x01～0x04控制帧、控制ACK编码/解码及CRC8校验。
- 板端流式控制解析（半包、粘包、噪声重同步、CRC错误丢弃）。
- mock背光、5档亮度、蜂鸣器和校时服务；Qt控制区域及ACK超时日志。
- 0x01状态帧ACK、300ms超时、最多3次重传、延迟ACK忽略及断线重连。
- ARMv7 hard-float交叉编译和ADB临时部署；真实`/dev/ttyS5`打开/发送验证。
- Windows CH340 COM3与RK3506 UART5双向通信、Qt实时显示、控制ACK和真实协议校时。
- 真实LCD背光PWM开关与5档亮度，以及真实GPIO蜂鸣器开关。

背光和蜂鸣器映射已通过原理图与运行中设备树交叉确认，并在真实硬件完成控制测试。

## Windows Qt 构建

在已安装 Qt 6.11.1 MinGW 的 PowerShell 中执行：

```powershell
$env:PATH='C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja;C:\Qt\6.11.1\mingw_64\bin;' + $env:PATH
C:\Qt\Tools\CMake_64\bin\cmake.exe -S . -B build-qt -G Ninja -DBUILD_BOARD_APP=OFF -DBUILD_QT_APP=ON -DBUILD_TESTING=ON -DCMAKE_PREFIX_PATH=C:\Qt\6.11.1\mingw_64
C:\Qt\Tools\CMake_64\bin\cmake.exe --build build-qt
C:\Qt\Tools\CMake_64\bin\ctest.exe --test-dir build-qt --output-on-failure
```

程序路径：`build-qt/qt/environment_monitor_qt.exe`。

没有开发板或虚拟COM时，可运行明确标记的界面演示模式：

```powershell
.\build-qt\qt\environment_monitor_qt.exe --demo
```

演示模式通过正式协议编码器生成帧并经过Qt流式解析器显示；环境值来自固定种子的模拟器。正常启动不会生成演示数据。

## Ubuntu构建

```bash
chmod +x scripts/*.sh
./scripts/build_linux.sh
```

面向真实RK3506（ARMv7 hard-float）交叉编译：

```bash
./scripts/build_rk3506.sh
```

产物：`build-rk3506/board/rk3506_app`。

通过ADB部署到板端`/userdata/rk3506-monitor`（不会修改开机启动）：

```powershell
.\scripts\deploy_board.ps1
```

## 虚拟串口联调

打开三个Ubuntu终端。

终端1：

```bash
./scripts/create_virtual_serial.sh
```

终端2：

```bash
./scripts/run_mock.sh
```

终端3：

```bash
python3 tests/protocol_test.py --serial "/tmp/rk3506-monitor-${USER}/tester-tty"
```

下发控制并观察ACK（四选一：`backlight`、`brightness`、`buzzer`、`time`）：

```bash
python3 tests/protocol_test.py --serial "/tmp/rk3506-monitor-${USER}/tester-tty" --command brightness --value 3
```

预期每500ms收到0x01设备帧，每1000ms收到0x21环境帧；CRC必须正确，系统指标来自Ubuntu真实系统，环境指标平滑变化。

自动运行约4秒的端到端检查：

```bash
./scripts/test_virtual_serial.sh
```

该测试会故意丢弃前两个0x01 ACK，验证同序列号重传后恢复。

Windows物理串口自动联调（默认COM3）：

```powershell
.\scripts\test_hardware_serial.ps1 -Port COM3 -Baud 115200 -Seconds 6
```

真实背光和蜂鸣器测试（结束状态为背光100%、蜂鸣器关闭）：

```powershell
.\scripts\test_real_hardware.ps1 -Port COM3 -Baud 115200
```

72小时稳定性测试的执行方式和通过标准见`docs/72小时稳定性测试方案.md`。脚本支持先使用`10m`等短时参数演练。

## 资料与设计基线

- `docs/RK3506动态环境监控系统项目分析报告.md`
- `docs/协议设计决议.md`
- `docs/软件架构设计.md`
- `docs/阶段3最小可运行版本验证记录.md`
- `docs/阶段4控制功能验证记录.md`
- `docs/阶段5可靠性与实机接入验证记录.md`
- `docs/阶段6完整实机联调记录.md`
- `docs/阶段7交付验收记录.md`
- `docs/项目架构图.md`
- `docs/72小时稳定性测试方案.md`
- `docs/项目面试讲解资料.md`
- `docs/真实背光与蜂鸣器验证记录.md`

## 已知硬件待办

- 真实触摸：当前固件没有注册`/dev/input/eventX`，需BSP启用触摸驱动。
- 站立/卧倒/移动按钮：协议没有功能码，UI保留禁用，不自行扩展协议。

上述未完成项目不会以模拟结果冒充真实硬件完成状态。
