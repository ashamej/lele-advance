# 乐乐声场 · Lele Pulse

> 一款基于 **C++17 + Qt 6** 打造的纯原生离线桌面音乐播放器。  
> 严格聚焦需求规格说明书 **F1–F12** 核心本地能力，集成自研双向链表队列、Unicode Trie 前缀检索、SQLite/MySQL 混合持久化、五大艺术视觉风格、F/Z 型人体工学布局与原创矢量开场动画，支持通过 `windeployqt` 一键打包为免安装绿色可执行程序。

---

## 界面预览

| 开场笑脸白描动画 | F 型本地曲库 · 孟菲斯风 |
| :---: | :---: |
| ![开场动画](docs/screenshots/intro_smile.png) | ![孟菲斯风](docs/screenshots/style_memphis.png) |

| F 型本地曲库 · 瑞士国际风 | F 型本地曲库 · 水彩艺术风 |
| :---: | :---: |
| ![瑞士国际风](docs/screenshots/style_swiss.png) | ![水彩艺术风](docs/screenshots/style_watercolor.png) |

| Z 型展陈视图 | Z 型沉浸黑胶与同步歌词舞台 |
| :---: | :---: |
| ![Z型展陈](docs/screenshots/z_showcase.png) | ![黑胶舞台](docs/screenshots/vinyl_stage_memphis.png) |

---

## 核心特性

### 1. 纯本地核心闭环（F1–F12）

| 模块 | 编号 | 核心能力 |
| :--- | :---: | :--- |
| **本地曲库与元数据** | F1 | `QThreadPool` 后台多线程递归扫描与增量刷新，支持多目录/单文件导入，过滤 `mp3 / flac / wav / m4a / aac / ogg / opus / wma` 8 种格式，`local:<canonicalPath>` 幂等去重与安全中止 |
| | F2 | 零第三方重型依赖自研元数据解析器，支持 MP3 ID3v2.3/2.4（含 APIC 内嵌封面与 ID3v1 回退）、FLAC、M4A/MP4、WAV 标签与同目录外挂封面提取，内置 UTF-16 / UTF-8 / GBK 自动编码识别 |
| | F3 | 曲库持久化与异常文件管理，启动与扫描自动校验文件存在性并标记缺失曲目，支持一键清理索引（**严格禁止调用 `QFile::remove()` 删除用户本地音频源文件**） |
| **播放控制与队列** | F4 | 基于 `Qt6::Multimedia`（`QMediaPlayer` + `QAudioOutput`）实现播放/暂停/停止、可点击即跳进度条、音量（默认 80%）与静音记忆恢复、播放时自动补齐缺失时长 |
| | F5 | 自研泛型双向链表 `DoublyLinkedList<T>` + 哈希索引驱动播放队列，实现 `O(1)` 下一首插队与安全节点删除（删非当前曲目不中断播放；删当前曲目优先移至后继节点），支持队列持久化恢复 |
| | F6 | 支持顺序播放、列表循环（默认）、单曲循环、随机播放四种模式，支持“进度 > 4 秒上一曲回零重播”及避让文本输入控件的全局快捷键 |
| **歌词同步与黑胶舞台** | F7 | 自动探测同名 `.lrc`/`.LRC` 歌词并支持手动导入外挂歌词，自动识别 UTF-16LE/BE BOM、UTF-8 与 GBK/GB18030，支持单行多时间戳展开、`[offset:±ms]` 偏移与缓存 |
| | F8 | 沉浸式黑胶舞台：`QPainter` 60fps 匀速旋转黑胶圆盘与唱臂、平滑滚动高亮同步歌词（点击任意句跳播、滚轮浏览暂缓自动拉回、`-0.5s/+0.5s` 偏移微调）与「同步歌词 / 播放队列」双态切换 |
| **歌单编排与持久化** | F9 | 内置受保护系统歌单「我喜欢的音乐」（`favorites`）与「最近播放」（`recent`，自动上限 50 首），支持自定义歌单新建、编辑、强调色配置与二次确认删除 |
| | F10 | 歌单底层采用双向链表维护曲目顺序，支持去重添加、移出歌单、行内上移/下移与鼠标拖拽重排，节点前驱/后继指针原子落库 |
| | F11 | `Qt6::Sql` 统一仓储抽象，默认零配置 `QSQLITE`（`<AppDataLocation>/lelepulse.db`）并支持通过配置切换 `QMYSQL`（连接失败或缺少驱动时自动回退 SQLite）；双兼容 DDL 建表 8 张核心业务表，兼容旧版 JSON 启动自动迁移并备份 `.bak` |
| **Trie 实时检索** | F12 | 自研 Unicode `TrackTrieIndex` 前缀树（配合 `QReadWriteLock` 保障并发安全），针对曲名/歌手/专辑实时构建与增量维护，达成 `O(L)` 前缀联想并在未命中（长度 ≥ 2）时自动降级子串模糊兜底 |

---

### 2. 视觉设计、布局动线与开场动画

- **原创矢量开场动画（BAE 0.2.6 GPU 渲染 + Qt 矢量兜底）**：基于 [lele_motion.bae](assets/animations/lele_motion.bae) 通过 BAE MCP 搭建并在 GPU 上渲染 90 帧开场序列：黑色幕布上由左右边缘垂直中点同步汇聚双白线与伴行光丝，交汇瞬间绽放声波冲击环与星芒，并平滑融合成极简**笑脸白描**与品牌字标，随后渐隐浮现主界面（点击或按 `Esc` 可立即跳过）。
- **界面内主题动效与 Q 版陪伴角色**：
  - 黑胶唱盘后方叠加按五大艺术风格实时着色的 BAE 透明声波辉光环（48 帧无缝循环），配合 18 柱音乐律动微光条与红心/收藏交互的 BAE 八芒星涟漪粒子爆发（18 帧）。
  - 内置透明底 Q 版陪伴小人（播放打拍子态 / 暂停小憩态），随播放状态柔和律动并飘出主题色音符，支持点击互动气泡与顶栏/右键一键显示或隐藏（状态持久化）。
- **崩溃捕获与诊断日志导出（`CrashLogger` + `DiagnosticsDialog`）**：
  - 启动即安装 Qt 消息日志处理器、`std::set_terminate` 与 Windows SEH `SetUnhandledExceptionFilter`（结合 `CaptureStackBackTrace` 与 `dbghelp` 符号解析），自动记录运行日志与崩溃堆栈至 `<AppDataLocation>/logs/`。
  - 点击顶栏「诊断」即可预览日志、生成测试崩溃记录、打开日志目录或一键导出包含系统环境与运行时快照的完整 `.log` 诊断报告。
- **五大艺术风格 × 圆形波纹切换（`ThemeManager` + `RippleTransitionOverlay`）**：内置 **孟菲斯风（Memphis）**、**瑞士国际风（Swiss International）**、**几何大胆风（Bold Geometric）**、**侘寂风（Wabi-Sabi）**、**水彩艺术风（Watercolor Art）** 五套独立配色、描边、圆角与背景纹理体系，点击切换按钮触发 520ms 零闪烁圆形挖空波纹过渡动画。
- **F 型与 Z 型按钮布局**：
  - **F 型布局**：曲库与歌单主工作区采用“顶栏搜索与主操作 → 曲库摘要横幅 → 左侧歌单导航脊与左对齐曲目表”的扫描结构，并支持一键切换 **F型列表 / 网格 / Z型展陈** 三视图。
  - **Z 型布局**：底部悬浮播控栏、Z 型展陈视图与沉浸黑胶歌词舞台采用“左上锚点 → 右上工具组 → 中央黑胶/歌词对角核心 → 左下至右下播控终点”的视觉动线。

---

## 目录结构

```text
lele/
├── README.md                            # 项目说明文档
├── CMakeLists.txt                       # CMake 构建配置（LelePulse + test_core）
├── .stitch/                             # Stitch 设计系统规范（DESIGN.md）与桌面参考稿
├── docs/
│   └── screenshots/                     # README 界面预览截图
├── assets/
│   ├── images/                          # 水彩/侘寂/孟菲斯纹理、默认封面与多尺寸 app_icon.ico
│   ├── resources.qrc                    # Qt 内嵌资源文件
│   └── app_icon.rc                      # Windows 可执行文件图标资源
├── scripts/package/
│   └── deploy_windows.ps1               # Release 构建 + windeployqt 一键绿色打包脚本
├── tests/unit/
│   └── test_core.cpp                    # QtTest 核心单元测试（覆盖 F1–F12）
└── src/
    ├── main.cpp                         # 程序入口（支持 --skip-intro / --verify-ui）
    ├── core/
    │   ├── models/                      # Track / Playlist / ScanFolder 数据模型
    │   ├── structures/                  # 自研 DoublyLinkedList<T> 与 TrackTrieIndex
    │   ├── storage/                     # IRepository 接口与 SQLite/MySQL 8 表 DatabaseManager
    │   ├── metadata/                    # 零依赖元数据解析、CoverCache、多线程扫描管理
    │   ├── lyrics/                      # LRC 编码识别与多时间戳解析器
    │   ├── playback/                    # 双向链表 PlayQueue 与 PlaybackController
    │   └── playlist/                    # 歌单生命周期与双向链表编排管理器
    └── ui/
        ├── theme/                       # 五套艺术风格引擎与圆形波纹过渡遮罩
        ├── widgets/                     # 开场动画、背景装饰器、顶栏、侧栏、底栏、进度条
        ├── pages/                       # 曲库三视图页、歌单编排页、Z 型沉浸黑胶舞台
        ├── dialogs/                     # 歌单编辑弹窗与 SQLite/MySQL 存储配置弹窗
        └── mainwindow.{h,cpp}           # 主窗口、全局快捷键过滤器与自检截图导出
```

---

## 快捷键一览

> 所有播放类裸快捷键均在窗口级事件过滤器中自动避让 `QLineEdit` / `QTextEdit` 等文本输入控件。

| 快捷键 | 功能 |
| :--- | :--- |
| `Space` | 播放 / 暂停 |
| `←` / `→` | 快退 / 快进 5 秒 |
| `Ctrl + ←` / `Ctrl + →` | 上一曲（进度 > 4s 回零重播） / 下一曲 |
| `Ctrl + K` / `Ctrl + F` | 快速聚焦 Trie 实时检索框 |
| `Esc` | 跳过开场动画 / 收起沉浸黑胶舞台 |

---

## 环境要求与构建运行

### 环境依赖
- **操作系统**：Windows 10 / 11 (x64)
- **框架与工具链**：Qt 6.10.0（MinGW 64-bit，需包含 `Core / Gui / Widgets / Multimedia / Sql / Concurrent / Svg / Test`）、CMake 3.21+、Ninja、MinGW 13.10（C++17）

### 编译项目（Release）

```powershell
$env:PATH = "D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.10.0\mingw_64\bin;D:\Qt\Tools\Ninja;" + $env:PATH

cmake -S . -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="D:\Qt\6.10.0\mingw_64" `
  -DCMAKE_CXX_COMPILER="D:\Qt\Tools\mingw1310_64\bin\g++.exe"

cmake --build build --config Release --parallel
```

### 运行核心单元测试

```powershell
.\build\test_core.exe
```

测试覆盖双向链表不变量、播放队列插队与四模式、Unicode Trie 前缀检索与模糊兜底、MP3/FLAC/WAV 标签与封面提取、LRC 多时间戳与偏移解析、SQLite 建表/旧 JSON 迁移/MySQL 失败回退、受保护歌单与双向链表重排以及异步扫描安全移除。

### 启动参数（可选）

```powershell
.\build\LelePulse.exe                  # 正常启动（含笑脸白描开场动画）
.\build\LelePulse.exe --skip-intro     # 跳过开场动画直接进入主界面
.\build\LelePulse.exe --verify-ui out  # 导出开场动画、五套风格、F/Z 布局与黑胶舞台验收截图
```

---

## Windows 独立绿色打包（`windeployqt`）

项目提供一键自动化打包脚本，自动收集 Qt 6 运行库、MinGW 依赖、FFmpeg 音频解码 DLL 以及 `platforms / multimedia / sqldrivers / imageformats / styles` 关键插件，输出免安装独立运行目录 `dist/LelePulse/`：

```powershell
# 完整编译并打包
powershell -ExecutionPolicy Bypass -File .\scripts\package\deploy_windows.ps1

# 如已完成 Release 编译，可跳过重编直接打包
powershell -ExecutionPolicy Bypass -File .\scripts\package\deploy_windows.ps1 -SkipBuild
```

打包完成后，将 `dist/LelePulse/` 整体复制到无 Qt/MinGW 环境的 Windows 10/11 电脑中，双击 `LelePulse.exe` 即可直接运行。
