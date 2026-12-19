# UE5 数字厂区云渲染

**一个 UE 5.9 实例**（也兼容 5.8）用官方 Pixel Streaming 2 公共 API 提供多路独立视角与独立操作（每路一个 SceneCapture + VideoProducer + Streamer）。目标 2–3 路，内网浏览器接入，官方信令/前端零改动；平台外围为最小闭环（无登录/排队/后台）。厂区 World 共享，相机/操作每路独立。浏览器链接使用的 StreamId 来自 `Config/sessions.json`，由 `scripts/start-instance.ps1` 通过 `-FactoryStreamIds` 传给 UE；UE 不再自行生成 ID。

## 文档

- 设计文档：`docs/superpowers/specs/2026-12-16-ue5-cloud-rendering-design.md`
- 实现计划：`docs/superpowers/plans/2026-12-16-ue5-cloud-rendering.md`
- Windows 搭建（M1–M3）：`docs/windows-setup.md`
- 运行与排障（M4–M5）：`docs/run-and-troubleshoot.md`
- 验收与标定：`docs/acceptance.md`

## 仓库结构

- `FactoryCloud.uproject` / `Source/` / `Config/`：纯 C++ UE 5.9 工程（共享厂区场景、单实例多路会话、画质参数）
- `scripts/`：环境检查、基础设施安装、打包、信令与单实例启停
- `web/` + `Config/sessions.json`：极简入口页与工位槽位配置
- `third_party/`、`Build/`、`logs/`：本机生成，不入库

## macOS 侧测试

```bash
node --test tests/
```
