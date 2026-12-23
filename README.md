# UE5 Pixel Streaming 2 — Single-Instance Multi-Stream Template

**一个 UE 5.9 进程渲染多路独立视频流**的最小模版（也兼容 5.8）：每个浏览器工位有独立的 `SceneCapture → RenderTarget → VideoProducer → Streamer` 与独立键鼠输入，共享同一个厂区 World。用官方 Pixel Streaming 2 公共 API 实现，**零 fork、官方信令/前端零改动**。

Keywords: Unreal Engine 5, UE5, Pixel Streaming 2, PS2, single instance, one process, multi-stream, multiple independent streams, independent views, WebRTC, H.264, template, cloud rendering, digital factory.

## 它演示什么

官方 Pixel Streaming 的定位是 1 application per player，SFU / Multiple Player Endpoints 则是「一路画面、多人观看」。本模版演示第三条路：在**单个进程内**用 `CreateStreamer`、`CreateVideoProducerRenderTarget`、每路 `RegisterMessageHandler` 建 N 路独立视角，既不为每个用户再起一个 UE 实例，也不是「主角 + 观众」。厂区资产与动画只加载一份，相机与输入按 StreamId 隔离。

入口页 `?StreamerId=sN` 的槽位由 `Config/sessions.json` 提供，经 `scripts/start-instance.ps1` 的 `-FactoryStreamIds` 传给 UE（UE 不自行生成 ID）。平台外围是最小闭环：无登录、无排队、无后台。

## 官方原生支持 vs 开箱默认

容易混淆的一点：**多 Streamer 是 PS2 公开、有文档的原生 API；「多路各自能控制单实例」不是开箱默认行为。**

[`IPixelStreaming2Module`（5.9 官方文档）](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/PixelStreaming2/IPixelStreaming2Module?application_version=5.9) 提供了 `CreateStreamer(StreamerId, Type)`、`GetStreamerIds()`、`FindStreamer`、`DeleteStreamer`、`ForEachStreamer`，`StartStreaming()` 的说明即 "Starts streaming on all streamers"；另有 `IPixelStreaming2StreamerFactory` 用于按标识创建自定义 streamer。模块以 `TWeakPtr` 保存 streamer，**生命周期由调用方持有**——Epic 论坛 [Add streamer in PixelStreaming2](https://forums.unrealengine.com/t/add-streamer-in-pixel-streaming2/2596458) 的实测结论就是「streamer 不能是局部变量」。本模版在 `Source/FactoryCloud/FactoryStreamActor.h` 用 Actor 成员的 `TSharedPtr` 持有它。

但**默认只建一个 `DefaultStreamer`**，视频源是主 viewport，输入映射到本地 PlayerController；官方口径是 1 application per player，多玩家连同一实例指的是共享同一画面/控制，没有「按 streamer 把键鼠隔离到不同相机」的现成模型。

| 官方默认给的 | 本模版补上的 |
|---|---|
| 1 个 `DefaultStreamer` + 主 viewport 视频源 | `FactoryStreamCoordinator.cpp` 删默认 streamer，按 `-FactoryStreamIds` 建 N 个并长期持有 |
| `CreateStreamer` / `SetVideoProducer` 等原语 | `FactoryStreamActor.cpp` 的 `SetupStream`：每路 `SceneCapture` → RT → `CreateVideoProducerRenderTarget` → `SetVideoProducer` → `SetStreamFPS` → `StartStreaming` |
| 默认 InputHandler → 本地 viewport | `FactoryStreamActor.cpp` 覆盖 `RegisterMessageHandler`，按官方小端协议解包，只驱动本路 Yaw/Pitch/PressedKeys，其余消息吞掉 |
| 无 | 参数校验、8 个出生点、30s 就绪超时、`Destroyed()` 清理、槽位配置与 `?StreamerId=` 入口页 |

因此不需要二开插件：改动全部在自己的工程模块里，官方插件、wilbur 信令与前端播放器保持原版。

## 实测结果

2026-12-19 · Windows / UE 5.9 / RTX 5060 Laptop 8G：单进程稳定 **3 路 1280×720@30 Medium**，显存约 2.7–3.4 GB / 8151 MiB、GPU 49–67%；三路画面、输入隔离与重连证据见 `docs/acceptance.md`。

## 快速开始（Windows，PowerShell 5.1）

```powershell
.\scripts\check-env.ps1        # M1 环境
.\scripts\setup-infra.ps1      # M2 官方 UE5.8 分支基础设施
.\scripts\start-server.ps1     # 信令 + 入口页，http://localhost:8080/
.\scripts\package.ps1 -Config Shipping   # M3 打包
.\scripts\start-instance.ps1 -Streams 3  # 一个 UE 进程、3 路独立流
```

详细步骤：`docs/windows-setup.md`（M1–M3）、`docs/run-and-troubleshoot.md`（M4–M5）、`docs/acceptance.md`（验收与标定）。

## 工程名与模块名

工程文件为 `PS2MultiStream.uproject`；C++ 模块与打包产物仍叫 `FactoryCloud`（`Source/FactoryCloud/`、`FactoryCloud.exe`）。原因：`Content/Maps/Factory.umap` 以长度前缀形式内嵌 `/Script/FactoryCloud`，改模块名必须先在 Windows 用 `scripts/create-factory-map.py` 重建地图；为保持仓库开箱即用，模版保留该模块名。

## 仓库结构

- `PS2MultiStream.uproject` / `Source/` / `Config/`：纯 C++ UE 5.9 工程（共享厂区场景、单实例多路会话、画质参数）
- `scripts/`：环境检查、官方基础设施安装、打包、信令与单实例启停
- `web/` + `Config/sessions.json`：极简入口页与工位槽位配置
- `Content/Maps/Factory.umap`：编辑器预览关卡
- `third_party/`、`Build/`、`logs/`：本机生成，不入库

## 开发机（macOS）测试

```bash
node --test tests/
```

## 配置说明

JSON 配置不支持注释（严格 JSON 会被 `jq` 与 PowerShell `ConvertFrom-Json` 直接解析），因此字段含义集中在这里：

- `PS2MultiStream.uproject`：`EngineAssociation` 指定 UE 版本，`Modules` 声明 C++ 模块，`Plugins` 启用官方 `PixelStreaming2`。
- `Config/sessions.json`：`server.playerPort`（浏览器 HTTP/WS，8080）、`server.streamerPort`（UE 实例连接，8888）；`instance` 给出默认路数/分辨率/帧率；`streams` 是工位槽位（id/name/description），入口页与 `-FactoryStreamIds` 都取自这里。
- `Config/DefaultEngine.ini`：默认地图、GameMode 与渲染开关；`Config/DefaultGame.ini`：包名与 cook 目录。
- `package.json`：仅用于 macOS 侧运行 `node --test tests/`。
- `admin.port` / `admin.commandStream`：后管 REST 端口与借用的 player 路。
- `instance.quality` / `instance.map` / `instance.lookAt`：画质档、默认地图、相机朝向中心。画质与朝向随 `start-instance.ps1` 启动参数重启 UE 生效；`instance.map` 只在「重建并交付」时由 `/api/rebuild` 写入 `Config/DefaultEngine.ini` 的 `GameDefaultMap`，「保存并应用」重启不改默认地图。
- `spawnPoints[]`：8 组相机出生点，替换 UE 侧编译期常量。
- `scene.maps[]` / `scene.assetsDir`：要 cook 的地图清单、资产投放目录。

其余代码与配置（`.cs`/`.cpp`/`.h`/`.ps1`/`.py`/`.js`/`.ini`/`.gitignore`）均带中文注释；`.ps1` 采用带 UTF-8 BOM 的编码，保证 Windows PowerShell 5.1 正确读取中文。

## 开发机后管

后管只在**开发/构建机**运行，不进交付包：

```powershell
.\scripts\setup-infra.ps1
.\scripts\start-server.ps1
.\scripts\start-admin.ps1
```

打开 `http://127.0.0.1:8090/admin.html`。左侧 iframe 是被调试工位的官方播放器画面，右侧可调镜头、画质、场景开关、出生点、地图清单，并查状态与作业进度（构建/PowerShell/UAT 的 stdout+stderr 在 `#job` / `GET /api/job`）。静态项（路数/分辨率/帧率/出生点）点「保存并应用」会按 `stop-all.ps1` → `start-server.ps1` → `start-instance.ps1` 重启官方信令与 UE；默认地图只在「重建并交付」生效（写 `GameDefaultMap`）。运行时项通过官方 `emitCommand` 的 `Command=51` 消息热生效。

换场景/模型：把**已在 UE 编辑器里导入好的 `.uasset`** 放进 `Content/Assets/`，把自己的 `.umap` 放进 `Content/Maps/`，在后管勾选 `scene.maps[]` 后点「重建并交付」；作业会写 cook 清单与默认地图、调 `package.ps1`、重启实例，产物仍在 `Build/Windows/`。`.fbx`/`.gltf` 原始格式的自动导入不在首版范围。

> 安全：admin server 只绑 `127.0.0.1`，能写配置、调 UAT、杀/起进程且无鉴权，**勿绑 `0.0.0.0`**，也不要把它部署到交付机器。UE 侧命令分发器只接受白名单 JSON，拒绝官方保留字 `ConsoleCommand`，不启用 `-AllowPixelStreamingCommands`。

## 文档

- 设计文档：`docs/superpowers/specs/2026-12-16-ue5-cloud-rendering-design.md`
- 实现计划：`docs/superpowers/plans/2026-12-16-ue5-cloud-rendering.md`

## License

MIT（见 `LICENSE`）。
