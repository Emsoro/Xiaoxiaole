# 动物消消乐 · AnimalPop

一款纯离线、单文件 EXE 的 Windows 动物主题三消闯关游戏（C++20 + Win32 + Direct2D + XAudio2）。
100 个关卡、5 种超级动物、木箱/岩石障碍，拖拽即换的手感与分层爆炸特效对标主流消消乐。

![对局界面](docs/screenshots/board.png)

| 首页 | 消除爆裂特效 |
|---|---|
| ![首页](docs/screenshots/home.png) | ![爆裂特效](docs/screenshots/burst.png) |

## 直接运行

```powershell
.\build\package\AnimalPop.exe
```

只有一个 EXE，所有头像、特效贴图、音效、音乐与图标都内嵌在程序里，不需要安装或附带任何文件。

- 默认以 **800×600 逻辑像素**启动，并按系统 DPI 自动缩放（100% 缩放 = 800×600 像素，200% = 1600×1200 像素，看起来一样大）。
- 窗口可自由拖拽缩放、最大化；界面实时重排（宽屏为左侧紧凑信息卡 + 棋盘，小窗口切换为上下布局）。
- **声音默认关闭**：点击标题栏的音符 / 喇叭图标即可打开背景音乐与音效，开关会被记住。
- 存档位置：`%LOCALAPPDATA%\AnimalPop\profile.ini`（解锁进度、每关星级与最高分、声音开关）。

## 玩法

- 8×8 棋盘，点击或拖拽相邻两只动物交换，三只及以上同种连成一线即可消除。
- **拖拽即换**：按住动物拖动，划过约 58% 格宽立即触发交换，无需松手；拖拽时有落点高亮框；无效交换自动弹回、不扣步数。
- 交换动物**跨过半格**或快速轻扫松手均可触发；被木箱/岩石挡住时不会滑入障碍格。
- 有效交换消耗 1 步；在有限步数内达到目标分即可过关，按得分获得 1–3 星并解锁下一关；共 **100 关 / 10 章**。
- 8 种动物：熊猫、金毛、灰猫、白兔、圆猪、小熊（1–20 关），小虎（21 关起），猛虎（51 关起）。
- 闲置约 8 秒自动高亮一对可行交换（不耗步数）。

### 超级动物

| 形状 | 超级动物 | 效果 |
|---|---|---|
| 横向 4 连 | 横向火箭 | 清除整行 |
| 纵向 4 连 | 纵向火箭 | 清除整列 |
| L / T 形 | 炸弹 | 清除周围 3×3 |
| 直线 5 连 | 彩虹 | 清除全场同种动物 |
| 2×2 方形 | 闪电 | 清除两条对角线 |

把超级动物与相邻棋子（或另一只超级动物）交换即可直接触发，组合效果更强。

### 障碍物

- **木箱**：可以炸毁——相邻消除波及时破裂，或受到火箭 / 炸弹 / 彩虹 / 闪电波及；木箱会挡住上方棋子下落。
- **岩石**：不可交换、不可消除、不可炸毁，一直挡路，只能绕开它制造连锁。

### 操作

| 操作 | 说明 |
|---|---|
| 鼠标点击 / 拖拽 | 选择并交换相邻动物；点击按钮 |
| `H` / 提示按钮 | 高亮一对合法交换（不扣步） |
| `R` / 重排按钮 | 重新洗牌（每关 2 次，不扣步） |
| `Esc` | 暂停 / 关闭弹窗 |
| `Enter` / `Space` | 确认主按钮 |
| `M` | 音乐开关 |
| `←` / `→` / 滚轮 | 选关卡时翻章 |
| `F1` | 玩法说明 |

## 画面与动效

- **棋盘**：深海军蓝圆角立体格子（交错明暗、顶部高光、底部厚边倒角）作为静态背景层，动物头像直接落在格上；选中/提示为贴合格子的金/白圆角描边 + 柔光脉冲。
- **拖拽**：棋子跟随指针抬起放大，目标格脉动高亮，过半格即时换位，松手回弹。
- **交换**：带轻微过冲的回弹缓动。
- **消除**：棋子先鼓后爆，叠加深色光晕、白热核心、星芒爆闪、双圈放射线、每格冲击波环与星形/星屑粒子多层特效。
- **大招**：火箭/闪电从棋盘中心展开三色光束，炸弹火球、旋涡冲击波与全屏白闪，配合连击横幅、飘分与震屏。
- **下落**：重力加速，落地越过格心回弹并伴随挤压变形（squash & stretch）。

## 开发与构建

需要 Visual Studio 2022（MSVC C++ 工具链）与 PowerShell 7。

```powershell
pwsh -File build.ps1 release -SelfTest   # 编译 build\release\AnimalPop.exe 并自检
pwsh -File build.ps1 tests               # 规则单测 + 100 关自动对局模拟
pwsh -File build.ps1 tests -Calib        # 输出得分分布校准表
pwsh -File build.ps1 package -SelfTest   # 打包单文件 build\package\AnimalPop.exe
pwsh -File build.ps1 release -Run        # 编译并运行
```

素材已生成在 `resources/`；如需重新生成：

```powershell
python tools\prepare_assets.py           # ok\*.svg -> resources\avatar-*.png + app.ico
python tools\gen_audio.py                # resources\audio\*.wav
```

### 命令行参数（QA / 调试）

| 参数 | 作用 |
|---|---|
| `--selftest [--log PATH]` | 检查内嵌资源、100 关关卡表、棋盘生成与规则脚本，输出日志 |
| `--level N` | 直接进入第 N 关 |
| `--screen home\|levels\|game` | 指定起始页面 |
| `--size WxH` | 以 W×H 逻辑像素（DIP）的客户区启动，如 `--size 660x560` |
| `--profile PATH` | 使用指定存档文件（不影响正式存档） |
| `--demo` | 自动随机走棋，用于演示与回归 |

截图辅助：`pwsh -File tools\shot.ps1 -Out build\shots\x.png -AppArgs '--profile build\qa.ini --level 85 --size 800x600' -Wait 1.2 -Kill`（坐标按 96-DPI 逻辑像素给出）。

## 目录

```text
ok\                  原始动物 SVG
resources\           头像 PNG、特效贴图、WAV 音频、图标、app.rc、manifest
docs\screenshots\    README 截图
src\game\            规则引擎（棋盘、100 关、障碍、超级动物）
src\audio\           XAudio2 音频
src\app\             窗口、输入、布局、场景与自绘控件
src\main.cpp         入口、参数解析、--selftest
tests\               规则单测与自动对局模拟
tools\               素材生成、截图与快速编译脚本
build.ps1            构建 / 测试 / 打包
PLAN.md              设计说明
```

## 第三方素材与许可

本项目代码以 [MIT License](LICENSE) 发布。特效贴图（`resources/fx/`）均为 CC0 许可、可自由商用，已以 RCDATA 嵌入 EXE：

- `flare.png` / `sparkle.png` / `swirl.png`：取自 Kenney Particle Pack（kenney.nl，CC0），缩放到 256px。
- `boom.png`：取自 OpenGameArt「Explosion particles sprite atlas」（CC0，原作 Kenney）的 3×3 图集中心帧，放大到 256px。

头像、音效与音乐均由本仓库脚本程序化生成，不依赖外部版权素材。
