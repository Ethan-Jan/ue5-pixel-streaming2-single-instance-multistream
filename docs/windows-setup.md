# Windows 笔记本一次性搭建（M1–M3）

所有命令在仓库根目录的 PowerShell 5.1 中执行。若脚本被执行策略拦截，先在当前窗口运行：
`Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass`

## 前置条件

- Windows 10/11 64 位，较新 NVIDIA 驱动，SSD 预留 ≥150GB（建议 200GB）。
- Epic Games Launcher 已安装 **Unreal Engine 5.9**（也兼容 5.8）。脚本从 Epic Launcher 写入的注册表登记项读取安装目录，不含任何写死的盘符路径；源码编译版本或非标准位置请设置环境变量 `UE_ROOT`，或向 `package.ps1` 传 `-UERoot`。
- Visual Studio 2022 必须安装 **Windows 11 SDK 10.0.22621.0**；UE 5.9 编译缺少该 SDK 会在 UnrealBuildTool 阶段失败。
- Visual Studio 2022，勾选“使用 C++ 的游戏开发”工作负载。
- Git；内网可访问 Epic 与 GitHub。Node.js 无需预装（官方脚本自动下载便携 Node v22.14.0）。

## 拉取仓库

```powershell
git clone <本仓库远端地址> ue5-pixel-streaming2-single-instance-multistream
cd ue5-pixel-streaming2-single-instance-multistream
```

## M1 环境检查

```powershell
.\scripts\check-env.ps1
```

期望：逐项 `PASS  ...`，最后输出 `ENV OK`。失败时整段输出贴回。

## M2 官方基础设施与信令服务

```powershell
.\scripts\setup-infra.ps1
.\scripts\start-server.ps1
```

期望：
- `setup-infra.ps1` 末尾输出 `Infra ready.`（首次会下载 Node、安装依赖、构建前端，耗时数分钟）。
- `start-server.ps1` 输出 `Signalling server running (pid ...)` 与 `Local:  http://localhost:8080/`。
- 浏览器打开 `http://localhost:8080/` 能看到“数字厂区云渲染”入口页与 3 个工位链接（此时无 UE 实例，点进去显示等待属正常）。
- 信令日志 `logs\signalling.out.log` 中应出现 streamer 端口 8888 与 player 端口 8080 的监听行。

停止：`.\scripts\stop-all.ps1`。

## M3 打开工程并打包

1. 双击 `PS2MultiStream.uproject` 打开 UE 5.9 编辑器（首次会提示编译 C++ 模块，同意编译；若提示 PixelStreaming2 插件缺失，把报错贴回）。
2. `Content/Maps/Factory.umap` 已随仓库提供，编辑器启动后会直接载入该关卡；其中放置的 `AFactorySceneActor` 与两盏方向光让编辑器视口在点击 Play 前也能看到厂区预览。
3. 如需重建预览地图，在 C++ 模块编译成功后执行：

```powershell
# 用 UE_ROOT（或注册表自动定位到的引擎目录）拼出 UnrealEditor-Cmd.exe 路径。
$editorCmd = Join-Path $env:UE_ROOT 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
& $editorCmd PS2MultiStream.uproject -run=pythonscript -script=scripts/create-factory-map.py
```
（若未设置 `UE_ROOT`，把 `$env:UE_ROOT` 换成实际的引擎安装目录即可。）

4. 关闭编辑器，打包：

```powershell
.\scripts\package.ps1 -Config Shipping
```

（调试阶段可用 `-Config Development`。）

期望：末尾输出 `Packaged: ...\Build\Windows\...\FactoryCloud.exe`，并生成 `Build\exe-path.txt`。

## M3+ 后管与资产投放

后管只在开发/构建机运行，不随 `Build/Windows/` 交付；以下仍在仓库根目录的 PowerShell 5.1 中执行（信令服务已由 M2 的 `start-server.ps1` 启动）。

```powershell
# 启动后管：只绑 127.0.0.1:8090，不进交付包。
.\scripts\start-admin.ps1
```

期望：浏览器打开 `http://127.0.0.1:8090/admin.html`，左侧 iframe 是被调试工位的官方播放器画面，右侧可调镜头、画质、配置与资产，`#conn` 显示「已连接」。

1. 把**已在 UE 编辑器里导入好的 `.uasset`** 放进 `Content\Assets\`（该目录不入库，仅保留 `Content\Assets\.gitkeep` 说明文件）；换地图时把 `.umap` 放进 `Content\Maps\` 并在后管勾选 `scene.maps[]`。`.fbx`/`.gltf` 原始格式的自动导入不在首版范围。
2. 在后管「资产」页确认 `Content/Assets/` 的只读列表出现新资产，再点「重建并交付」；作业锁保证同一时刻只有一项构建，状态区按 `/api/job` 轮询进度。
3. 期望：构建日志末尾仍是 `Packaged: ...\Build\Windows\...\FactoryCloud.exe`，`Build\exe-path.txt` 更新，`Config/DefaultGame.ini` 的 cook 清单与 `Config/DefaultEngine.ini` 的默认地图同步，实例重启后 3 路流仍能各自订阅（画面与输入隔离不变）。
4. 「保存并应用（重启 UE）」与「重建并交付」都会走 `stop-all.ps1` → `start-server.ps1` → `start-instance.ps1`：`stop-all.ps1` 连 `logs\server.pid` 的官方 wilbur（8080/8888）一起停，作业用 `start-server.ps1` 把它拉回。每次重启后显式断言信令重新就绪，否则 streamer 无法注册、iframe 连不上、3 路流全断：

```powershell
(Test-NetConnection -ComputerName 127.0.0.1 -Port 8080 -InformationLevel Quiet -WarningAction SilentlyContinue)
(Test-NetConnection -ComputerName 127.0.0.1 -Port 8888 -InformationLevel Quiet -WarningAction SilentlyContinue)
```

期望：两行均为 `True`，`logs\signalling.out.log` 重新出现 8080/8888 的监听行。
5. 出错时按症状分流：构建/PowerShell/UAT 的 stdout+stderr 由 `defaultRunScript` 收进内存作业日志，查 `GET /api/job`（后管 `#job` 区）；`logs\admin.err.log` 只记录 admin server 自身启动失败的 stderr；`logs\instance.out.log` 的 `[FactoryCommand]` 行是 UE 侧命令分发器接受/拒绝白名单 JSON 的痕迹。把对应日志整段贴回。
