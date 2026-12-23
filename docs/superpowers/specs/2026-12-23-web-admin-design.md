# Web 后管（开发机配置与调试台）设计

日期：2026-12-23
状态：设计已确认，待实现计划

## 背景与目标

本仓库是 `Ethan-Jan/ue5-pixel-streaming2-single-instance-multistream` 模版：一个 UE 5.9 进程内用官方 Pixel Streaming 2 公共 API 建 N 个 Streamer，每路 `SceneCapture → RenderTarget → VideoProducer` 提供独立视角与独立键鼠，官方插件、信令与前端零改动。当前配置全部是**启动期一次性命令行参数**（`start-instance.ps1` 从 `Config/sessions.json` 生成 `-Factory*`，`FactoryStreamCoordinator::StartSessions()` 只跑一次），Web 侧只有挂在官方 `www/` 下的静态入口页 `web/index.html`。

目标：在开发/构建机上做一个 Web 后管，用于
1. 设置 UE 工程配置（路数、分辨率、帧率、画质、默认地图、相机出生点）；
2. 调试镜头（运行时改某一路 `SceneCapture` 位姿/FOV、复位）；
3. 投放自己的模型资产、切换地图，一键重建并产出交付 exe 包。

最终交付物仍是 `Build/Windows/` 下的 `FactoryCloud.exe` + pak + 官方 wilbur/www；后管本身**不随交付**。

### 非目标

- 不做最终用户可用的网页上传/资产导入流水线（`.fbx`/`.gltf` 的 Interchange 自动导入不进首版）。
- 不做登录/权限/多租户、不做排队与监控后台、不做多节点编排。
- 不改官方 Pixel Streaming 2 插件、wilbur 信令或 `player.js` 前端源码。
- 不做 UE 内嵌 HTTP/WS 控制服务，不新增交付包内的监听端口。
- 不启用 `-AllowPixelStreamingCommands`，不执行来自浏览器的 UE 控制台命令。

## 已确认决策

| 决策 | 内容 | 理由 |
|---|---|---|
| 生效方式 | **混合（C）**：进程级静态项改配置后重启 UE；运行时调试项热生效 | 路数/分辨率/编码参数是进程级，UE 不支持运行中改；镜头/画质/场景开关恰恰需要运行时 |
| 替换场景语义 | **轻版 B**：约定目录投放已导入好的 `.uasset` + 一条重建命令，最后产出 exe 包 | 「快速复制可用」的模版定位；完整上传流水线会把 UAT 构建搬进 Web 服务，且与复制即用相反 |
| 后管位置 | **只在开发/构建机**（有 UE 源码 + UAT），绑 `127.0.0.1`，不交付 | 交付包保持零额外依赖 |
| 控制面方案 | **方案一**：官方便携 Node 管理端 + 复用 PS2 输入协议 `Command=51 [string]` | 零新增 UE 端口、零改官方代码；该消息当前被 `ReadNothing` 空转 |
| 同源方案修正 | 后管页由 admin server 在 8090 提供，以官方 `www/` 为静态根；**不往 `www/` 写文件** | 把后管页拷进 `www/` 会让整个内网 8080 都能打开它；官方 `Config.ts` 的 `rejectUntrustedSignallingUrlParam` 允许同 hostname 任意端口的 `?ss=` |
| 鉴权 | 无登录，靠环回 + 白名单脚本 + 参数数组收敛 | 延续项目的最小闭环 |

官方事实依据（2026-12 核对 UE5.8 分支 / 5.9 文档）：
- [`IPixelStreaming2Module` 5.9 API](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/PixelStreaming2/IPixelStreaming2Module?application_version=5.9)：`CreateStreamer`/`GetStreamerIds`/`StartStreaming`(on all streamers)。
- [Player Page → UE5 通信文档](https://raw.githubusercontent.com/EpicGames/PixelStreamingInfrastructure/master/Frontend/Docs/Communicating%20from%20the%20Player%20Page%20to%20UE5.md)：`emitCommand` 传 JSON 对象；`ConsoleCommand` 是保留字且需 `-AllowPixelStreamingCommands`。
- [`Config.ts` (UE5.8)](https://raw.githubusercontent.com/EpicGames/PixelStreamingInfrastructure/UE5.8/Frontend/library/src/Config/Config.ts)：`TextParameters.SignallingServerUrl = 'ss'`、`OptionParameters.StreamerId = 'StreamerId'`；`?ss=` 只接受与页面同 hostname 的 `ws/wss`（端口不限）。
- [Signalling Protocol](https://github.com/EpicGames/PixelStreamingInfrastructure/blob/master/Common/docs/Protocol.md)：player 消息经 WebRTC 协商后走 DataChannel；`Command=51 [string]` 为该通道上的输入消息。
- `Frontend/implementations/typescript/webpack.base.js`：`output.filename: '[name].js'`、UMD library、`WEBPACK_OUTPUT_PATH` → `SignallingWebServer/www`；`player.ts` 把 `PixelStreaming` 实例挂到 `window.pixelStreaming`，`PixelStreaming.emitCommand` 在 DataChannel 未开时返回 `false`。

## 架构

```mermaid
flowchart LR
  subgraph Browser["开发机浏览器（127.0.0.1）"]
    ADMIN["admin.html / admin.js<br/>（8090 同源虚拟路径）"]
    IFRAME["iframe player.html?StreamerId=&lt;commandStream&gt;&ss=ws://127.0.0.1:8080<br/>window.pixelStreaming"]
    ADMIN -->|"同源直接调用 emitCommand"| IFRAME
  end
  subgraph Dev["开发/构建机（Windows，有 UE 源码 + UAT）"]
    NODE["admin server（便携 Node v22）<br/>127.0.0.1:8090，静态根 = 官方 www/"]
    WILBUR["官方 wilbur + www<br/>8080 / 8888（零改动）"]
    PS["PowerShell 脚本<br/>package / start-instance / stop-all"]
    CFG["Config/sessions.json<br/>唯一配置源"]
    INI["DefaultGame.ini / DefaultEngine.ini"]
    UE["FactoryCloud.exe<br/>Command JSON 分发器"]
    NODE -->|"读写"| CFG
    NODE -->|"写 cook/地图项"| INI
    NODE -->|"触发"| PS
    ADMIN -->|"同源 REST"| NODE
    IFRAME -->|"WebRTC DataChannel"| WILBUR
    WILBUR -->|"Command=51 [string]"| UE
    PS -->|"启动参数 / 重启"| UE
  end
```

### 组件落点

| 文件 | 动作 | 职责 |
|---|---|---|
| `admin/server.mjs` | 新增 | 零依赖 Node ESM（`node:http`/`fs`/`child_process`），静态服务 + REST + 作业锁 |
| `scripts/start-admin.ps1` | 新增 | 用 `setup-infra.ps1` 下载的便携 `node.exe` 启动 admin server，写 `logs/admin.pid` |
| `web/admin.html`、`web/admin.js`、`web/admin.css` | 新增 | 后管页；由 admin server 映射为 `/admin.html` 等虚拟路径 |
| `Source/FactoryCloud/FactoryCommandDispatcher.h`、`Source/FactoryCloud/FactoryCommandDispatcher.cpp` | 新增 | 解析 `Command` 消息 JSON、校验字段、分发 |
| `Source/FactoryCloud/FactoryStreamActor.cpp` | 修改 | `Command` 的 `ReadNothing` 换成分发器调用；`SetupStream` 接收协调器弱引用 |
| `Source/FactoryCloud/FactoryStreamCoordinator.cpp` | 修改 | `ExecuteCommand()`；`spawnPoints`/`lookAt` 从启动参数解析，替换编译期常量 |
| `Source/FactoryCloud/FactoryScene.cpp` | 修改 | `AddShape` 给几何体打 tag，供 `setSceneVisible` 使用 |
| `scripts/start-instance.ps1` | 修改 | 序列化 `spawnPoints`/`lookAt` 到启动参数 |
| `Config/sessions.json` | 修改 | 扩展配置字段（见下） |
| `Config/DefaultGame.ini`、`Config/DefaultEngine.ini` | 修改 | `+DirectoriesToAlwaysCook=(Path="/Game/Assets")`；`+MapsToCook`、`GameDefaultMap` 由重建作业写入 |
| `.gitignore` | 修改 | 排除 `Content/Assets/`（保留 `.gitkeep`） |
| `README.md` | 修改 | 配置说明补齐新字段；写明后管仅本机运行、勿绑 `0.0.0.0` |
| `tests/admin-*.test.mjs`、`tests/startup-args.test.mjs` | 新增/修改 | 见「测试」 |
| `scripts/start-server.ps1`、`web/index.html`、`web/app.js` | **不变** | 入口页与官方 www 保持原样 |

### 三条数据流

1. **静态项（重启生效）**：后管表单 → `PUT /api/config` 写 `Config/sessions.json` → `POST /api/apply` 顺序调 `stop-all.ps1` → `start-server.ps1` → `start-instance.ps1`（参数从配置读），并把 `Config/sessions.json` 重拷到 `www/sessions.json`，避免 8080 入口页读到旧槽位。**注意**：`stop-all.ps1` 同时停掉 `logs/server.pid` 指向的官方 wilbur（8080/8888），而 `start-instance.ps1` 只启动 UE exe、不拉信令；两步之间必须用 `start-server.ps1` 重启信令，否则 streamer 无法注册、iframe 播放器连不上、3 路基线全断、`emitCommand` 重试落空。`/api/rebuild` 打包后的尾部步骤与此完全一致。
2. **运行时项（热生效）**：后管 `iframe.contentWindow.pixelStreaming.emitCommand({...})` → 官方前端编码 `Command=51 [string]` → DataChannel → 信令 → 该路 streamer 的 `InputHandler` → `FactoryCommandDispatcher` → `AFactoryStreamCoordinator::ExecuteCommand()` 按 `streamId` 精确作用于某个 `AFactoryStreamActor`（或全局操作），不中断其他流。
3. **视觉反馈**：iframe 本身就是被调试那路的官方播放器画面，调完镜头立刻看到结果；状态与错误从 `/api/status`（读 `logs/instance.out.log` 的 `[FactoryCommand]` 等行）与 REST 响应读取，不自建状态回传协议。

## 配置模型

`Config/sessions.json` 仍是唯一配置源；`web/index.html` 只读 `streams`，扩字段不破坏入口页。JSON 不支持注释，字段含义写进 README 的「配置说明」。

```json
{
  "server": { "playerPort": 8080, "streamerPort": 8888 },
  "admin": { "port": 8090, "commandStream": "s1" },
  "instance": {
    "streams": 3, "width": 1280, "height": 720, "fps": 30,
    "quality": "Medium", "map": "/Game/Maps/Factory",
    "lookAt": [0, 0, 300]
  },
  "spawnPoints": [
    { "x": -2600, "y": -3400, "z": 1500 },
    { "x": 0, "y": -3800, "z": 1300 },
    { "x": 2600, "y": -3400, "z": 1500 },
    { "x": -3400, "y": 0, "z": 1200 },
    { "x": 3400, "y": 0, "z": 1200 },
    { "x": -2600, "y": 3400, "z": 1500 },
    { "x": 0, "y": 3800, "z": 1300 },
    { "x": 2600, "y": 3400, "z": 1500 }
  ],
  "scene": { "assetsDir": "Content/Assets", "maps": ["/Game/Maps/Factory"] },
  "streams": [
    { "id": "s1", "name": "工位 1", "description": "厂区西侧独立视角" },
    { "id": "s2", "name": "工位 2", "description": "厂区中轴独立视角" },
    { "id": "s3", "name": "工位 3", "description": "厂区东侧独立视角" }
  ]
}
```

| 字段 | 用途 | 生效方式 |
|---|---|---|
| `admin.port`、`admin.commandStream` | admin server 监听端口、后管借用的 player 路 | 重启 admin server |
| `instance.quality`、`instance.lookAt` | 画质档、相机朝向中心 | 重启 UE（`start-instance.ps1` 的 `-FactoryQuality`/`-FactoryLookAt`） |
| `instance.map` | 默认地图（`GameDefaultMap`） | 重新打包（重建并交付）：只由 `/api/rebuild` 写入 `DefaultEngine.ini`；「保存并应用」仅重启 UE，不改默认地图 |
| `instance.streams/width/height/fps` | 既有进程级流参数 | 重启 UE |
| `spawnPoints[]` | 替换 `FactoryStreamCoordinator.cpp` 的编译期常量 | `-FactorySpawnPoints=` 传给 UE |
| `scene.maps[]`、`scene.assetsDir` | 要 cook 的地图清单、资产投放目录 | 重建打包 |
| `server.*`、`streams[]` | 既有端口与工位槽位 | 既有语义不变 |

`start-instance.ps1` 把 `spawnPoints`/`lookAt` 序列化进启动参数；协调器解析并校验（数量 ≥ 路数、数值有限），缺省时回落到现有 8 个默认值，保证未扩展的老配置仍可运行。`instance.quality` 由 `start-instance.ps1` 已有的 `-FactoryQuality` 传递。

## 命令协议

`emitCommand({...})` 的对象由官方前端编码成 `Command=51 [string]`。UE 侧按现有 `KeyDown` 同法用 `FMemoryReader` 读出 `FString`，再 `FJsonSerializer` 解析，交给 `AFactoryStreamCoordinator::ExecuteCommand()`。`FactoryStreamActor::SetupStream()` 接收协调器弱引用，因此从 `admin.commandStream`（默认 s1）收到的命令也能指向 s2/s3。

白名单命令（`cmd` 字段）；未知 `cmd`、未知字段、未知 `streamId`、含官方保留字 `ConsoleCommand` 的对象一律拒绝并记 `[FactoryCommand] ERROR`：

| cmd | 载荷 | 作用 |
|---|---|---|
| `setCamera` | `streamId`, `location`, `rotation`, `fov?` | 设置某工位 `SceneCapture` 位姿与 FOV |
| `resetCamera` | `streamId` | 回到该路配置的出生点 + `lookAt` 朝向 |
| `setQuality` | `quality` = Low/Medium | 复用 `ApplyQuality` 那组 `GEngine->Exec` 画质命令，不动 FPS/分辨率 |
| `setSceneVisible` | `tag` = `Ground`/`Building`/`Tank`/`Machine`/`Conveyor`, `visible` | 按 `FactoryScene.cpp` 打的 tag 开关某类设备/建筑；枚举外 `tag` 返回 `unknown tag` 错误，`web/admin-commands.js` 的 `SCENE_TAGS` 镜像同一枚举 |

分发器假定输入不可信：逐字段类型/范围校验（数值有限、枚举白名单、`streamId` 必须存在于当前槽位），不使用 `emitUIInteraction`、不新增 UE 端口、不引入 UI 交互蓝图。

## REST 接口

`admin/server.mjs` 零依赖 Node ESM，静态根 = `third_party/PixelStreamingInfrastructure/SignallingWebServer/www`（只读），并把 `web/admin.*` 映射成同源的 `/admin.html`、`/admin.js`、`/admin.css` 虚拟路径；不向 `www/` 写文件。

| 接口 | 行为 |
|---|---|
| `GET /api/config` | 读 `Config/sessions.json` |
| `PUT /api/config` | 校验后原子写（临时文件 + rename），保留 2 空格缩进 |
| `GET /api/status` | 读 `logs/instance.out.log`、`logs/signalling.out.log` 尾部，过滤 `[FactoryCommand]`/`[FactoryMultiStream]` |
| `POST /api/apply` | 顺序 `stop-all.ps1` → `start-server.ps1`（恢复官方 wilbur/8080/8888）→ `start-instance.ps1`；重拷 `Config/sessions.json` → `www/sessions.json` |
| `POST /api/rebuild` | 按 `scene.maps[]` 写 `DefaultGame.ini` 的 `+MapsToCook`、`DefaultEngine.ini` 的 `GameDefaultMap` → `package.ps1 -Config Shipping -Map ...` → 与 `POST /api/apply` 同尾（`stop-all.ps1` → `start-server.ps1` → `start-instance.ps1`） |
| `GET /api/job` | 作业状态（running/ok/fail）+ 日志尾部；单一作业锁，同时只跑一个 |
| `GET /api/assets` | 只读列 `Content/Assets/` |

约束：CORS 无跨源需求（页面与 REST 同源 8090）；`child_process.spawn` 用参数数组、不经 shell 拼接、只调白名单脚本；所有路径限定在 repo root 下。PUT 校验项：端口范围、`streams[].id` 唯一、`spawnPoints` 数量 ≥ `instance.streams`、数值有限、`map` 形如 `/Game/...`、拒绝未知顶层字段。

## 后管 UI

`http://127.0.0.1:8090/admin.html`；左侧 iframe 实时预览（被调试那路的官方播放器画面），右侧四分区：

1. **镜头**：下拉选 `streamId`（来自 `streams[]`），X/Y/Z、Pitch/Yaw/FOV 输入 → 「应用」发 `setCamera`、「复位」发 `resetCamera`。`emitCommand` 返回 `false` 时显示「未连接」并轮询重试，不假装成功。
2. **流参数**：`quality` 走运行时 `setQuality`；路数/分辨率/帧率/出生点标为「需应用重启」，默认地图标为「需重建交付」（只有 `/api/rebuild` 写 `GameDefaultMap`），`spawnPoints[]` 8 组坐标可编辑 → 「保存并应用」。镜头位姿/FOV 输入框按选中工位的 `spawnPoints[]` 与 `lookAt` 推导朝向预填，切换工位时刷新，空字段须显式报错而不是当 0。
3. **场景**：`setSceneVisible` 的 tag 开关用 `SCENE_TAGS` 下拉（不能送出枚举外值）；`scene.maps[]` 勾选；`Content/Assets/` 只读清单 + 「重建并交付」按钮。
4. **状态/作业**：`/api/status` 日志尾部、`/api/job` 构建进度与 `Build/Windows/` 产物路径。

iframe 的 URL 由 `admin.commandStream` 与 `server.playerPort` 生成：`./player.html?StreamerId=<commandStream>&ss=ws://127.0.0.1:<playerPort>`。不引入前端框架；样式朴素够用。

## 资产投放与重建流程

1. `Content/Assets/` 为约定投放目录，放**用户已导入好的 `.uasset`**；加入 `.gitignore` 并保留 `Content/Assets/.gitkeep` 说明。`Config/DefaultGame.ini` 在既有 `+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")` 之后追加 `+DirectoriesToAlwaysCook=(Path="/Game/Assets")`，让未被地图直接引用的资产也进包。
2. 换地图：把自己的 `Content/Maps/<X>.umap` 放进工程，在后管 `scene.maps[]` 勾选；重建时 admin server 把清单写进 `+MapsToCook` 并同步 `DefaultEngine.ini` 的 `GameDefaultMap`，再调 `package.ps1 -Config Shipping -Map ...`。`.umap` 里 `/Script/FactoryCloud` 引用不变，模块名保持。
3. 后管「资产」页只读列出 `Content/Assets/` 内容 + 「重建并交付」按钮 → 顺序：写配置 → `package.ps1` → `stop-all.ps1` → `start-server.ps1` → `start-instance.ps1` → 返回 `Build/Windows/` 路径；构建期间 `/api/job` 轮询日志（PowerShell/UAT 的 stdout+stderr 都进作业日志，不落 `logs/admin.err.log`）。
4. `scripts/create-factory-map.py` 仍只用于重建占位预览关卡，不参与用户地图。

边界：`.fbx`/`.gltf` 原始格式的自动导入（Interchange / `UnrealEditor-Cmd`）不进首版。

## 错误处理

- 配置校验失败 → 400 + 字段错误，不落盘。
- 脚本/UAT 失败 → 作业 fail + stderr 尾部；**不删旧 `Build/Windows/`**，`Build/exe-path.txt` 只在成功后更新（沿用 `package.ps1` 现有行为）。
- 命令非法 → UE 侧 `[FactoryCommand] ERROR`，后管状态区可见；不开 `-AllowPixelStreamingCommands`。
- UE 未运行 / DataChannel 未开 → `emitCommand` 返回 `false`，UI 重试并提示「未连接」。
- 既有错误口径不变：PS2 30s 未就绪、`CreateStreamer` 失败、端口占用、pid 文件进程名校验、UE 安装目录注册表发现失败。

## 测试

macOS 侧（`node --test tests/`）：
- `tests/admin-config.test.mjs`：PUT 校验（非法端口、重复 id、`spawnPoints` 数量不足、非数值、未知字段）、原子写与格式。
- `tests/admin-api.test.mjs`：临时目录起 server，测 GET/PUT/status/作业锁，并用注入的 recording `runScript` 断言 `/api/apply` 与 `/api/rebuild` 步骤表都是 `start-server.ps1` → `start-instance.ps1`；不触碰真实 repo。
- `tests/admin-command.test.mjs`：4 个 cmd 的载荷序列化、白名单拒绝（未知 cmd、保留字 `ConsoleCommand`、未知 `streamId`）。
- `tests/startup-args.test.mjs`：追加 `-FactorySpawnPoints`/`lookAt` 契约断言。
- 静态检查沿用：`.ps1` BOM + UTF-8、JSON 可解析、INI 结构。

Windows 侧手工验收（用户执行并贴日志，助手按日志修）：起 admin server → 后管调镜头看 iframe 实时变化 → 改 `spawnPoints` 应用重启 → 投放一个 `.uasset` 后重建 → 确认 `Build/Windows/` 与 3 路流仍正常。UE C++ 语法/编译、PowerShell 5.1 运行、UAT 打包只能在这侧暴露；不声称已在 macOS 编译通过。

## 交付影响与风险

- **交付物不变**：`Build/Windows/` = 纯 UE 打包 + 官方 wilbur/www；`admin/`、后管页、8090 端口只在开发机。
- 交付包内 UE 侧多一处变化：`Command` 的 `ReadNothing` 变成 JSON 分发器，因此打包 exe 里多了一条只接受白名单命令的输入面。内网任何能连到该 streamer 的 player 都能发 `Command`，故分发器必须假定输入不可信、逐字段校验，拒绝任意 JSON 与保留字。
- 特权面集中在 admin server（写配置、调 UAT、杀/起进程）。虽无鉴权，靠 `127.0.0.1` 环回 + 白名单脚本 + 参数数组收敛；这是本模版第一次引入「能触发构建」的本地服务，README 必须写明「仅在本机运行，勿绑 0.0.0.0」。
- 更高路数（>3）未测；消费级 N 卡 NVENC 并发会话上限仍是硬边界。
- 未取到/待 Windows 验证：`FMemoryReader << FString` 对官方 `Command=51 [string]` 载荷的编码细节、`www/` 生成物中的实际文件名与相对路径（webpack 配置已核实为 `[name].js`，但由 `setup.bat --build` 生成后确认）。

## 决策记录

- 第 1 节曾计划把 `admin.html|js|css` 追加进 `start-server.ps1` 的 Copy-Item 列表；第 3 节依据官方 `Config.ts` 的 `?ss=` 同源校验改为「admin server 以 `www/` 为静态根 + 虚拟路径」，该 Copy-Item 扩展已撤销，本 spec 只保留修正后方案。
- 否决方案二（UE 内嵌 HTTP/WS 控制服务）：会让控制服务进交付 exe；否决方案三（配置文件轮询）：不实时、无 ack。
- 否决完整 B（网页上传 + 自动导入 + 自动打包）：与「快速复制可用」冲突，且需把 UAT 流水线做成带特权的服务。
