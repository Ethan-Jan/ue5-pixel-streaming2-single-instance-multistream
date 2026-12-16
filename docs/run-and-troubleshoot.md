# 运行与排障（M4–M5）

## 启动顺序

```powershell
.\scripts\start-server.ps1
.\scripts\start-stream.ps1 -StreamId s1 -Quality Medium -ResX 1280 -ResY 720 -Fps 30
```

浏览器访问 `http://<笔记本内网IP>:8080/`，点击“工位 1”进入播放器；在另一台内网设备上验证。

多路：

```powershell
.\scripts\start-streams.ps1 -Count 2
.\scripts\start-streams.ps1 -Count 3 -Quality Low
```

停止：`.\scripts\stop-all.ps1`（或 `.\scripts\stop-all.ps1 -StreamId s1`）。

## 防火墙（以管理员 PowerShell 执行，一次即可）

```powershell
New-NetFirewallRule -DisplayName "UE5 Cloud Rendering TCP" -Direction Inbound -Protocol TCP -LocalPort 8080,8888 -Action Allow -Profile Private
New-NetFirewallRule -DisplayName "UE5 Cloud Rendering UDP" -Direction Inbound -Protocol UDP -Program "<打包后 FactoryCloud.exe 的完整路径>" -Action Allow -Profile Private
```

注：把 `<...>` 替换为 `Build\exe-path.txt` 中的实际路径。

## 一人一路约定

每个用户分配一个不同的 StreamId（s1/s2/s3）。若两人打开同一 StreamId，官方信令会让他们连到同一个 UE 实例，变成共享画面（一人操作其余观看）。

## 排障表

| 症状 | 可能原因 | 处理 |
|---|---|---|
| 入口页打不开 | 服务未启动 / 端口被占用 | 看 `logs\signalling.out.log`、`logs\signalling.err.log`；`Test-NetConnection 127.0.0.1 -Port 8080` |
| 播放器一直等待流 | UE 实例未启动或 StreamId 不匹配 | 看 `logs\stream-s1.out.log` 是否有 `PixelStreaming` 连接日志；核对 URL 中 `StreamerId=s1` 与启动参数 `-PixelStreamingID=s1` |
| 有画面但黑屏 | 打包未 cook 基础几何体 / 地图未找到 | 确认 `Content/Maps/Factory.umap` 存在、打包命令带 `-map=/Game/Maps/Factory`，查看 `logs\stream-s1.out.log` |
| 有画面但不能移动相机 | 浏览器未点击画面导致未捕获鼠标 / 防火墙拦 UDP 输入 | 先点击画面；检查防火墙 UDP 规则与内网网段；查看 `logs\stream-s1.err.log` |
| 第二台设备连不上 | 防火墙只放行本机 / 连了不同网段 | 用笔记本内网 IP 访问；确认两台设备同网段；执行上面的防火墙规则 |
| 多路第二路起不来或卡顿 | 显存/内存不足 | 降到 `-Count 2` 或 `-Quality Low -ResX 960 -ResY 540 -Fps 24`；看 `nvidia-smi`；必要时换第二台 GPU 机器 |
| `nvidia-smi` 找不到 | 驱动未装或不在 PATH | 安装/更新 NVIDIA 驱动后重试 |

## 问题回传格式

1. 执行了哪条命令。
2. 终端完整输出。
3. 相关的 `logs\*.log` 最后 30 行。
4. 症状描述与复现次数。
