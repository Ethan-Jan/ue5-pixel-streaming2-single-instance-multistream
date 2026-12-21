# UE5 数字厂区云渲染设计（单 UE 实例多路独立流）

**日期**：2026-12-16（同日修订：架构由「每用户一个 UE 实例」改为「单 UE 实例多路独立流」）
**状态**：已批准；已实现，并在 Windows / UE 5.9 完成 M1–M5 实测（2026-12-19）

## 1. 背景与目标

内网浏览器接入的数字厂区云渲染。核心要求：

- **多个用户共用一个 UE 实例**，各自有独立视角与独立操作，不是「一个主角多个观众」。
- 目标并发 **2–3 路**（原 10 路已放宽），硬件不够可上 GPU 集群。
- 共享同一个厂区 World：设备动画与场景状态全实例共享；相机/视角/漫游每路独立。
- 平台外围最小闭环：无登录、无排队、无管理后台。
- 开发机（macOS）写代码与静态验证；真实编译/打包/推流在用户的 Windows 笔记本（RTX 5060 Ti 8G + 32G）手动执行。

## 2. 方案选择

**选定：项目内 C++ 模块 + Pixel Streaming 2 公共 API 多 Streamer，零 fork。工程为 UE 5.9（API 按 5.8 官方文档核对，官方基础设施用 UE5.8 分支）。**

实际使用的官方 API（详见 `ue5-ps2-single-instance-multistream-api` 技能）：
- `IPixelStreaming2Module`：`Get()`、`IsReady()`、`GetStreamerIds()`、`DeleteStreamer`、`CreateStreamer(StreamerId, TOptional<FString>)`、`FindStreamer`、`GetDefaultConnectionURL()`。
- `IPixelStreaming2Streamer`：`SetVideoProducer`、`GetInputHandler`、`SetConnectionURL`、`SetStreamFPS`、`StartStreaming`、`StopStreaming`。
- `UE::PixelStreaming2::CreateVideoProducerRenderTarget(RenderTarget)`（`PixelStreaming2VideoProducers.h`）：把 RenderTarget 直接绑定为视频源，编码帧由该 producer 自行供给；初版设计中的 `IPixelStreaming2VideoProducer::PushFrame` + `FPixelCaptureInputFrameRHI` 未使用。
- `IPixelStreaming2InputHandler::RegisterMessageHandler(MessageType, MessageHandlerFn)`；`MessageHandlerFn = TFunction<void(FString, FMemoryReader)>`。

**否决方案**：
- fork 引擎 PS2 插件：需 UE 源码编译、升级跟合并，成本高。
- 官方 Multiple Player Endpoints / SFU：同一路画面 + 不同页面控制权限，不满足独立视角。
- 每用户一个 UE 实例（上一版方案）：被用户否决，资产与进程线性增长。

## 3. 架构

```mermaid
flowchart LR
  subgraph UE["一个 UE 5.9 打包进程"]
    W["共享厂区 World<br/>厂房/道路/设备/传送带动画"]
    S1["s1: SceneCapture + RT + VideoProducer + Streamer"]
    S2["s2: SceneCapture + RT + VideoProducer + Streamer"]
    S3["s3: SceneCapture + RT + VideoProducer + Streamer"]
    C["FactoryStreamCoordinator<br/>轮询 IsReady 后建 N 路"]
    W --> S1 & S2 & S3
    C --> S1 & S2 & S3
  end
  SIG["官方 Signalling Server (wilbur)<br/>streamer 8888 / player 8080"]
  B1["浏览器 1 ?StreamerId=s1"]
  B2["浏览器 2 ?StreamerId=s2"]
  B3["浏览器 3 ?StreamerId=s3"]
  S1 & S2 & S3 -->|"N 条独立 WS(streamer) + WebRTC"| SIG
  SIG --> B1 & B2 & B3
  B1 & B2 & B3 -->|"官方前端输入协议 (小端)"| S1 & S2 & S3
```

- 一个 UE 进程以 s1/s2/s3 三个不同 StreamId 连接同一信令端口；官方前端 `?StreamerId=<id>` 各订阅一路。官方 `PixelStreamingInfrastructure` 源码零改动。
- 每路 `USceneCaptureComponent2D`（`SCS_FinalColorLDR`、`bCaptureEveryFrame=true`）把画面写进该路独立的 `UTextureRenderTarget2D`；`CreateVideoProducerRenderTarget` 把 RT 绑定到该路 streamer，由 PS2 管线做 H.264 编码与 WebRTC 发送，`SetStreamFPS` 控制帧率上限。
- 每路 streamer 的默认 `IPixelStreaming2InputHandler` 注册自定义 handler，覆盖 KeyDown/KeyUp/MouseMove 等消息，把该浏览器的输入只路由到该路相机；其余键鼠消息注册空 handler 以免落到本地 viewport。

### 官方前端输入协议（本地官方 UE5.8 分支源码核对）

`Frontend/library/src/UeInstanceMessage/StreamMessageController.ts`：
- KeyDown=60 `[uint8 keyCode, uint8 isRepeat]`；KeyUp=61 `[uint8]`；KeyPress=62 `[uint16]`。
- MouseMove=74 `[uint16 x, uint16 y, int16 deltaX, int16 deltaY]`；MouseDown/Up=72/73；MouseWheel=75；MouseDouble=76。
- `SendMessageController.ts` 用 `DataView.setUint16/setInt16(..., true)`，首字节为消息 ID → **小端**。
- 键码为 JS legacy keyCode（`CodeToKeyCode` / `SpecialKeyCodes`）：W87 A65 S83 D68 Q81 E69 Shift16 右Shift253。
- 操作：WASD 平移、鼠标转视角、Q/E 升降、Shift 加速。

## 4. 模块设计

### 4.1 UE 工程（`PS2MultiStream.uproject`，纯 C++，模块 `FactoryCloud`）

- 启用 `PixelStreaming2` 插件；`FactoryCloud.Build.cs` 依赖 `PixelStreaming2`/`PixelStreaming2Core`/`PixelStreaming2Input`/`PixelCapture`/`RHI`/`RenderCore`/`Slate*` 等。
- 配置：`Config/DefaultEngine.ini` 默认地图 `/Game/Maps/Factory`、GameMode `/Script/FactoryCloud.FactoryGameMode`、关 VSync；`Config/DefaultGame.ini` cook `/Game/Maps/Factory` + `/Engine/BasicShapes`。
- `Content/Maps/Factory.umap` 已入库，由 `scripts/create-factory-map.py`（`UnrealEditor-Cmd -run=pythonscript`）生成：放置 `AFactorySceneActor` 与两盏平行光后保存关卡。`AFactorySceneActor::OnConstruction` 在 `WITH_EDITOR` 下调用 `BuildScene()`，因此编辑器里 Play 前即可看到厂区。
- `AFactorySceneActor`：程序化生成共享厂区（地面、十字道路、5 栋厂房、3 储罐、6 台带旋转顶部设备、2 条带滑动托盘的传送带），用 `UMaterialInstanceDynamic` 做颜色区分；Tick 驱动旋转/往复动画，所有工位看到同一状态。
- `AFactoryGameMode`：StartPlay 应用画质/帧率参数（`FactoryQuality`、`FactoryFps`），生成场景、协调器与两盏动态平行光；本地 pawn 不产出画面。
- `AFactoryStreamCoordinator`：Tick 轮询 `FModuleManager::IsModuleLoaded("PixelStreaming2")` 与 `IPixelStreaming2Module::IsReady()`（30 秒未就绪报错）；就绪后枚举 `GetStreamerIds()` 删除启动自带 streamer，按 `-FactoryStreams=N`（Clamp 1–8）与 `-FactoryStreamIds=s1,s2,s3`（数量/唯一性/字符校验）创建 N 个 `AFactoryStreamActor`，各给不同出生点/朝向，参数 `-FactorySignallingURL`（缺省 `GetDefaultConnectionURL()`）、`-FactoryResX/-FactoryResY`、`-FactoryFps`。
- `AFactoryStreamActor`：一路工位。创建 RT、`USceneCaptureComponent2D`、`CreateStreamer`、`CreateVideoProducerRenderTarget`，注册输入 handler（KeyDown/KeyUp/MouseMove 覆盖，其余空 handler）；Tick 只做 `MoveCamera`；Destroyed 时 `StopStreaming` 并 `DeleteStreamer`。

### 4.2 信令与前端

- 官方 `SignallingWebServer`（Node，UE5.8 分支）与官方前端播放器，零改动；本项目只提供极简入口页 `web/index.html` + `Config/sessions.json`。
- 端口：`player_port=8080`、`streamer_port=8888`；信令 TCP，媒体 UDP（内网直连，无需 TURN/SFU）。
- `Config/sessions.json`：`server` 端口、`instance` 默认路数/分辨率/帧率、`streams` 工位槽位（id/name/description）。入口页渲染 `./player.html?StreamerId=<id>` 链接。
- 一人一路约定；同一 StreamId 多人打开会共享该路视频（官方行为）。

### 4.3 脚本与配置

- `scripts/start-server.ps1`：启动 wilbur，拷贝入口页进 `www`，写 `logs/server.pid`。
- `scripts/start-instance.ps1`：**启动一个 UE 进程**，传 `-FactoryStreams` 等参数，写 `logs/instance.pid`；从 `Config/sessions.json` 取默认路数/分辨率/帧率，校验不超过已配置槽位数。
- `scripts/stop-all.ps1`：按 pid 文件停 UE 实例与信令（进程名校验后 kill）。
- `scripts/check-env.ps1`、`scripts/setup-infra.ps1`、`scripts/package.ps1`：环境检查、官方基础设施安装、UAT 打包。
- `logs/`、`Build/`、`third_party/` 不入库；PowerShell 脚本保持纯 ASCII（PS 5.1 无 BOM UTF-8 中文会乱码）。

## 5. 错误处理

- 脚本失败即停，打印 `ERROR: ...` 并非零退出，不静默重试。
- UE 侧：PS2 模块未就绪则等待（30 秒超时报错）；`CreateStreamer`/`CreateVideoProducerRenderTarget`/输入 handler 缺失时 `UE_LOG(Error)` 明确指明 StreamId，并回收已创建的 streamer/producer。
- 信令/播放器：无对应 streamer 时官方前端显示等待（本机 macOS 已实测 `WAITING FOR S1 TO BECOME AVAILABLE.`）；排障表列出日志位置与常见原因。
- 资源不足：降 `-Quality Low` / 减小 `-ResX/-ResY/-Fps` / 减少 `-Streams`；`docs/acceptance.md` 记录标定数据决定是否扩 GPU 节点。

## 6. 验收

- M1 `check-env.ps1` 全 PASS；M2 信令 + 前端内网可访问（macOS 已等效验证）；M3 UE 编译打包成功；M4 单进程 3 路：**3 个浏览器各自视角、各自操作互不影响；共享场景动画所有工位可见；播放器统计 1280×720/30fps/H.264；刷新可重连**；M5 显存/内存/GPU 利用率标定。
- 以上 M1–M5 已于 2026-12-19 在 Windows / UE 5.9 / RTX 5060 Laptop 8G 实测通过，证据与资源数据见 `docs/acceptance.md`（3 路 1280×720@30 Medium 稳定，显存约 2.7–3.4 GB / 8151 MiB，GPU 49–67%）。
- macOS 侧可验证：`node --test tests/`（入口页逻辑 + 官方输入协议字节布局 + 启动参数）、脚本/配置静态检查、官方信令/前端链路（已实测）。macOS 未安装 UE，C++ 编译与真机推流在 Windows 完成。

## 7. 风险与缓解

| 风险 | 缓解 |
|---|---|
| PS2 公共 API 在 Windows 安装版引擎中的头文件/签名差异 | API 按 5.8 官方文档核对，并在 UE 5.9 / Windows 安装版引擎完成编译与 M4 实测；`3f59b34` 已按实际签名加固 |
| 消费级 N 卡 NVENC 并发编码会话约 8 路上限 | 目标 2–3 路，M5 实测 3 路稳定；更高路数未测试，按 `docs/run-and-troubleshoot.md` 的集群扩展方式增加 GPU 节点/实例 |
| 共享 World 下业务状态互相影响 | 这是本方案语义（用户选 A：共享厂区世界），文档明确写清 |
| 一个进程崩溃影响所有工位 | 已知故障域；后续按需引入监督进程，不在本期最小闭环范围 |
| macOS 27 未安装 UE，无法编译验证 | Windows 手动 M1–M5 + 日志回传修错循环；已完成并留证于 `docs/acceptance.md` |
