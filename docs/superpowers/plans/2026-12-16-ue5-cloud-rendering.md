# UE5 数字厂区云渲染 Implementation Plan（单 UE 实例多路独立流）

> 本计划取代同文件早期「每用户一个 UE 实例」版本。执行方式：主会话在 worktree 内直接实现；Windows 侧由用户手动执行 M1–M5。

**Goal**：一个 UE 5.8 打包进程用官方 Pixel Streaming 2 公共 API 提供 2–3 路独立视角/独立操作，内网浏览器接入，官方信令/前端零改动。

**Architecture**：`AFactoryStreamCoordinator` 等 PS2 模块就绪后删默认 streamer，按 `-FactoryStreams=N` 建 N 个 `AFactoryStreamActor`；每路 `USceneCaptureComponent2D` + RenderTarget + `CreateVideoProducer()` + `CreateStreamer(sN)`；每帧 `PushFrame(FPixelCaptureInputFrameRHI)`；默认输入 handler 注册自定义 message handlers 分流键鼠；共享 `AFactorySceneActor` 厂区 World。

## Task 1（已完成）仓库基础
`package.json`、`Config/sessions.json`、`web/app.js`、`web/index.html`、`tests/app.test.mjs`、`tests/protocol.test.mjs`、`tests/index.js`。`node --test tests/` PASS。

## Task 2（已完成）UE 工程骨架
`PS2MultiStream.uproject`（`PixelStreaming2` 插件）、Target/Build.cs、`Config/DefaultEngine.ini`、`Config/DefaultGame.ini`、`Content/Maps/.gitkeep`。

## Task 3（已完成）单实例多路 C++
- `FactoryStreamActor.h/.cpp`：一路工位（RT、SceneCapture、streamer、producer、输入 handler、Tick 推帧与相机移动）。
- `FactoryStreamCoordinator.h/.cpp`：轮询 `IsReady()` → 删默认 streamer → 建 N 路。
- `FactoryGameMode.cpp`：StartPlay 生成场景、协调器、双动态光，应用画质/帧率参数。
- `FactoryScene.h/.cpp`：程序化丰富厂区 + 共享动画（旋转设备、滑动托盘）。

## Task 4（已完成）脚本与配置
- `scripts/start-instance.ps1`：启动**一个** UE 进程，参数 `-FactoryStreams/-FactorySignallingURL/-FactoryResX/-FactoryResY/-FactoryFps/-FactoryQuality`，写 `logs/instance.pid`。
- `scripts/stop-all.ps1`：停 `instance.pid` + `server.pid`。
- `Config/sessions.json` 增加 `instance` 默认块与槽位 description。

## Task 5（已完成）文档
spec、本计划、`docs/windows-setup.md`、`docs/run-and-troubleshoot.md`、`docs/acceptance.md`、`README.md` 全部改写为单实例架构；旧多实例表述删除。

## Task 6（待 Windows 执行）M1–M5 与标定迭代
用户按文档执行，贴回输出/日志；主会话按日志修 C++/脚本，最后把实测数据写入 `docs/acceptance.md`。

## 验证约定
- macOS 侧：`node --test tests/`、静态一致性检查、无旧术语残留、`.ps1` 纯 ASCII、文档引用路径存在。
- Windows 侧：M1 环境 → M2 信令/前端 → M3 编译打包 → M4 单进程 3 路四项验收 → M5 资源标定。C++ 编译/推流结论只以 Windows 实测为准。
