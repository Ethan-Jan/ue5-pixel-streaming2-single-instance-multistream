# 运行与排障（M4–M5）

## 启动顺序

```powershell
.\scripts\start-server.ps1
.\scripts\start-instance.ps1 -Streams 3 -Quality Medium
```

一个 UE 进程即提供 3 路独立流（s1/s2/s3）。浏览器访问 `http://<笔记本内网IP>:8080/`，不同用户各点一个工位；在另一台内网设备上验证。

低配档（显存不足时）：

```powershell
.\scripts\start-instance.ps1 -Streams 2 -Quality Low -ResX 960 -ResY 540 -Fps 24
```

集群扩展：把同一份打包产物放到第二台 GPU 机器，用 `-SignallingUrl ws://<中心机IP>:8888` 启动另一个实例；中心信令不变。每个实例必须使用自己的 `Config/sessions.json` 槽位 ID（例如 `node2-s1`），并通过 `-FactoryStreamIds` 传给 UE；`start-instance.ps1` 会自动转发当前配置中的 ID。同一信令服务器上的 StreamId 必须全局唯一，否则后注册的实例会冲突。

停止：`.\scripts\stop-all.ps1`。

## 防火墙（以管理员 PowerShell 执行，一次即可）

```powershell
New-NetFirewallRule -DisplayName "UE5 Cloud Rendering TCP" -Direction Inbound -Protocol TCP -LocalPort 8080,8888 -Action Allow -Profile Private
New-NetFirewallRule -DisplayName "UE5 Cloud Rendering UDP" -Direction Inbound -Protocol UDP -Program "<打包后 FactoryCloud.exe 的完整路径>" -Action Allow -Profile Private
```

注：把 `<...>` 替换为 `Build\exe-path.txt` 中的实际路径。

## 一人一路约定

每个用户分配一个不同的 StreamId（s1/s2/s3）。同一 StreamId 多人打开会共享该路视频（官方信令行为）。厂区 World 是共享的：设备动画对所有人可见，但每个工位的相机视角与操作互不影响。

## 排障表

| 症状 | 可能原因 | 处理 |
|---|---|---|
| 入口页打不开 | 服务未启动 / 端口被占用 | 看 `logs\signalling.out.log`、`logs\signalling.err.log`；`Test-NetConnection 127.0.0.1 -Port 8080` |
| 播放器一直等待某路流 | UE 进程未启动或该 StreamId 不存在 | 看 `logs\instance.out.log` 是否出现 `[FactoryMultiStream] N/N independent streams active`；核对 URL 中 `StreamerId=sN` |
| 有画面但黑屏 | 打包未 cook 基础几何体 / 地图未找到 | 确认 `Content/Maps/Factory.umap` 存在、打包命令带 `-map=/Game/Maps/Factory`，查看 `logs\instance.out.log` |
| 某路有画面但不能移动相机 | 未点击画面导致浏览器未捕获鼠标 / UDP 输入被拦 | 先点击画面；检查防火墙 UDP 规则；查看 `logs\instance.err.log` 与 `logs\instance.out.log` 的 `[FactoryStream sN]` 行 |
| 第二台设备连不上 | 防火墙只放行本机 / 不同网段 | 用笔记本内网 IP 访问；确认两台设备同网段；执行上面的防火墙规则 |
| 多路起不来或卡顿 | 显存/内存/编码会话不足 | 降到 `-Streams 2` 或 `-Quality Low -ResX 960 -ResY 540 -Fps 24`；看 `nvidia-smi`；必要时加第二台 GPU 节点 |
| `CreateStreamer failed` / `no input handler` | PS2 公共 API 与安装版引擎有差异 | 把 `logs\instance.out.log`/`err.log` 中 `[FactoryStream ...]` 报错行贴回 |
| `nvidia-smi` 找不到 | 驱动未装或不在 PATH | 安装/更新 NVIDIA 驱动后重试 |

## 问题回传格式

1. 执行了哪条命令。
2. 终端完整输出。
3. 相关的 `logs\*.log` 最后 30 行。
4. 症状描述与复现次数。
