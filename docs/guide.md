# Shadow Pet · Windows 项目交接

适用板卡为 **TI LP-MSPM0G3507**。此包的固件面向 **TJC3224K028_011 串口屏 + 一个 HC-SR04 + 一个红外反射模块**。板载 D1 和 RT1 提供光照与快速升温输入。

## 1. 解压并打开

1. 把 ZIP 全部解压到自己选的目录。优先用较短的英文路径，例如 `C:\dev\Shadow-Pet-Handoff`。
2. 在本地编程助手中打开包含 firmware 目录的项目根目录。
3. 用支持数据的 USB 线连接开发板的 **XDS110** 接口。调整接线前先断开 USB 和外部供电。

| 文件 | 用途 |
| --- | --- |
| `prebuilt/shadow_pet_hcsr04_petting.out` | 第一次直接烧录 |
| `firmware/` | 完整项目源码和 SysConfig 配置 |
| `build.ps1` | 按本机的工具路径重新编译 |
| `ccs/shadow-pet.ccxml` | LaunchPad 的调试目标配置 |
| `ccs/device_linker.cmd` | 构建时使用的链接脚本 |
| docs/wiring.png | 串口屏与传感器的接线图 |

## 2. 先运行预编译固件

同型号开发板可先烧录 `prebuilt` 内的固件。这个步骤只需要支持该板卡的 CCS 调试工具及 XDS110 驱动。原开发环境为 **CCStudio 21.1.0.00012、MSPM0 SDK 2.12.00.08、SysConfig 1.29.1、TI Arm Clang 5.1.1.LTS**。使用不同版本时，先验证目标支持和软件兼容性。安装 CCS 时选中 **MSPM0 Arm Cortex-M0+ microcontrollers**。

1. 在 CCS 中打开解压后的项目文件夹。到左侧 **Debug → Target Configurations**，若没有列出配置，可在文件树中找到并打开 `ccs/shadow-pet.ccxml`，或在 **Target Configurations** 新建一个配置，设备选择 `MSPM0G3507`，连接选择 **Texas Instruments XDS110 USB Debug Probe**。
2. 在目标配置上右键，选择 **Start Project-less Debug**。在 **Threads** 里如果 `CORTEX_M0P` 显示 `DISCONNECTED`，右键该行选 **Connect Target**。如果正在运行且不能加载，先按暂停。
3. 左键点 **Run → Load → Load Program…**，选择包内 `prebuilt/shadow_pet_hcsr04_petting.out`。加载完成后左键点 **Continue / Resume**。菜单名称可能随 CCS 版本调整。若暂停时弹出源码找不到，可继续运行。要查看源码则用 **Browse…** 找到包内对应文件，或用本机重新编译的固件。
4. 无物体时观察 `SLEEP`。指尖贴住红外探头约 0.6 秒，观察 `SO COMFY`。移开约一秒后恢复。手掌在超声波前移动时，屏幕双眼会随距离变化。

也可在停止 CCS 调试后，从项目根目录运行以下命令。先把 `$ccs` 改成自己电脑上**包含 `ccs_base` 的目录**。

```powershell
$ccs = 'C:\ti\ccs2110\ccs'
$config = (Resolve-Path .\ccs\shadow-pet.ccxml).ProviderPath
$firmware = (Resolve-Path .\prebuilt\shadow_pet_hcsr04_petting.out).ProviderPath
Push-Location -LiteralPath (Join-Path $ccs 'ccs_base\DebugServer\bin')
try { & .\DSLite.exe load -c $config $firmware } finally { Pop-Location }
```

- [CCStudio 官方下载](https://www.ti.com/tool/CCSTUDIO)
- [MSPM0 SDK 官方下载](https://www.ti.com/tool/MSPM0-SDK)
- [CCStudio 调试说明](https://software-dl.ti.com/ccs/esd/documents/users_guide_ccs_theia/ccs_debug-main.html)
- [TI DSLite 命令说明](https://software-dl.ti.com/ccs/esd/uniflash/docs/latest_qsguide.html)

## 3. 改源码并重编译

| 想改什么 | 从哪里找 |
| --- | --- |
| 摸头持续时间和 D0 极性 | `firmware/presence.c`，搜索 `PETTING_ENTER_SAMPLES` 和 `petting_sample` |
| 距离档位和眼睛大小 | `firmware/presence.c` |
| 引脚和表情优先级 | `firmware/main.c`，另对照 `firmware/shadow_pet.syscfg` |
| 串口屏的画面与文字 | `firmware/tjc.c` |
| 吹气触发 | `firmware/breath.c` |

重新编译需要 MSPM0 SDK、SysConfig 与 TI Arm Clang。CCS 路径可以指向安装目录，也可以直接指向它的 `ccs` 子目录。SDK 路径应指向里面有 `.metadata\product.json` 和 `source` 的那层。

在项目根目录打开 PowerShell。把引号内两个示例路径改成你电脑上的实际路径，再运行。

```powershell
.\build.ps1 -CcsRoot 'C:\ti\ccs2110\ccs' -SdkRoot 'C:\ti\mspm0_sdk_2_12_00_08'
```

脚本会寻找 CCS 安装目录中的编译器和 SysConfig。如果这两个工具装在别处，分别用 `-CompilerPath` 指定 `tiarmclang.exe`，用 `-SysConfigPath` 指定 `sysconfig_cli.bat`。编译成功后，在 CCS 里加载 `build\shadow_pet_hcsr04_petting.out`。用命令行时，将示例中的 `prebuilt` 换成 `build`。

## 4. 接线速查

以下脚号按 LaunchPad 的 BoosterPack 排针编号。接线前核对模块丝印。

| 模块 | 接线 |
| --- | --- |
| TJC3224K028_011 | 四针口 `5V → 板上 5V`，`GND → GND`，`RX → PA8（4 脚）`，TX 留空。屏幕波特率为 9600，显示文字需要屏内有 0 号字库 |
| HC-SR04 | `VCC → J10 5V`，`GND → GND`，`TRIG → PB8（15 脚）`，`ECHO → 2.2 kΩ → 中点 → PB7（14 脚）`。中点另通过 3.3 kΩ 接 GND |
| 支持 3.3 V 的红外模块 | `VCC → J11 3V3`，`GND → GND`，`D0 → PB19（23 脚）`，A0 留空。固件判定 D0 高为空闲、低为触发 |

所有模块需共地。**HC-SR04 的 5 V ECHO 经过分压后才能接入 PB7。** 红外模块的电位器决定检测距离，可调到指尖贴近才触发。更换模块后，先确认它的 D0 电平与此固件匹配。

[TI LaunchPad 引脚图与用户手册](https://www.ti.com/lit/ug/slau873e/slau873e.pdf)

