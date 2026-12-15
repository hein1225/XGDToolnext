# XGDToolnext

[English](README_EN.md) | 简体中文

> XGDToolnext 是一款 OG Xbox（初代 Xbox）与 Xbox 360 光盘镜像工具，支持在各类主流格式之间相互转换，提供图形界面（GUI）与命令行（CLI）两种形态。
>
> 本项目地址：[hein1225/XGDToolnext](https://github.com/hein1225/XGDToolnext)
>
> 本项目是 [XGDTool](https://github.com/wiredopposite/XGDTool) 的**修改版**，基线提交 `a372d7a`（`Update README.md`）。在上游基础上修复了大量缺陷，并新增中英双语界面、文件日志、联网降级等功能。
>
> 完整改动清单见下方第一节。

---

## 一、基于上游 XGDTool 的修改内容

### 1. 修复的严重缺陷

| # | 缺陷 | 影响 | 修复 |
|---|---|---|---|
| 1 | `is_big_endian()` 恒返回 `true` | 所有输出格式字节序错误：XISO 根扇区写成 `0x01080000`、ECMA119 卷大小写成 536936448、OGX `title_id` 被翻转，生成的文件任何标准工具都读不了 | 改为运行时探测低地址字节 |
| 2 | `GoDReader` 多 part 场景总扇区**多算一个 SHT 块** | GoD 转 XISO 在约 85% 处必然 `FILE_READ` 失败（用户卡死的直接原因） | floor 改向上取整 |
| 3 | `GoDWriter` 读取源文件时多读一个越界 sector | 尾部读越界 | 循环条件 `<=` 改 `<` |
| 4 | `auto_format` 预设**整体覆盖**用户设置 | 只要选了任一自动格式，「Offline Mode」勾选被静默丢弃 | 新增 `InputHelper::apply_auto_format()`，取预设后回填用户显式设置 |
| 5 | `XGDException::full_message_` 从未赋值 | 所有错误信息恒为空，GUI 弹窗与日志全是空白 | 在 `log_error()` 中赋值 |
| 6 | `remove_duplicate_infos()` 对空 vector 做 `end() - 1` | 未定义行为，必崩 | 空集合提前返回 |
| 7 | `GoDReader::populate_data_files()` 用**完整路径**匹配 "Data" | 误收非数据文件 | 改为按文件名匹配 |
| 8 | GUI 回调与工作线程**无 try/catch** | 任何异常即闪退 | 关键路径补 try/catch |
| 9 | `status_field_` 是 `wxTextCtrl` 却调用 `SetLabel()` | wxWidgets 断言模态框卡死程序，用户观感为「闪退」 | 8 处改用 `ChangeValue()` |
| 10 | `REPACK_LIST_URL` 指向仓库根目录 | OGX 在线查名**恒 404**，从未成功过 | 改为 `Repackinator.Core/Resources/RepackList.json` |
| 11 | 所有 curl **无超时** | 网络黑洞时长时间挂死 | `CONNECTTIMEOUT=5s`、`TIMEOUT=20s`、跟随重定向、`NOSIGNAL` |
| 12 | 联网失败直接抛异常中止转换 | 查名超时导致整次转换失败且不产出任何字节 | 联网查名降级为**独立可选步骤**，失败只影响命名 |
| 13 | GUI 底部设置区被裁切 | 部分选项点不到 | 改 `wxScrolledWindow` + 窗口默认 `1000x760` |

### 2. 新增功能

- **中英双语界面**：界面、弹窗、CLI 帮助全部双语；GUI 右下角「语言：中文 / English」下拉框即时切换，CLI 支持 `--lang zh|en`；选择记入可执行文件同目录的 `XGDToolnext.ini`，下次启动沿用。
- **文件日志（`XGDLog`）**：同时写文件与原控制台/状态栏，每行带毫秒时间戳与等级；超过 4 MB 自动轮转为 `<path>.1`；线程安全。GUI 日志写在输出目录，CLI 默认写在工作目录，路径均可用 `--log <path>` 指定。
- **联网代理支持**：环境变量 `XGDTOOL_GITHUB_PROXY`（如 `https://gh-proxy.org/`），仅作用于 `raw.githubusercontent.com`，供境内网络使用。
- **性能优化**：289 MB GoD 提取 563 ms → 209 ms（约 2.7×）。手段：日志对象门控（避免每 sector 构造 `ostringstream`）、合并连续 sector 读、复用读缓冲、目录 BFS 队列改用 `deque`。
- **进度条修复**：进入文件循环前先扫描整棵目录树，期间进度条恒为 0；现增加阶段日志（`正在读取目录表` / `已索引 N 个条目，正在计算总大小` / `总大小：N 字节`）并在循环前立即上报一次 0%。
- **编码修复**：MSVC 加 `/utf-8`、wxWidgets 统一 `FromUTF8`、控制台 `CP_UTF8`，消除中文乱码。
- **文案修正**：输出格式「提取」改为「提取（解压出XEX）」/ `Extract (unpack to XEX)`。三处 XBE 勾选框保持原名——它们处理的是初代 Xbox 的 `default.xbe`，与 Xbox 360 的 `.xex` 是两回事。
- **项目改名**：`XGDTool` → `XGDToolnext`。产物名、日志名、配置文件名、默认输出目录名（`XGDToolnext_Output`）、窗口与 CLI 标题全部同步。

### 3. 验证结果

| 路径 | 结果 |
|---|---|
| 目录 → XISO | ✓ |
| XISO → GoD | ✓ |
| GoD → 提取 | ✓（逐字节一致） |
| **GoD（多 part）→ XISO** | ✓（6 文件 MD5 全一致，含 300 MB 大文件） |
| XISO → CSO → 提取 | ✓ |
| XISO → CCI → 提取 | ✓ |
| XISO → ZAR | ✓ |
| `--am-patch` allowed_media 补丁 | ✓（`0x0` → `0x40000201`） |
| `--offline` 生效 | ✓（日志确认） |
| 日志落盘 | ✓（Windows / Linux 均验证） |
| 进度条推进 | ✓（41.88% → 86.77% → 100%） |

---

## 二、功能特性

- 支持以下格式之间的相互转换：
    - ISO / XISO
    - 提取出的文件（Xex / Xbe / HDD Ready）
    - GoD / Games on Demand
    - CCI
    - CSO
    - ZAR
- **无缝转换**：可以直接把 GoD 镜像提取成文件、把 ISO 转成 ZAR 归档、把提取出的目录打包成 CCI 归档，全程不产生临时文件。唯一需要临时文件的场景，是把 ZAR 当作**输入**。
- **镜像精简（Partial Scrub）**：清除随机填充数据，把输出文件裁剪到尽可能短。
- **镜像重写（Full Scrub）**：完全重写光盘结构，得到尽可能小的输出文件。
- **镜像制作**：把你提取出的文件重新打包成新的镜像。
- **多线程压缩**：CCI 与 CSO 格式支持多线程。
- **批量处理**：一个装满各种格式游戏的文件夹，可以一次性批量转换成同一种格式。
- **分卷自动识别**：只给一个分卷路径时，自动按 `name.1.extension`、`name.2.extension` 的命名规则找出其余分卷。
- **目标机预设**：选择目标程序或主机（Xemu、Xenia、初代 Xbox、Xbox 360），由程序自动决定该用哪些设置。
- **初代 Xbox 挂载 XBE（Attach XBE）生成**。
- **在线数据库查询**，用于得到准确的文件命名（可关闭；本修改版中它**只是可选步骤**，查询失败不影响转换）。
- **中英双语界面**：右下角「语言：中文 / English」下拉框即时切换，选择记入 `XGDToolnext.ini`，下次启动沿用。

## 三、界面语言

图形界面在窗口右下角有「语言」下拉框，选中文或 English 立即生效。
命令行用 `--lang zh` 或 `--lang en`，同样会被记住。

> 「提取」这一项标注为**提取（解压出XEX）**：Xbox 360 游戏解压后得到的是
> `default.xex`。界面里另外三处 XBE 勾选框处理的是**初代 Xbox** 的
> `default.xbe`，与 XEX 无关，故保留原名。

---

## 四、命令行用法

```
XGDToolnext.exe <输出格式> <设置参数> <输入路径> <输出目录>
```

或在 Linux 上：

```
XGDToolnext <输出格式> <设置参数> <输入路径> <输出目录>
```

设置参数与输出目录都是可选的。

### 输出格式参数（互斥，只能选一个）

- ```--extract```   把所有文件提取到一个目录（Xbox 360 游戏解压出 `default.xex`）
- ```--xiso```      生成 Xiso 镜像
- ```--god```       生成 Games on Demand 镜像／目录结构
- ```--cci```       生成 CCI 归档（超出 Xbox 限制时自动分卷）
- ```--cso```       生成 CSO 归档（超出 Xbox 限制时自动分卷）
- ```--zar```       生成 ZAR 归档
- ```--xbe```       生成挂载 XBE 文件，不转换输入文件
- ```--ogxbox```    自动为初代 Xbox 选择格式与设置
- ```--xbox360```   自动为 Xbox 360 选择格式与设置
- ```--xemu```      自动为 Xemu 选择格式与设置
- ```--xenia```     自动为 Xenia 选择格式与设置

信息类参数：

- ```--lang```      界面语言，`zh` 或 `en`（会被记住）
- ```--list```      列出输入文件的内容
- ```--version```   显示版本信息
- ```--help```      显示用法说明

### 设置参数

这些参数可以叠加使用；并非所有输出格式都会用到，用不到时会被忽略。
若给出的设置互相冲突（例如同时给了 full scrub 与 partial scrub），以**最后一个**为准。

- ```--partial-scrub```  精简并裁剪输出镜像，随机填充数据会被移除
- ```--full-scrub```     完全重写输出镜像，产出尽可能小的文件
- ```--split```          输出 XISO 超出初代 Xbox 限制时进行分割
- ```--rename```         把输出 XBE 的标题字段改为数据库中的名称
- ```--attach-xbe```     随输出文件一并生成挂载 XBE
- ```--am-patch```       修改输出 XBE 中的「Allowed Media」字段
- ```--offline```        关闭全部在线功能
- ```--debug```          开启调试日志
- ```--quiet```          除警告与错误外，关闭全部日志
- ```--log <path>```     把日志写入指定路径（默认工作目录下的 `XGDToolnext.log`）

---

## 五、已知限制

1. **GUI 版不接受命令行参数**：`ENABLE_GUI=ON` 编译的是 WIN32 子系统程序，
   `--xiso` 等参数无效，转换请用 GUI 界面或 CLI 版。
2. **转换核心日志仍为中文**：格式解析、进度等日志字符串散布在 `ImageReader` /
   `ImageWriter` / `ImageExtractor` 等数百处，属于核心层而非界面层，本次未做双语化。
3. **版本号沿用上游 `1.0.0`**，未自行改动。
4. **XISO 优化标记格式未改**：写入镜像的标记仍为 `in!xgdt!1.0.0 (07.27.24)`，
   改动会影响旧镜像的识别与兼容。

---

## 六、致谢与许可

- 上游项目：[wiredopposite/XGDTool](https://github.com/wiredopposite/XGDTool)
- 各第三方组件的版权与许可见 [ATTRIBUTION.md](ATTRIBUTION.md)
- 本修改版作者：WiredOpposite
