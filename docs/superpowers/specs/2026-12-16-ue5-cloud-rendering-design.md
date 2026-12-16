# UE5 云渲染项目设计：数字厂区（内网多路独立流）

- 日期：2026-12-16
- 状态：待用户审阅
- 范围：第一期最小闭环 + 多路独立流（2–3 路）与 GPU 集群扩展路径

## 1. 背景与目标

在内网浏览器里查看并操作一个 UE5 渲染的“数字厂区”占位场景。每个在线用户独占一路视频流和一套操作权，互不影响。目标并发为 2–3 路独立流（原始“10 路并发”要求已放宽为可水平扩展的架构路径，不作为本期硬指标）。平台外围只做最小闭环：无登录、无排队、无管理后台。

## 2. 需求与非目标

### 2.1 本期需求

- 内网浏览器接入：从局域网另一台设备打开网页即可播放并操作。
- 多路独立流：1 个用户 = 1 路流 = 1 个 UE 实例；每个用户完全控制自己的实例，视角、操作、状态互不影响。
- 占位厂区场景：程序化生成的厂区几何体，带持续动画的简化设备，证明画面实时渲染。
- 操作：自由漫游相机（WASD 平移、鼠标转视角、Q/E 升降、Shift 加速）。
- 水平扩展能力：把新增 UE 实例部署到另一台 GPU 机器上不需要改代码，只增加配置与启动参数。
- 本机演示基线：在现有 Windows 笔记本（RTX 5060 Ti 8G + 32G 内存）上跑通 1 路并尽量压测 2–3 路。

### 2.2 非目标（本期明确不做）

- 单 UE 实例输出多路独立视角/独立输入（已评估，自研不划算，见第 3 节）。
- “1 个主角 + 多个观众”的 SFU 共享观看模式。
- 点击设备弹信息、设备开关、巡检路线等业务交互；仅保留相机漫游与场景自带动画。
- 用户登录、权限、计费、会话排队、管理后台、动态调度平台、录屏回放、多场景切换。
- 公网部署、TURN/SFU 中继（本期仅内网直连）。

## 3. 方案选型与取舍

### 3.1 选定方案：每用户一个独立 UE 实例 + 官方 Pixel Streaming 2 基础设施

- UE 5.8 + `EpicGames/PixelStreamingInfrastructure` 的 UE5.8 分支（Signalling Server、Matchmaker/SFU 等组件按官方 README 取用，所需组件为信令服务器与前端播放器）。
- 自研仅限：UE C++ 工程、占位场景、PowerShell 编排脚本、极简入口页、文档。
- 版本事实依据：UE 5.5 引入 Pixel Streaming 2（PS2），5.6 起官方开发重心转向 PS2，PS1 仅关键修复；官方要求基础设施分支与 UE 版本对齐。UE 5.9 虽于 2026-12-10 发布，但 `PixelStreamingInfrastructure` 仓库当前最高分支为 UE5.8，尚无 UE5.9 分支，因此本期主版本定为 UE 5.8 + UE5.8 分支。

### 3.2 否决方案：单 UE 实例自研多路独立视角

评估结论（工程量为人月估算，标为 [INFERENCE]）：

- 需改 UE 插件/引擎层：单进程输出 N 路独立画面需要 N 套相机/PlayerController、渲染目标、编码与发送通道；浏览器多路独立键鼠输入在 UE 单进程无原生多输入模型（官方论坛回复指出 PS2 仅以 gamepad 支持多玩家输入场景）。
- 需 fork 信令协议与前端：官方模型为一个 streamer 对应一路流，多路独立订阅要求改协议、输入路由、前端，并长期跟随 UE 与基础设施升级维护。
- 共享 World 语义冲突：一个实例内多用户的业务操作会互相影响，会话级隔离需额外复制逻辑子世界，复杂度再上升。
- 故障域：单进程崩溃/显存耗尽会同时中断全部会话。
- 资源上并不消掉线性开销：GPU 视角渲染与编码仍随路数近似线性增长，单实例只省场景资产副本（内存/显存）；对 2–3 路的绝对节省很小，而改造固定成本高。
- 官方方向旁证：nDisplay 的多视角在 UE 5.2 之后转向 Multi-Process Rendering（拆到多个进程），多进程是官方认可的扩展单位。
- 工程量估算：只读多视角原型约 4–8 周；含独立输入、动态会话、信令/前端整合、稳定性可达交付需 3–6 个月（1–2 名熟悉 UE C++ 插件与 WebRTC 的工程师），之后每个 UE 大版本需持续适配。

结论：N 个实例方案无需自研流媒体，隔离天然成立，2–3 路规模下线性资源增长可接受且可预测，单路与多路行为一致。

## 4. 环境与约束

- 仓库所在开发机：Apple M1 Pro、16G 内存、无 UE5（macOS）。仅做源码、脚本、配置、文档产出与静态检查。
- 运行/验证机：用户的 Windows 笔记本（RTX 5060 Ti 8G 独显 + 32G 内存）。用户手动执行命令并把输出/日志贴回；开发机侧据此修改。
- C++ 编译、打包、真机推流只能在 Windows 笔记本上验证，设计不承诺开发机侧可运行 UE 相关验证。
- 工程为纯 C++ UE 工程：仓库内不编辑二进制资产。唯一需用户在 UE 编辑器中手动保存的资源是一个空关卡 `Content/Maps/Factory.umap`（一次点击，不入库），其余场景、光源、相机、输入全部由 C++ 程序化创建。
- 版本对齐规则：UE 5.8 配 PixelStreamingInfrastructure UE5.8 分支。只有当官方仓库出现 UE5.9 分支后才考虑整体升级到 UE 5.9 + UE5.9 分支，不混搭。
- 外部依赖：Epic 账号与 Epic Games Launcher、Visual Studio 2022（“使用 C++ 的游戏开发”工作负载）、Node.js LTS、Git、磁盘 ≥200GB。笔记本访问 Epic 与 GitHub 的网络可用性是环境风险（见第 10 节）。

## 5. 总体架构

```mermaid
flowchart LR
  B1[浏览器 用户1] -->|HTTP 打开播放器页| FE[官方前端播放器 + web/index.html 入口页]
  B2[浏览器 用户2] -->|HTTP| FE
  B1 <-->|WebSocket 信令| SIG[Signalling Server 中心节点]
  B2 <-->|WebSocket 信令| SIG
  B1 <=>|WebRTC 视频下行 / DataChannel 输入上行| UE1[UE 实例 s1]
  B2 <=>|WebRTC| UE2[UE 实例 s2]
  UE1 -->|ws 信令| SIG
  UE2 -->|ws 信令| SIG
  CFG[Config/sessions.json] --> FE
  SCR[PowerShell 脚本: start-server / start-stream / start-streams / stop-all] --> SIG
  SCR --> UE1
  SCR --> UE2
```

- 信令服务器只做 WebSocket 信令与浏览器-实例匹配，不做渲染；放在一台中心机器（笔记本或任一 GPU 节点均可）。
- 媒体流为浏览器与 UE 实例之间的 WebRTC 直连（局域网，无 TURN/SFU）。
- 每个 UE 实例启动参数携带中心信令地址与唯一 StreamId。
- 入口页为纯静态 `web/index.html`，读取 `Config/sessions.json` 列出各 StreamId 的播放器链接；无登录、无后台。

## 6. 模块设计

### 6.1 UE 工程与占位厂区场景

- 工程形态：`FactoryCloud.uproject` + `Source/FactoryCloud/`（C++ 模块）+ `Config/`。不包含蓝图与二进制资产源文件。
- 场景生成：GameMode 在开局用引擎基础几何体（`/Engine/BasicShapes` 的 Cube/Cylinder/Plane 等）程序化生成地面、体块厂房、简化设备（带持续旋转/往复动画的部件）；全部光源为可移动动态光（方向光 + 天光），不做光照烘焙。引擎基础几何体通过打包配置列入 cook 目录，打包后验证不黑屏。
- 关卡：用户在编辑器中保存一次空关卡 `Content/Maps/Factory.umap`；`Config/DefaultEngine.ini` 将其设为默认地图并指向 C++ GameMode。
- 相机 Pawn：自定义 C++ Pawn + CameraComponent；用输入轮询实现漫游（WASD 平移、鼠标转视角且点击画面后捕获鼠标、Q/E 升降、Shift 加速）。不使用 Enhanced Input 资产或蓝图输入映射；Pixel Streaming 送达的键鼠事件进入 PlayerController 后由该逻辑读取。
- 画质档：C++ 解析启动参数提供 Low/Medium 两个档位（阴影、后处理、ScreenPercentage 等开关），用于显存不足时降画质保路数。
- Pixel Streaming 2 插件在 `.uproject` 中启用。
- 打包：Windows Win64。Development 配置用于调试，Shipping 用于正式演示；脚本封装 UAT 打包命令与参数；打包产物输出到 `Build/`（不入库）；运行参数支持 `-RenderOffScreen`、无人值守、关闭垂直同步等。

### 6.2 单路推流与浏览器播放链路

组件：

1. UE 打包应用（含 PS2 插件）。
2. 官方 Signalling Server（Node.js，来自 PixelStreamingInfrastructure UE5.8 分支）。
3. 官方前端播放器（同分支 `Frontend` 静态产物）+ 仓库自带的极简入口页 `web/index.html`。
4. 启动脚本传入 `StreamId` 与信令地址参数（PS2 命令行参数：`-PixelStreamingSignallingURL=ws://<信令主机>:<streamer_port>`、`-PixelStreamingID=<StreamId>`；`-PixelStreamingURL` 为兼容旧别名）。

链路：

```mermaid
sequenceDiagram
  participant B as 浏览器
  participant S as Signalling Server
  participant U as UE 实例
  B->>S: WebSocket 连接，指定 StreamId
  S->>U: 匹配对应 StreamId 的实例
  S-->>B: 交换 SDP / ICE
  S-->>U: 交换 SDP / ICE
  U-->>B: 视频下行 WebRTC(SRTP/UDP)，NVENC H.264 编码
  B->>U: 键鼠输入 DataChannel 上行
  U->>U: PlayerController → 相机 Pawn
```

- 编码：默认 H.264 硬件编码（NVENC），目标分辨率 1280×720、目标 30fps（参数化可调）。
- 网络：信令 TCP（HTTP/WebSocket），媒体 UDP；默认 `streamer_port=8888`、`player_port=80`（本项目改用 `player_port=8080` 规避 80 端口占用，集中定义在 `Config/sessions.json` 与脚本中）；Windows 防火墙仅放行内网网段。
- 入口页与 `sessions.json`：列出每个 StreamId 的播放器链接（例如 s1、s2、s3）；播放器页使用官方前端支持的 URL 参数指定目标 StreamId（参数名以官方前端实现为准，固化在 `web/index.html` 与文档中）。
- 验收标准（单路）：
  1. 内网另一台设备浏览器打开入口页并进入某 StreamId，看到厂区画面且设备动画持续变化。
  2. 点击画面后 WASD + 鼠标移动视角有效，Q/E 升降、Shift 加速有效。
  3. 官方播放器统计面板显示 1280×720、约 30fps、H.264 硬件编码。
  4. 关闭浏览器页面后 UE 实例仍运行，重新打开页面能重连到同一路。

### 6.3 多路并发与硬件

- 会话模型：1 个 UE 进程 = 1 个 StreamId = 1 路流 = 1 个用户。多人打开同一个 StreamId 时官方信令会让他们共享同一实例画面（一人操作其余观看）；部署文档明确“一人一个 StreamId”。
- 启动编排：
  - `start-stream.ps1 -StreamId <id> [-SignallingUrl ...] [-Quality Low|Medium] [-ResX/-ResY]`：启动单实例并写独立日志到 `logs/`。
  - `start-streams.ps1 -Count N`：按顺序间隔几秒拉起多个实例，避免显存/着色器编译同时冲顶。
  - `start-server.ps1`：启动官方信令服务器与静态站点并落盘日志。
  - `stop-all.ps1`：停止由脚本启动的实例与服务器。
  - 启动前做预检（`nvidia-smi` 显存余量 + 系统可用内存），不足时打印明确警告但不强行阻断。
- 标定预期 [INFERENCE，以笔记本实测为准]：每实例占位轻量场景 720p/30 粗估显存 1–2GB、内存 3–5GB；5060 Ti 8G + 32G 上 1 路必须稳，2–3 路有希望，允许降 Medium 画质档或降分辨率/帧率；仍不够则减少路数或把部分实例放到第二台 GPU 机器。
- 实测方法：2–3 个浏览器各占一个 StreamId，分别移动相机证明互不影响；采样 `nvidia-smi` 显存/GPU 利用率与各播放器统计帧率，把数据记录到文档形成标定基线。
- 水平扩展：中心信令服务器保持不变；新 GPU 节点运行同一份打包产物与 `start-stream.ps1`，传入中心信令地址与节点前缀 StreamId（如 `node2-s1`）；在 `Config/sessions.json` 添加入口即可。代码零改动。
- 带宽粗略估算：720p30 H.264 每路约 2–5 Mbps，千兆内网下 2–3 路不构成瓶颈。
- 编码会话上限：消费级 N 卡存在 NVENC 并发编码会话上限（公开论坛回复提到消费卡为 8 路，具体以 5060 Ti 实测为准）；2–3 路不触碰该上限。
- 扩容硬件建议（仅在超出单机时）：每新增 3 路独立轻量流建议一块 ≥12–16GB 显存 N 卡节点（如 RTX 4070 Ti Super 16G / 4080 / 4090 级别），系统内存每路按 5GB 起配；重场景按实测线性重算；无需专业卡，除非单卡并发超过 6–8 路或需要 4K/高帧率编码。

### 6.4 Windows 执行与验收

前置条件（首次一次性）：Windows 10/11 64 位 + 较新 NVIDIA 驱动；SSD 预留 ≥200GB；Epic 账号与 Launcher 安装 UE 5.8；Visual Studio 2022 勾选“使用 C++ 的游戏开发”；Git；PowerShell 5.1（Node.js v22 由官方脚本自动下载，无需预装）；内网可访问 Epic 与 GitHub（若不能访问 GitHub，需提前以镜像或离线拷贝方式获取 PixelStreamingInfrastructure）。

步骤与里程碑：

| 阶段 | 操作 | 通过标准 | 产出 |
|---|---|---|---|
| M1 | 在 Windows 拉取本仓库；运行 `scripts/check-env.ps1` | UE 路径/版本、VS 编译工具、Node、Git 全部识别并输出 | 环境记录 |
| M2 | 运行 `scripts/setup-infra.ps1`（官方 UE5.8 分支步骤：clone、依赖安装、前端/信令构建）后 `start-server.ps1` | 信令 + 前端页面内网可访问；无流时页面显示等待/无流属正常 | setup 脚本、日志 |
| M3 | 在编辑器保存空关卡 `Content/Maps/Factory.umap`；运行 `scripts/package.ps1` 调 UAT 打包 Win64 | 打包成功产出可执行文件 | 打包说明 |
| M4 | `start-server.ps1` + `start-stream.ps1 -StreamId s1`，内网另一设备浏览器访问 | 6.2 节四条单路验收标准全部通过 | 单路验收记录 |
| M5 | `start-streams.ps1 -Count 2` 再到 `-Count 3`，各自浏览器独立控制 | 各自操作互不影响；记录 `nvidia-smi` 与播放器统计 | 标定记录、多路验收记录 |

- 每一步文档写明：命令、期望输出、失败症状、需要贴回的具体日志文件/输出行。
- 问题回传循环：用户在 Windows 贴回输出 → 开发机修改源码/脚本并提交 → Windows 拉取重跑。
- 开发机侧检查范围：静态/配置级（脚本文本与语法检查如工具可用、JSON/配置结构、文档一致性）；UE C++ 编译、打包与真实推流结果一律以 Windows 笔记本为准。

## 7. 数据与配置

- `config/sessions.json`：StreamId 列表及其显示名称、所属节点前缀、默认画质/分辨率（供入口页与启动脚本读取）。
- `logs/`：各脚本与实例日志目录（不入库）。
- `Build/`、`third_party/`：打包产物与 clone 的 PixelStreamingInfrastructure（不入库）。
- `Content/Maps/Factory.umap`：用户在 Windows 编辑器生成的空关卡，**不入库**（在 `.gitignore` 中忽略）；生成步骤写进 Windows setup 文档。

## 8. 错误处理

- UE 实例退出/崩溃：播放器显示连接断开；重启同 StreamId 实例后刷新页面恢复。
- 未匹配到流、信令不可达、ICE/UDP 被防火墙拦截：播放器显示对应错误；运行手册提供排查表（防火墙入站规则、端口占用、网段、NVIDIA 驱动/NVENC 初始化失败、显存不足）。
- 脚本失败即停并返回非零退出码，打印明确错误行；不静默重试。
- 端口占用、缺失 UE 路径、Node 未安装等前置错误在 `check-env.ps1` 与各启动脚本开头显式检查并报出。

## 9. 目录结构（规划）

```text
FactoryCloud.uproject
Source/FactoryCloud/        # C++ 模块：GameMode、相机 Pawn、场景生成器、画质参数解析等
-Config/                     # DefaultEngine.ini / DefaultGame.ini / sessions.json
Content/Maps/Factory.umap   # 用户在 Windows 编辑器保存的空关卡（不入库，.gitignore 忽略）
web/index.html              # 极简入口页
-Config/sessions.json        # StreamId 与显示信息（与 UE Config 同目录，规避大小写不敏感文件系统冲突）
scripts/                    # check-env / setup-infra / package / start-server / start-stream / start-streams / stop-all
docs/                       # 搭建、运行、排障、验收、标定记录、本设计文档
third_party/                # clone 的 PixelStreamingInfrastructure（不入库）
Build/ logs/                # 产物与日志（不入库）
```

## 10. 风险与缓解

| 风险 | 缓解 |
|---|---|
| UE 5.9 刚发布（2026-12-10）但官方基础设施尚无 UE5.9 分支 | 主版本锁定 UE 5.8 + UE5.8 分支；待官方发布 UE5.9 分支后再评估升级 |
| 笔记本 8GB 显存撑不住 3 路 | 降 Medium 画质档/分辨率/帧率；停在 2 路；必要时上第二台 GPU 节点，代码不改 |
| 纯 C++ 工程无资产导致打包后黑屏或缺失基础几何体 | 打包配置显式 cook 引擎基础几何体目录；M3/M4 验收必须看到真实画面与动画 |
| 索引/防火墙导致内网其他设备连不上 | 部署文档列明 TCP/UDP 端口与内网入站规则；从第二台设备做验收 |
| 开发机无法运行 UE，脚本与编译错误只能在 Windows 暴露 | 每步提供期望输出与失败贴回清单，按问题回传循环快速修正 |
| 笔记本无法访问 Epic/GitHub | 提前确认网络；必要时改用镜像或离线拷贝基础设施仓库 |
| PowerShell 脚本在 macOS 侧无运行环境验证 | 实现阶段尽量在可用时用 pwsh 做语法检查；运行验证以 Windows 步骤为准 |

## 11. 已确认的决策记录

1. 并发要求从 10 路放宽为 2–3 路独立流，硬件不足可上 GPU 集群。
2. 内网浏览器接入；每个用户一路独立流，独立视角与操作。
3. 笔记本（RTX 5060 Ti 8G + 32G）为开发演示机：1 路闭环必须跑通，2–3 路尽力压测。
4. 场景从零开始，占位厂区由 C++ 程序化生成；用户在 Windows 手动执行命令。
5. 平台外围做最小闭环（无登录/排队/后台）。
6. 选定每用户一个独立 UE 实例 + 官方 Pixel Streaming 2 方案；不采用单实例多视角自研、不采用 SFU 主客观看模式。
