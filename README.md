# Shadow Pet 影子桌宠

基于 **TI LP-MSPM0G3507 LaunchPad** 的嵌入式互动桌宠。通过超声波测距、红外接近检测和板载传感器，桌宠会在串口屏上变化表情。适合具备 C 语言基础的大学生学习单片机输入输出，也适合作为创意嵌入式项目的起点。

## 功能

- **距离互动**：单个 HC-SR04 测距，同时控制屏幕上的两只眼睛。靠得越近，眼睛越大。
- **摸头互动**：红外模块连续检测约 0.6 秒后显示 `SO COMFY`，移开后恢复。检测距离由模块上的电位器调节。
- **环境互动**：板载 RT1 检测快速升温，板载 D1 用于检测光照变化。实际效果取决于环境和传感器校准。
- **表情显示**：淘晶驰串口屏显示睡眠、警觉、发热、变暗等状态。

## 硬件清单

| 硬件 | 用途 |
| --- | --- |
| TI LP-MSPM0G3507 | 主控、板载光感和温度采集 |
| TJC3224K028_011 串口屏 | 显示桌宠表情 |
| HC-SR04 超声波模块 | 检测目标距离 |
| 支持 3.3 V 的红外反射模块 | 检测手指靠近 |
| 2.2 kΩ、3.3 kΩ 电阻 | HC-SR04 ECHO 输出分压 |

![接线图](docs/wiring.png)

接线前断电。HC-SR04 的 ECHO 经图中的电阻分压后接 PB7，所有模块共地。板卡、屏幕和模块引脚以实物丝印核对。

| 模块 | 信号 | 开发板 |
| --- | --- | --- |
| 串口屏 | 5V、GND、RX | 5V、GND、PA8（4） |
| HC-SR04 | VCC、GND、TRIG、ECHO | 5V、GND、PB8（15）、经分压接 PB7（14） |
| 红外模块 | VCC、GND、D0 | 3V3、GND、PB19（23） |

括号内是 BoosterPack 排针编号。串口屏 TX 和红外 A0 在本项目中留空。

## 环境安装

以下以 Windows 为例。安装与项目目录可以由自己选择，示例路径中的版本号也可以不同。原项目使用 CCStudio 21.1.0.00012、MSPM0 SDK 2.12.00.08、SysConfig 1.29.1 和 TI Arm Clang 5.1.1.LTS。

1. 打开 [CCStudio 下载页](https://www.ti.com/tool/CCSTUDIO)，在 Downloads 选择 Windows x64 安装包，解压后运行安装程序。组件页勾选 **MSPM0 Arm Cortex-M0+ microcontrollers**，选择安装目录并完成安装。
2. 打开 [MSPM0 SDK 下载页](https://www.ti.com/tool/MSPM0-SDK)，在 MSPM0-SDK 的 Download options 中选择 Windows 安装包，运行并完成安装。记下 SDK 目录，即包含 source 与 .metadata/product.json 的文件夹。
3. 获取本仓库。GitHub 网页中点击 **Code → Download ZIP**，将压缩包解压到较短的英文路径，例如 C:\\dev\\shadow-pet-mspm0。也可以使用 Git clone。
4. 记下 CCS 安装路径。脚本可接受包含 ccs_base 的 ccs 目录，或它的上一级目录。不同版本的位置可能不同，在资源管理器内搜索 tiarmclang.exe、sysconfig_cli.bat 和 product.json 可协助定位。安装路径包含中文时兼容性取决于工具版本，遇到编译问题可尝试英文目录。
5. 启动 CCS，以 File → Open Folder 打开项目目录。首次调试请先接好硬件并用数据线连接 XDS110 USB 口。

## 快速开始

1. 安装 [CCStudio](https://www.ti.com/tool/CCSTUDIO)，安装时选择 MSPM0 支持。需要重新编译时安装 [MSPM0 SDK](https://www.ti.com/tool/MSPM0-SDK)。
2. 按接线图接好模块，用 USB 数据线连接板载 XDS110 接口。
3. 在 CCS 中打开 `ccs/shadow-pet.ccxml`，启动 Project-less Debug，连接 `CORTEX_M0P`。
4. 选择 **Run → Load → Load Program**，加载 `prebuilt/shadow_pet_hcsr04_petting.out`，然后点击 **Continue**。
5. 测试超声波和红外互动。红外模块空闲为高电平，检测为低电平，实际检测距离需要调节模块旋钮。

完整的安装、调试和接线说明见 [使用指南](docs/guide.md)。 [技术报告](docs/shadow-pet-technical-report.pdf) 和 [教学演示](docs/shadow-pet-tutorial.pdf) 可供学习参考，教学演示使用旧版目录和构建参数，复现请以本 README 和使用指南为准。屏幕需具有可用的页面和 0 号字库，实际硬件响应需按使用环境测试。

如果找不到源码出现 File not found，烧录成功后仍可点 Continue 运行。若出现 DSLite 错误，先停止其他 CCS 调试会话，确认 USB 数据线、板载 XDS110、设备 MSPM0G3507 及目标配置，查看 Debug Output 的完整错误再排查。若屏幕有图形但文字缺失，检查屏幕是否带有 0 号字库。

## 从源码编译

已验证的工具组合为 CCStudio 21.1.0.00012、MSPM0 SDK 2.12.00.08、SysConfig 1.29.1 和 TI Arm Clang 5.1.1.LTS。在项目目录的 PowerShell 中，将路径替换为本机实际安装位置。

```powershell
.\build.ps1 -CcsRoot 'C:\ti\ccs2110\ccs' -SdkRoot 'C:\ti\mspm0_sdk_2_12_00_08'
```

编译结果位于 `build/shadow_pet_hcsr04_petting.out`。如 SysConfig 或编译器独立安装，可使用 `-SysConfigPath` 和 `-CompilerPath` 指定可执行文件路径。

| 目录或文件 | 内容 |
| --- | --- |
| `firmware/` | C 源码和 SysConfig 配置 |
| `ccs/` | 调试目标配置和链接脚本 |
| `prebuilt/` | 最终版本预编译固件 |
| `docs/` | 接线图和使用指南 |

部分源文件基于 TI 示例并保留原有版权与许可声明。TI SDK、编译器及其许可须分别从 TI 获取。

