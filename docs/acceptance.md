# 验收清单与资源标定

## M4 单路验收（四项全过才算通过）

- [ ] 内网另一台设备浏览器打开 `http://<笔记本内网IP>:8080/` → 工位 1，看到厂区画面且设备顶部持续旋转。
- [ ] 点击画面后：WASD 平移、鼠标转视角、Q/E 升降、Shift 加速均有效。
- [ ] 官方播放器统计面板显示 1280×720、约 30fps、H.264 硬件编码。
- [ ] 关闭浏览器页面后 UE 实例仍在运行（进程仍在），重新打开页面能重连到同一路。

证据记录：截图 + `logs\stream-s1.out.log` 关键行 + 播放器统计面板数字。

## M5 多路验收（2 路、3 路）

- [ ] 两个浏览器分别打开 s1、s2，各自能看到画面。
- [ ] A 浏览器移动相机时，B 浏览器画面视角不受影响（反之亦然）。
- [ ] 三路同样验证（若硬件允许）。

## 资源标定记录

| 路数 | 画质 | 分辨率@帧率 | 各播放器统计帧率 | nvidia-smi 已用显存/总显存 | GPU 利用率 | 系统可用内存 | 是否可接受操作 |
|---|---|---|---|---|---|---|---|
| 1 | Medium | 1280x720@30 | | | | | |
| 2 | Medium | 1280x720@30 | | | | | |
| 2 | Low | 1280x720@30 | | | | | |
| 3 | Low | 1280x720@30 | | | | | |
| 3 | Low | 960x540@24 | | | | | |

结论：单机最多可稳定承载 ____ 路（画质档 ____ / 分辨率 ____）。
若超出本机：按设计文档 6.3 节在第二台 GPU 机器运行同样的打包产物与 `start-stream.ps1 -SignallingUrl ws://<中心机IP>:8888 -StreamId node2-s1`，在 `Config/sessions.json` 增加 `node2-s1` 即可。

## 本机（macOS）静态链路验证 —— 已完成

信号与前端不需要 GPU，已在开发机（macOS）用官方 UE5.8 分支源码复现并验证 M2 的 Web 链路；UE 画面/推流仍需 Windows 笔记本（M3–M5）。

步骤（在 worktree 根目录）：

```bash
git clone --depth 1 --branch UE5.8 https://github.com/EpicGames/PixelStreamingInfrastructure.git third_party/PixelStreamingInfrastructure
cd third_party/PixelStreamingInfrastructure/SignallingWebServer/platform_scripts/bash && ./setup.sh --build
cd ../..
cp ../../../web/index.html ../../../web/app.js ../../../Config/sessions.json www/
node dist/index.js --serve --console_messages verbose --log_config --https_redirect \
  --player_port 8080 --streamer_port 8888 "--http_root=$PWD/www" --homepage player.html
```

实测结果（浏览器 + 日志证据）：

- `http://localhost:8080/` 返回本仓库入口页，渲染 3 个链接：`./player.html?StreamerId=s1` / `s2` / `s3`；`sessions.json`、`player.html` 均 HTTP 200。
- 点击“工位 1”进入官方播放器，URL 为 `player.html?StreamerId=s1`，设置面板显示 Stream ID `s1`（证明 `StreamerId` URL 参数被官方前端读取）；点击画面后显示 `WAITING FOR S1 TO BECOME AVAILABLE.`（无 streamer 时的预期状态）。
- 信令日志 `SignallingWebServer/logs/server-2026-12-16.log`：`New player connection` → `Registered new player` → `config` (protocolVersion 1.3.0) → 周期性 `listStreamers` / `streamerList ids:[]`，证明浏览器到信令的 WebSocket 协议链路通。
- `--homepage player.html` 与 `express.static` 的 `index.html` 并存时，`/` 由静态中间件先命中本仓库入口页；无需改 `start-server.ps1` 参数。
