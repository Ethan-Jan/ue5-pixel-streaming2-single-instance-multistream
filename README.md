# UE5 数字厂区云渲染

内网浏览器多路独立流（每用户一个独立 UE 5.8 实例 + 官方 Pixel Streaming 2 基础设施）。目标并发 2–3 路，可零改代码水平扩展到 GPU 集群；平台外围为最小闭环（无登录/排队/后台）。

## 文档

- 设计文档：`docs/superpowers/specs/2026-12-16-ue5-cloud-rendering-design.md`
- 实现计划：`docs/superpowers/plans/2026-12-16-ue5-cloud-rendering.md`
- Windows 搭建（M1–M3）：`docs/windows-setup.md`
- 运行与排障（M4–M5）：`docs/run-and-troubleshoot.md`
- 验收与标定：`docs/acceptance.md`

## 仓库结构

- `FactoryCloud.uproject` / `Source/` / `Config/`：纯 C++ UE 5.8 工程（占位厂区、相机漫游、画质参数）
- `scripts/`：环境检查、基础设施安装、打包、信令与多路实例启停
- `web/` + `Config/sessions.json`：极简入口页与会话配置
- `third_party/`、`Build/`、`logs/`：本机生成，不入库

## macOS 侧单测

```bash
node --test tests/
```
