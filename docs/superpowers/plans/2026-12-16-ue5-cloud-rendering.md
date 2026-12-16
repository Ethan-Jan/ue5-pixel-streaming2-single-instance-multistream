# UE5 数字厂区云渲染 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 在 Windows GPU 笔记本上用官方 UE 5.8 Pixel Streaming 2 基础设施跑通内网多路（2–3 路）独立可操作的数字厂区云渲染最小闭环，并具备零改代码水平扩展到 GPU 集群的脚本能力。

**Architecture:** 每个浏览器用户独占一个 UE 5.8 打包实例（唯一 `StreamId`），实例通过官方 `PixelStreamingInfrastructure` UE5.8 分支的 Signalling Server（`streamer_port=8888`）注册，浏览器通过官方前端播放器（`player_port=8080`）直连 WebRTC 并回传键鼠输入。UE 侧是纯 C++ 工程：GameMode 程序化生成占位厂区，自定义相机 Pawn 轮询键鼠输入，`-FactoryQuality`/`-FactoryFps` 控制画质档与帧率上限。仓库只含文本源文件、PowerShell 编排脚本、极简入口页与文档，不在 macOS 侧编辑二进制资产。

**Tech Stack:** UE 5.8（C++，无蓝图、无二进制资产除用户本机生成的空关卡）、Epic 官方 PixelStreamingInfrastructure UE5.8 分支（Signalling Server / 前端播放器）、Windows PowerShell 5.1 脚本、Node.js（仅用于 macOS 侧对本仓库 `web/app.js` 与配置的单元测试，零 npm 依赖）。

**Spec:** `docs/superpowers/specs/2026-12-16-ue5-cloud-rendering-design.md`

## Global Constraints

- UE 版本锁定 **5.8**；基础设施分支锁定 `PixelStreamingInfrastructure` 的 **UE5.8** 分支（仓库当前最高分支就是 UE5.8，没有 UE5.9 分支）。不混搭版本。
- 运行/验证机是用户的 Windows 笔记本（RTX 5060 Ti 8G + 32G 内存），由用户手动执行命令并把输出/日志贴回；仓库所在 macOS 机器无 UE5，不做 UE 编译验证。
- 仓库内不得包含二进制资产；唯一二进制文件是用户在 Windows UE 编辑器里手动保存的空关卡 `Content/Maps/Factory.umap`，**不入库**（`.gitignore` 忽略）。
- 目标并发 2–3 路独立流；平台外围最小闭环：无登录、无排队、无管理后台；不采用 SFU 主观众看模式。
- 1 个 UE 进程 = 1 个 StreamId = 1 路流 = 1 个用户；所有自研代码与脚本不得修改官方 `third_party/PixelStreamingInfrastructure` 源码。
- 端口集中定义在 `config/sessions.json`：`playerPort=8080`、`streamerPort=8888`。
- 官方基础设施版本事实（写代码时不要再猜）：`SignallingWebServer/platform_scripts/cmd/start.bat --build`（等价 `setup.bat --build`）会下载便携 Node v22.14.0 并构建库与前端到 `SignallingWebServer/www`；信令服务入口为 `SignallingWebServer/dist/index.js`；前端播放器 URL 参数 `StreamerId` 由官方前端 `useUrlParams` 读取；PS2 UE 启动参数为 `-PixelStreamingSignallingURL=ws://<host>:<port>`、`-PixelStreamingID=<id>`（`-PixelStreamingURL` 为兼容别名）；`.uproject` 插件名为 `PixelStreaming2`。
- 脚本风格：PowerShell 5.1 兼容（不用 `??`、`?:` 等新语法）；失败即停并打印 `ERROR: ...`、非零退出，不静默重试。

---

## File Structure

| 路径 | 职责 |
|---|---|
| `package.json` | 仅声明 `type: module` 与 `npm test`（零依赖），供 macOS 侧跑 `node --test tests/` |
| `.gitignore` | 忽略 `Build/`、`logs/`、`third_party/`、`Content/Maps/*.umap`、UE 中间产物 |
| `config/sessions.json` | 端口配置 + 3 个可分配 StreamId（s1/s2/s3） |
| `web/app.js` | 纯函数：构造播放器 URL、渲染会话列表 HTML（转义） |
| `web/index.html` | 极简入口页：读取 `./sessions.json` 渲染链接 |
| `tests/app.test.mjs` | Node 内置 test runner 单测：URL 编码、HTML 转义、配置结构 |
| `FactoryCloud.uproject` | UE 工程定义（模块 `FactoryCloud`，启用 `PixelStreaming2` 插件） |
| `Source/FactoryCloud.Target.cs`、`Source/FactoryCloudEditor.Target.cs` | UE Target 规则 |
| `Source/FactoryCloud/FactoryCloud.Build.cs`、`FactoryCloud.cpp` | 模块构建规则与模块入口 |
| `Source/FactoryCloud/FactoryScene.h/.cpp` | 程序化生成占位厂区（地面/厂房/带旋转动画的设备），Tick 驱动动画 |
| `Source/FactoryCloud/FactoryCameraPawn.h/.cpp` | 相机 Pawn：键鼠轮询实现 WASD/QE/Shift/鼠标视角 |
| `Source/FactoryCloud/FactoryPlayerController.h/.cpp` | 隐藏鼠标、GameOnly 输入模式 |
| `Source/FactoryCloud/FactoryGameMode.h/.cpp` | 指定 Pawn/Controller、StartPlay 生成场景与动态光、应用画质/帧率参数 |
| `Config/DefaultEngine.ini` | 默认地图 `/Game/Maps/Factory`、GameMode、关 VSync 等基础渲染设置 |
| `Config/DefaultGame.ini` | 打包 cook 配置：`/Game/Maps/Factory` + `/Engine/BasicShapes` |
| `Content/Maps/.gitkeep` | 保证目录存在；`Factory.umap` 由用户在 Windows 生成并忽略 |
| `scripts/lib/common.ps1` | 公共函数：仓库根路径、读 JSON、查找 UE 5.8、Fail/日志 |
| `scripts/check-env.ps1` | M1 环境检查（UE/VS/Git/GPU/内存/磁盘），逐项 PASS/FAIL |
| `scripts/setup-infra.ps1` | clone UE5.8 分支并调用官方构建脚本，拷贝入口页进 `www` |
| `scripts/start-server.ps1` | 后台启动信令服务器，写 pid/日志，轮询端口就绪，打印内网地址 |
| `scripts/start-stream.ps1` | 按 StreamId 启动一路 UE 实例并记录 pid/日志 |
| `scripts/start-streams.ps1` | 资源预检 + 按 `sessions.json` 顺序拉起 N 路 |
| `scripts/stop-all.ps1` | 按 pid 文件停止本仓库启动的实例与服务器（校验进程名，不误杀） |
| `scripts/package.ps1` | 调 UAT 打包 Win64 并把 exe 路径写入 `Build/exe-path.txt` |
| `docs/windows-setup.md` | Windows 一次性搭建步骤（M1–M3） |
| `docs/run-and-troubleshoot.md` | 运行步骤（M4–M5）、防火墙、排障表 |
| `docs/acceptance.md` | 单路/多路验收清单与资源标定记录表 |
| `README.md` | 项目入口说明与文档索引 |

---

### Task 1: 仓库基础 —— 配置、入口页、单测

**Files:**
- Create: `package.json`
- Create: `.gitignore`
- Create: `config/sessions.json`
- Create: `web/app.js`
- Create: `web/index.html`
- Test: `tests/app.test.mjs`

**Interfaces:**
- Consumes: 无（仓库初始只有 `README.md` 和设计文档）
- Produces: `web/app.js` 导出 `playerUrl(streamId: string): string` 与 `sessionListHtml(streams: Array<{id: string, name: string}>): string`；`config/sessions.json` 结构 `{ server: { playerPort: number, streamerPort: number }, streams: Array<{ id: string, name: string }> }`；后续 task 的脚本与文档依赖此配置结构。

- [ ] **Step 1: 写失败的测试**

`tests/app.test.mjs`：

```javascript
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { playerUrl, sessionListHtml } from '../web/app.js';

test('playerUrl points at player.html with encoded StreamerId', () => {
  assert.equal(playerUrl('s1'), './player.html?StreamerId=s1');
  assert.equal(playerUrl('a b'), './player.html?StreamerId=a%20b');
});

test('sessionListHtml renders one link per stream and escapes names', () => {
  const html = sessionListHtml([
    { id: 's1', name: '工位 <1>' },
    { id: 's2', name: '工位 2' }
  ]);
  assert.match(html, /href="\.\/player\.html\?StreamerId=s1"/);
  assert.match(html, /工位 &lt;1&gt;/);
  assert.match(html, /StreamerId=s2/);
  assert.equal((html.match(/StreamerId=/g) || []).length, 2);
});

test('sessions.json defines unique valid stream ids and numeric ports', () => {
  const cfg = JSON.parse(readFileSync(new URL('../config/sessions.json', import.meta.url), 'utf8'));
  assert.ok(Number.isInteger(cfg.server.playerPort));
  assert.ok(Number.isInteger(cfg.server.streamerPort));
  assert.ok(Array.isArray(cfg.streams) && cfg.streams.length >= 3);
  const ids = cfg.streams.map((s) => s.id);
  assert.equal(new Set(ids).size, ids.length);
  for (const id of ids) {
    assert.match(id, /^[a-z0-9][a-z0-9-]*$/);
  }
});
```

- [ ] **Step 2: 运行测试确认失败**

Run: `node --test tests/`
Expected: FAIL —— `Cannot find module '../web/app.js'`（或 `config/sessions.json` 不存在 / `package.json` 缺失导致 ESM 报错）。

- [ ] **Step 3: 实现配置、入口页与测试支撑文件**

`package.json`：

```json
{
  "name": "factory-cloud-rendering",
  "private": true,
  "type": "module",
  "scripts": {
    "test": "node --test tests/"
  }
}
```

`.gitignore`：

```gitignore
# Build products and logs
Build/
logs/

# Cloned official infrastructure
third_party/

# UE generated artifacts
Binaries/
Intermediate/
Saved/
DerivedDataCache/
.vs/
*.sln
*.VC.db

# User-generated empty level (created on Windows, see docs/windows-setup.md)
Content/Maps/*.umap

# Test/editor leftovers
.DS_Store
```

`config/sessions.json`：

```json
{
  "server": {
    "playerPort": 8080,
    "streamerPort": 8888
  },
  "streams": [
    { "id": "s1", "name": "工位 1" },
    { "id": "s2", "name": "工位 2" },
    { "id": "s3", "name": "工位 3" }
  ]
}
```

`web/app.js`：

```javascript
function escapeHtml(value) {
  return String(value).replace(/[&<>"']/g, (c) => ({
    '&': '&amp;',
    '<': '&lt;',
    '>': '&gt;',
    '"': '&quot;',
    "'": '&#39;'
  }[c]));
}

export function playerUrl(streamId) {
  return `./player.html?StreamerId=${encodeURIComponent(streamId)}`;
}

export function sessionListHtml(streams) {
  return '<ul>' + streams.map((s) =>
    `<li><a href="${escapeHtml(playerUrl(s.id))}">${escapeHtml(s.name || s.id)}</a> <span>(${escapeHtml(s.id)})</span></li>`
  ).join('') + '</ul>';
}
```

`web/index.html`：

```html
<!doctype html>
<html lang="zh-CN">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>数字厂区云渲染</title>
</head>
<body>
  <h1>数字厂区云渲染</h1>
  <p>请选择一路空闲流（一人一路，不要多人打开同一路）。</p>
  <div id="list">加载中…</div>
  <script type="module">
    import { sessionListHtml } from './app.js';
    const list = document.getElementById('list');
    fetch('./sessions.json')
      .then((r) => r.json())
      .then((cfg) => { list.innerHTML = sessionListHtml(cfg.streams); })
      .catch((err) => { list.textContent = '无法读取 sessions.json: ' + err; });
  </script>
</body>
</html>
```

- [ ] **Step 4: 运行测试确认通过**

Run: `node --test tests/`
Expected: PASS —— 3 个测试全部通过（`pass 3`、`fail 0`）。

- [ ] **Step 5: 提交**

```bash
git add package.json .gitignore config/sessions.json web/app.js web/index.html tests/app.test.mjs
git commit -m "feat: 添加会话配置、极简入口页与单测"
```

---

### Task 2: UE 工程骨架与打包配置

**Files:**
- Create: `FactoryCloud.uproject`
- Create: `Source/FactoryCloud.Target.cs`
- Create: `Source/FactoryCloudEditor.Target.cs`
- Create: `Source/FactoryCloud/FactoryCloud.Build.cs`
- Create: `Source/FactoryCloud/FactoryCloud.cpp`
- Create: `Config/DefaultEngine.ini`
- Create: `Config/DefaultGame.ini`
- Create: `Content/Maps/.gitkeep`

**Interfaces:**
- Consumes: 无
- Produces: 模块名 `FactoryCloud`；GameMode 路径 `/Script/FactoryCloud.FactoryGameMode`（Task 3 实现）；默认地图 `/Game/Maps/Factory`（用户在 Windows 创建的空关卡）；插件 `PixelStreaming2` 启用。

- [ ] **Step 1: 创建 `.uproject` 与 Target/Build 规则**

`FactoryCloud.uproject`：

```json
{
  "FileVersion": 3,
  "EngineAssociation": "5.8",
  "Category": "",
  "Description": "Factory cloud rendering demo (UE5 Pixel Streaming 2)",
  "Modules": [
    {
      "Name": "FactoryCloud",
      "Type": "Runtime",
      "LoadingPhase": "Default"
    }
  ],
  "Plugins": [
    {
      "Name": "PixelStreaming2",
      "Enabled": true
    }
  ]
}
```

`Source/FactoryCloud.Target.cs`：

```csharp
using UnrealBuildTool;
using System.Collections.Generic;

public class FactoryCloudTarget : TargetRules
{
    public FactoryCloudTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("FactoryCloud");
    }
}
```

`Source/FactoryCloudEditor.Target.cs`：

```csharp
using UnrealBuildTool;
using System.Collections.Generic;

public class FactoryCloudEditorTarget : TargetRules
{
    public FactoryCloudEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("FactoryCloud");
    }
}
```

`Source/FactoryCloud/FactoryCloud.Build.cs`：

```csharp
using UnrealBuildTool;

public class FactoryCloud : ModuleRules
{
    public FactoryCloud(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore"
        });
    }
}
```

`Source/FactoryCloud/FactoryCloud.cpp`：

```cpp
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FactoryCloud, "FactoryCloud");
```

- [ ] **Step 2: 创建 UE 配置与关卡目录占位**

`Config/DefaultEngine.ini`：

```ini
[/Script/EngineSettings.GameMapsSettings]
EditorStartupMap=/Game/Maps/Factory.Factory
GameDefaultMap=/Game/Maps/Factory.Factory
GlobalDefaultGameMode=/Script/FactoryCloud.FactoryGameMode

[/Script/Engine.RendererSettings]
r.VSync=False
r.DefaultFeature.AutoExposure=False
r.DefaultFeature.MotionBlur=False
r.DefaultFeature.AntiAliasing=2

[/Script/HardwareTargeting.HardwareTargetingSettings]
TargetedHardwareClass=Desktop
AppliedTargetedHardwareClass=Desktop
DefaultGraphicsPerformance=Maximum
AppliedDefaultGraphicsPerformance=Maximum
```

`Config/DefaultGame.ini`：

```ini
[/Script/EngineSettings.GeneralProjectSettings]
ProjectName=FactoryCloud
ProjectVersion=0.1.0

[/Script/UnrealEd.ProjectPackagingSettings]
+MapsToCook=(FilePath="/Game/Maps/Factory")
+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")
```

`Content/Maps/.gitkeep`：空文件（创建即可）。

- [ ] **Step 3: macOS 侧静态校验**

Run:

```bash
jq -e '.Modules[0].Name == "FactoryCloud" and .Plugins[0].Name == "PixelStreaming2" and .EngineAssociation == "5.8"' FactoryCloud.uproject
grep -q 'GlobalDefaultGameMode=/Script/FactoryCloud.FactoryGameMode' Config/DefaultEngine.ini
grep -q 'DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")' Config/DefaultGame.ini
node --test tests/
```

Expected: 第 1 条输出 `true` 且退出码 0；后两条无输出且退出码 0；测试仍 PASS。真实编译在 Task 7 的 Windows 里程碑执行。

- [ ] **Step 4: 提交**

```bash
git add FactoryCloud.uproject Source Config Content/Maps/.gitkeep
git commit -m "feat: 添加 UE 5.8 纯 C++ 工程骨架与打包配置"
```

---

### Task 3: UE C++ —— 占位厂区场景、相机、输入与画质参数

**Files:**
- Create: `Source/FactoryCloud/FactoryScene.h`
- Create: `Source/FactoryCloud/FactoryScene.cpp`
- Create: `Source/FactoryCloud/FactoryCameraPawn.h`
- Create: `Source/FactoryCloud/FactoryCameraPawn.cpp`
- Create: `Source/FactoryCloud/FactoryPlayerController.h`
- Create: `Source/FactoryCloud/FactoryPlayerController.cpp`
- Create: `Source/FactoryCloud/FactoryGameMode.h`
- Create: `Source/FactoryCloud/FactoryGameMode.cpp`

**Interfaces:**
- Consumes: 模块 `FactoryCloud`（Task 2）、引擎基础几何体 `/Engine/BasicShapes/Cube` 与材质 `/Engine/BasicShapes/BasicShapeMaterial`。
- Produces: `AFactorySceneActor`（BeginPlay 生成地面/厂房/3 台带旋转顶部的设备，Tick 旋转顶部）、`AFactoryCameraPawn`（WASD 平移、鼠标视角、Q/E 升降、Shift 加速；起始位于 `(-1800, -3000, 1200)` 看向原点）、`AFactoryPlayerController`（隐藏鼠标 + GameOnly 输入）、`AFactoryGameMode`（指定 Pawn/Controller、StartPlay 生成场景与两盏动态平行光、解析 `-FactoryQuality=Low|Medium` 与 `-FactoryFps=<1..120>`）。命令行契约供 Task 5 的 `start-stream.ps1` 使用：`-FactoryQuality`、`-FactoryFps`。

- [ ] **Step 1: 创建场景 Actor**

`Source/FactoryCloud/FactoryScene.h`：

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryScene.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class FACTORYCLOUD_API AFactorySceneActor : public AActor
{
    GENERATED_BODY()

public:
    AFactorySceneActor();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY()
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BasicMaterial;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> SpinParts;

    TArray<float> SpinSpeeds;

    UStaticMeshComponent* AddBox(const FVector& CenterMeters, const FVector& SizeMeters);
    void AddBuilding(const FVector& CenterMeters, const FVector& SizeMeters);
    void AddMachine(const FVector& BaseMeters, float SpinDegPerSec);
};
```

`Source/FactoryCloud/FactoryScene.cpp`：

```cpp
#include "FactoryScene.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AFactorySceneActor::AFactorySceneActor()
{
    PrimaryActorTick.bCanEverTick = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    RootComponent = SceneRoot;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeFinder.Succeeded())
    {
        CubeMesh = CubeFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (MatFinder.Succeeded())
    {
        BasicMaterial = MatFinder.Object;
    }
}

void AFactorySceneActor::BeginPlay()
{
    Super::BeginPlay();

    // Ground: 120m x 80m
    AddBox(FVector(0.f, 0.f, -0.1f), FVector(120.f, 80.f, 0.2f));

    // Factory halls
    AddBuilding(FVector(-25.f, 0.f, 4.f), FVector(24.f, 14.f, 8.f));
    AddBuilding(FVector(20.f, 12.f, 3.f), FVector(18.f, 10.f, 6.f));
    AddBuilding(FVector(15.f, -18.f, 2.5f), FVector(12.f, 8.f, 5.f));

    // Machines with rotating tops (animation proves live rendering)
    AddMachine(FVector(-5.f, -8.f, 0.f), 90.f);
    AddMachine(FVector(-5.f, 0.f, 0.f), -120.f);
    AddMachine(FVector(-5.f, 8.f, 0.f), 60.f);
}

void AFactorySceneActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    for (int32 i = 0; i < SpinParts.Num(); ++i)
    {
        if (UStaticMeshComponent* Part = SpinParts[i])
        {
            Part->AddLocalRotation(FRotator(0.f, SpinSpeeds[i] * DeltaSeconds, 0.f));
        }
    }
}

UStaticMeshComponent* AFactorySceneActor::AddBox(const FVector& CenterMeters, const FVector& SizeMeters)
{
    UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this);
    Box->SetMobility(EComponentMobility::Movable);
    Box->SetupAttachment(SceneRoot);
    if (CubeMesh)
    {
        Box->SetStaticMesh(CubeMesh);
    }
    if (BasicMaterial)
    {
        Box->SetMaterial(0, BasicMaterial);
    }
    Box->RegisterComponent();
    Box->SetWorldLocation(CenterMeters * 100.f);
    Box->SetWorldScale3D(SizeMeters);
    return Box;
}

void AFactorySceneActor::AddBuilding(const FVector& CenterMeters, const FVector& SizeMeters)
{
    AddBox(CenterMeters, SizeMeters);
}

void AFactorySceneActor::AddMachine(const FVector& BaseMeters, float SpinDegPerSec)
{
    AddBox(BaseMeters + FVector(0.f, 0.f, 1.f), FVector(2.f, 2.f, 2.f));
    UStaticMeshComponent* Top = AddBox(BaseMeters + FVector(0.f, 0.f, 2.6f), FVector(1.2f, 1.2f, 1.2f));
    SpinParts.Add(Top);
    SpinSpeeds.Add(SpinDegPerSec);
}
```

- [ ] **Step 2: 创建相机 Pawn、PlayerController、GameMode**

`Source/FactoryCloud/FactoryCameraPawn.h`：

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "FactoryCameraPawn.generated.h"

class UCameraComponent;

UCLASS()
class FACTORYCLOUD_API AFactoryCameraPawn : public APawn
{
    GENERATED_BODY()

public:
    AFactoryCameraPawn();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> Camera;

    float Yaw = 0.f;
    float Pitch = 0.f;
};
```

`Source/FactoryCloud/FactoryCameraPawn.cpp`：

```cpp
#include "FactoryCameraPawn.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

AFactoryCameraPawn::AFactoryCameraPawn()
{
    PrimaryActorTick.bCanEverTick = true;

    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Root);
    Camera->bUsePawnControlRotation = false;
}

void AFactoryCameraPawn::BeginPlay()
{
    Super::BeginPlay();

    SetActorLocation(FVector(-1800.f, -3000.f, 1200.f));
    const FRotator LookAt = (FVector::ZeroVector - GetActorLocation()).Rotation();
    Yaw = LookAt.Yaw;
    Pitch = LookAt.Pitch;
    SetActorRotation(FRotator(0.f, Yaw, 0.f));
    Camera->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
}

void AFactoryCameraPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC)
    {
        return;
    }

    float DeltaX = 0.f;
    float DeltaY = 0.f;
    PC->GetInputMouseDelta(DeltaX, DeltaY);
    const float MouseSensitivity = 0.15f;
    Yaw += DeltaX * MouseSensitivity;
    Pitch = FMath::Clamp(Pitch - DeltaY * MouseSensitivity, -80.f, 80.f);
    SetActorRotation(FRotator(0.f, Yaw, 0.f));
    Camera->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));

    FVector Move = FVector::ZeroVector;
    if (PC->IsInputKeyDown(EKeys::W)) { Move.X += 1.f; }
    if (PC->IsInputKeyDown(EKeys::S)) { Move.X -= 1.f; }
    if (PC->IsInputKeyDown(EKeys::D)) { Move.Y += 1.f; }
    if (PC->IsInputKeyDown(EKeys::A)) { Move.Y -= 1.f; }
    if (PC->IsInputKeyDown(EKeys::E)) { Move.Z += 1.f; }
    if (PC->IsInputKeyDown(EKeys::Q)) { Move.Z -= 1.f; }

    if (!Move.IsNearlyZero())
    {
        const bool bFast = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
        const float Speed = 800.f * (bFast ? 3.f : 1.f);
        const FVector WorldMove = FRotator(0.f, Yaw, 0.f).RotateVector(Move.GetSafeNormal());
        AddActorWorldOffset(WorldMove * Speed * DeltaSeconds, true);
    }
}
```

`Source/FactoryCloud/FactoryPlayerController.h`：

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FactoryPlayerController.generated.h"

UCLASS()
class FACTORYCLOUD_API AFactoryPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    AFactoryPlayerController();

    virtual void BeginPlay() override;
};
```

`Source/FactoryCloud/FactoryPlayerController.cpp`：

```cpp
#include "FactoryPlayerController.h"

AFactoryPlayerController::AFactoryPlayerController()
{
    bShowMouseCursor = false;
}

void AFactoryPlayerController::BeginPlay()
{
    Super::BeginPlay();

    FInputModeGameOnly InputMode;
    InputMode.SetConsumeCaptureMouseDown(false);
    SetInputMode(InputMode);
}
```

`Source/FactoryCloud/FactoryGameMode.h`：

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FactoryGameMode.generated.h"

UCLASS()
class FACTORYCLOUD_API AFactoryGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFactoryGameMode();

    virtual void StartPlay() override;
};
```

`Source/FactoryCloud/FactoryGameMode.cpp`：

```cpp
#include "FactoryGameMode.h"
#include "FactoryCameraPawn.h"
#include "FactoryPlayerController.h"
#include "FactoryScene.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AFactoryGameMode::AFactoryGameMode()
{
    DefaultPawnClass = AFactoryCameraPawn::StaticClass();
    PlayerControllerClass = AFactoryPlayerController::StaticClass();
}

static FString GetFactoryArg(const TCHAR* Key, const FString& DefaultValue)
{
    FString Value;
    if (FParse::Value(FCommandLine::Get(), Key, Value))
    {
        return Value;
    }
    return DefaultValue;
}

static void ApplyQuality(UWorld* World)
{
    const FString Quality = GetFactoryArg(TEXT("FactoryQuality="), TEXT("Medium"));
    const int32 Fps = FMath::Clamp(FCString::Atoi(*GetFactoryArg(TEXT("FactoryFps="), TEXT("30"))), 1, 120);

    if (GEngine)
    {
        GEngine->Exec(World, *FString::Printf(TEXT("t.MaxFPS %d"), Fps));
        if (Quality.Equals(TEXT("Low"), ESearchCase::IgnoreCase))
        {
            GEngine->Exec(World, TEXT("r.ShadowQuality 0"));
            GEngine->Exec(World, TEXT("r.ScreenPercentage 60"));
            GEngine->Exec(World, TEXT("r.BloomQuality 0"));
            GEngine->Exec(World, TEXT("r.AmbientOcclusionLevels 0"));
        }
        else
        {
            GEngine->Exec(World, TEXT("r.ScreenPercentage 100"));
        }
    }
}

void AFactoryGameMode::StartPlay()
{
    Super::StartPlay();

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    ApplyQuality(World);

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    World->SpawnActor<AFactorySceneActor>(AFactorySceneActor::StaticClass(), FTransform::Identity, Params);

    // Key light (cast shadows) and fill light (no shadows), both movable to avoid baked lighting.
    const FTransform KeyTransform(FRotator(-50.f, 30.f, 0.f));
    if (ADirectionalLight* KeyLight = World->SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), KeyTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
        KeyLight->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        KeyLight->GetLightComponent()->SetIntensity(4.f);
        KeyLight->GetLightComponent()->SetCastShadows(true);
        KeyLight->FinishSpawning(KeyTransform);
    }
    const FTransform FillTransform(FRotator(-30.f, 210.f, 0.f));
    if (ADirectionalLight* FillLight = World->SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), FillTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
        FillLight->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        FillLight->GetLightComponent()->SetIntensity(1.5f);
        FillLight->GetLightComponent()->SetCastShadows(false);
        FillLight->FinishSpawning(FillTransform);
    }
}
```

- [ ] **Step 3: macOS 侧静态一致性检查**

Run:

```bash
for f in FactoryScene FactoryCameraPawn FactoryPlayerController FactoryGameMode; do
  test -f "Source/FactoryCloud/$f.h" && test -f "Source/FactoryCloud/$f.cpp" || exit 1
done
grep -q 'FParse::Value' Source/FactoryCloud/FactoryGameMode.cpp && grep -q 'GetInputMouseDelta' Source/FactoryCloud/FactoryCameraPawn.cpp && grep -q 'SpinParts.Add' Source/FactoryCloud/FactoryScene.cpp
node --test tests/
```

Expected: 退出码 0；测试仍 PASS。真实编译、编辑器中打开、打包在 Task 7 的 Windows 步骤验证。

- [ ] **Step 4: 提交**

```bash
git add Source/FactoryCloud
git commit -m "feat: 实现占位厂区 C++ 场景、相机漫游与画质参数"
```

---

### Task 4: PowerShell 脚本 —— 公共库、环境检查、基础设施安装、信令启动与停止

**Files:**
- Create: `scripts/lib/common.ps1`
- Create: `scripts/check-env.ps1`
- Create: `scripts/setup-infra.ps1`
- Create: `scripts/start-server.ps1`
- Create: `scripts/stop-all.ps1`

**Interfaces:**
- Consumes: `config/sessions.json`（Task 1）、`web/index.html` 与 `web/app.js`（Task 1）
- Produces: `scripts/lib/common.ps1` 提供 `Get-RepoRoot`、`Read-JsonFile -Path`、`Get-SessionsConfig [-RepoRoot]`、`Find-UE5Root [-Override]`、`Write-Step -Message`、`Fail -Message`；`logs/server.pid` 与 `logs/stream-<id>.pid` 约定供 `stop-all.ps1` 与后续 `start-stream(s).ps1` 使用；`third_party/PixelStreamingInfrastructure/SignallingWebServer/www/index.html` 由 `setup-infra.ps1`/`start-server.ps1` 拷贝维护。

- [ ] **Step 1: 写公共库**

`scripts/lib/common.ps1`：

```powershell
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Get-RepoRoot {
    return (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
}

function Read-JsonFile {
    param([Parameter(Mandatory = $true)][string]$Path)
    return (Get-Content -Raw -Encoding UTF8 -LiteralPath $Path | ConvertFrom-Json)
}

function Get-SessionsConfig {
    param([string]$RepoRoot = '')
    if ([string]::IsNullOrWhiteSpace($RepoRoot)) { $RepoRoot = Get-RepoRoot }
    return (Read-JsonFile -Path (Join-Path $RepoRoot 'config\sessions.json'))
}

function Find-UE5Root {
    param([string]$Override = '')
    $candidates = @()
    if (-not [string]::IsNullOrWhiteSpace($Override)) { $candidates += $Override }
    if (-not [string]::IsNullOrWhiteSpace($env:UE_ROOT)) { $candidates += $env:UE_ROOT }
    $candidates += 'C:\Program Files\Epic Games\UE_5.8'
    foreach ($candidate in $candidates) {
        $uat = Join-Path $candidate 'Engine\Build\BatchFiles\RunUAT.bat'
        if (Test-Path -LiteralPath $uat) { return $candidate }
    }
    return $null
}

function Write-Step {
    param([string]$Message)
    Write-Host "==> $Message"
}

function Fail {
    param([string]$Message)
    Write-Host "ERROR: $Message" -ForegroundColor Red
    exit 1
}
```

- [ ] **Step 2: 写环境检查脚本**

`scripts/check-env.ps1`：

```powershell
. "$PSScriptRoot\lib\common.ps1"

$failed = $false

function Report {
    param([string]$Name, [bool]$Ok, [string]$Detail)
    if ($Ok) {
        Write-Host "PASS  $Name : $Detail"
    } else {
        Write-Host "FAIL  $Name : $Detail" -ForegroundColor Red
        $script:failed = $true
    }
}

$ue = Find-UE5Root
if ($ue) { $ueDetail = $ue } else { $ueDetail = 'not found; install UE 5.8 or set UE_ROOT' }
Report 'UE 5.8' ($null -ne $ue) $ueDetail
if ($ue) {
    $uat = Join-Path $ue 'Engine\Build\BatchFiles\RunUAT.bat'
    Report 'RunUAT.bat' (Test-Path -LiteralPath $uat) $uat
    $ps2Plugin = Join-Path $ue 'Engine\Plugins\Media\PixelStreaming2\PixelStreaming2.uplugin'
    Report 'PixelStreaming2 plugin' (Test-Path -LiteralPath $ps2Plugin) $ps2Plugin
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPath = ''
if (Test-Path -LiteralPath $vswhere) {
    $vsPath = (& $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1)
}
if ([string]::IsNullOrWhiteSpace($vsPath)) { $vsDetail = 'not found; install VS 2022 with game-dev C++ workload' } else { $vsDetail = $vsPath }
Report 'Visual Studio C++ tools' (-not [string]::IsNullOrWhiteSpace($vsPath)) $vsDetail

$gitCmd = Get-Command git -ErrorAction SilentlyContinue
if ($gitCmd) { $gitDetail = $gitCmd.Source } else { $gitDetail = 'not found' }
Report 'Git' ($null -ne $gitCmd) $gitDetail

$smi = Get-Command nvidia-smi -ErrorAction SilentlyContinue
$gpuInfo = 'not found'
if ($smi) {
    $gpuInfo = (& nvidia-smi --query-gpu=name,memory.total --format=csv,noheader | Select-Object -First 1)
}
Report 'NVIDIA GPU' ($null -ne $smi) $gpuInfo

$ramGB = [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB, 1)
Report 'RAM >= 24GB' ($ramGB -ge 24) "$ramGB GB"

$freeGB = [math]::Round((Get-PSDrive -Name C).Free / 1GB, 1)
Report 'C: free >= 150GB' ($freeGB -ge 150) "$freeGB GB"

if ($failed) {
    Write-Host 'ENV CHECK FAILED' -ForegroundColor Red
    exit 1
}
Write-Host 'ENV OK'
```

- [ ] **Step 3: 写基础设施安装脚本**

`scripts/setup-infra.ps1`：

```powershell
. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$infra = Join-Path $root 'third_party\PixelStreamingInfrastructure'
$branch = 'UE5.8'

if (-not (Test-Path -LiteralPath (Join-Path $infra '.git'))) {
    Write-Step "Cloning PixelStreamingInfrastructure ($branch)"
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $infra) | Out-Null
    & git clone --depth 1 --branch $branch https://github.com/EpicGames/PixelStreamingInfrastructure.git $infra
    if ($LASTEXITCODE -ne 0) { Fail 'git clone failed (check GitHub access on this machine)' }
}

Write-Step 'Running official setup.bat --build (downloads portable Node v22.14.0, installs deps, builds frontend)'
Push-Location (Join-Path $infra 'SignallingWebServer\platform_scripts\cmd')
try {
    & cmd /c 'setup.bat --build'
    if ($LASTEXITCODE -ne 0) { Fail 'official setup.bat --build failed' }
} finally {
    Pop-Location
}

$sws = Join-Path $infra 'SignallingWebServer'
$dist = Join-Path $sws 'dist\index.js'
if (-not (Test-Path -LiteralPath $dist)) {
    Write-Step 'dist\index.js missing; building SignallingWebServer with its bundled npm'
    $nodeDir = Join-Path $sws 'platform_scripts\cmd\node'
    $env:PATH = "$nodeDir;$env:PATH"
    Push-Location $sws
    try {
        & npm run build
        if ($LASTEXITCODE -ne 0) { Fail 'npm run build failed in SignallingWebServer' }
    } finally {
        Pop-Location
    }
}
if (-not (Test-Path -LiteralPath $dist)) { Fail "Signalling server build missing: $dist" }

$www = Join-Path $sws 'www'
if (-not (Test-Path -LiteralPath (Join-Path $www 'player.html'))) { Fail "Frontend build missing: $www\player.html" }

Write-Step 'Copying entry page into SignallingWebServer\www'
Copy-Item -Force -LiteralPath (Join-Path $root 'web\index.html') -Destination (Join-Path $www 'index.html')
Copy-Item -Force -LiteralPath (Join-Path $root 'web\app.js') -Destination (Join-Path $www 'app.js')
Copy-Item -Force -LiteralPath (Join-Path $root 'config\sessions.json') -Destination (Join-Path $www 'sessions.json')

Write-Host 'Infra ready.'
```

- [ ] **Step 4: 写信令启动与停止脚本**

`scripts/start-server.ps1`：

```powershell
param(
    [int]$PlayerPort = 0,
    [int]$StreamerPort = 0
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$cfg = Get-SessionsConfig -RepoRoot $root
if ($PlayerPort -eq 0) { $PlayerPort = [int]$cfg.server.playerPort }
if ($StreamerPort -eq 0) { $StreamerPort = [int]$cfg.server.streamerPort }

$infra = Join-Path $root 'third_party\PixelStreamingInfrastructure'
$sws = Join-Path $infra 'SignallingWebServer'
$node = Join-Path $sws 'platform_scripts\cmd\node\node.exe'
$serverJs = Join-Path $sws 'dist\index.js'
$www = Join-Path $sws 'www'

foreach ($required in @($node, $serverJs, (Join-Path $www 'player.html'))) {
    if (-not (Test-Path -LiteralPath $required)) { Fail "Missing $required; run scripts\setup-infra.ps1 first" }
}

$logs = Join-Path $root 'logs'
New-Item -ItemType Directory -Force -Path $logs | Out-Null
$pidFile = Join-Path $logs 'server.pid'
if (Test-Path -LiteralPath $pidFile) {
    $oldPid = [int](Get-Content -Raw -LiteralPath $pidFile)
    $old = Get-Process -Id $oldPid -ErrorAction SilentlyContinue
    if ($old -and $old.ProcessName -eq 'node') { Fail "Signalling server already running (pid $oldPid). Run stop-all.ps1 first." }
    Remove-Item -Force -LiteralPath $pidFile
}

Copy-Item -Force -LiteralPath (Join-Path $root 'web\index.html') -Destination (Join-Path $www 'index.html')
Copy-Item -Force -LiteralPath (Join-Path $root 'web\app.js') -Destination (Join-Path $www 'app.js')
Copy-Item -Force -LiteralPath (Join-Path $root 'config\sessions.json') -Destination (Join-Path $www 'sessions.json')

$outLog = Join-Path $logs 'signalling.out.log'
$errLog = Join-Path $logs 'signalling.err.log'
$argsList = @(
    '--serve',
    '--console_messages', 'verbose',
    '--log_config',
    '--https_redirect',
    '--player_port', "$PlayerPort",
    '--streamer_port', "$StreamerPort",
    "--http_root=`"$www`"",
    '--homepage', 'player.html'
)
$proc = Start-Process -FilePath $node -ArgumentList $argsList -WorkingDirectory $sws -RedirectStandardOutput $outLog -RedirectStandardError $errLog -WindowStyle Hidden -PassThru
Set-Content -LiteralPath $pidFile -Value $proc.Id -Encoding ASCII

$ok = $false
for ($i = 0; $i -lt 20; $i++) {
    Start-Sleep -Milliseconds 500
    if ($proc.HasExited) { break }
    $ok = Test-NetConnection -ComputerName 127.0.0.1 -Port $PlayerPort -InformationLevel Quiet -WarningAction SilentlyContinue
    if ($ok) { break }
}
if (-not $ok) {
    Write-Host '--- signalling.err.log tail ---'
    Get-Content -LiteralPath $errLog -ErrorAction SilentlyContinue | Select-Object -Last 20
    Write-Host '--- signalling.out.log tail ---'
    Get-Content -LiteralPath $outLog -ErrorAction SilentlyContinue | Select-Object -Last 20
    Fail "Server did not listen on port $PlayerPort; see logs\signalling.out.log and logs\signalling.err.log"
}

$ip = (Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue |
    Where-Object { $_.IPAddress -notlike '127.*' -and $_.IPAddress -notlike '169.254.*' } |
    Select-Object -First 1).IPAddress
Write-Host "Signalling server running (pid $($proc.Id))"
Write-Host "Local:  http://localhost:$PlayerPort/"
if ($ip) { Write-Host "LAN:    http://${ip}:$PlayerPort/" }
```

`scripts/stop-all.ps1`：

```powershell
param(
    [string]$StreamId = ''
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$logs = Join-Path $root 'logs'

function Stop-FromPidFile {
    param([string]$PidFile, [string[]]$AllowedPatterns)
    if (-not (Test-Path -LiteralPath $PidFile)) { return }
    $procId = [int](Get-Content -Raw -LiteralPath $PidFile)
    $p = Get-Process -Id $procId -ErrorAction SilentlyContinue
    if ($p) {
        $allowed = $false
        foreach ($pattern in $AllowedPatterns) {
            if ($p.ProcessName -like $pattern) { $allowed = $true }
        }
        if ($allowed) {
            Stop-Process -Id $procId -Force
            Write-Host "Stopped $($p.ProcessName) pid $procId"
        } else {
            Write-Warning "Skipping pid $procId : process '$($p.ProcessName)' does not match $($AllowedPatterns -join '/')"
        }
    }
    Remove-Item -Force -LiteralPath $PidFile
}

if (-not (Test-Path -LiteralPath $logs)) {
    Write-Host 'No logs directory; nothing to stop.'
    exit 0
}

if (-not [string]::IsNullOrWhiteSpace($StreamId)) {
    $streamPid = Join-Path $logs "stream-$StreamId.pid"
    if (-not (Test-Path -LiteralPath $streamPid)) { Fail "No pid file for stream $StreamId" }
    Stop-FromPidFile -PidFile $streamPid -AllowedPatterns @('FactoryCloud*')
} else {
    Get-ChildItem -LiteralPath $logs -Filter 'stream-*.pid' -ErrorAction SilentlyContinue | ForEach-Object {
        Stop-FromPidFile -PidFile $_.FullName -AllowedPatterns @('FactoryCloud*')
    }
    Stop-FromPidFile -PidFile (Join-Path $logs 'server.pid') -AllowedPatterns @('node')
    Write-Host 'All stopped.'
}
```

- [ ] **Step 5: 静态检查（macOS 侧）**

Run:

```bash
for f in scripts/lib/common.ps1 scripts/check-env.ps1 scripts/setup-infra.ps1 scripts/start-server.ps1 scripts/stop-all.ps1; do test -s "$f" || exit 1; done
grep -q 'Find-UE5Root' scripts/check-env.ps1 && grep -q 'setup.bat --build' scripts/setup-infra.ps1 && grep -q 'streamer_port' scripts/start-server.ps1 && grep -q 'stream-.*\.pid' scripts/stop-all.ps1
```

Expected: 退出码 0（macOS 无 PowerShell，语法与运行验证在 Task 7 的 Windows M1/M2 步骤）。

- [ ] **Step 6: 提交**

```bash
git add scripts/lib/common.ps1 scripts/check-env.ps1 scripts/setup-infra.ps1 scripts/start-server.ps1 scripts/stop-all.ps1
git commit -m "feat: 添加环境检查、官方基础设施安装与信令启停脚本"
```

---

### Task 5: PowerShell 脚本 —— 打包与多路实例启动

**Files:**
- Create: `scripts/package.ps1`
- Create: `scripts/start-stream.ps1`
- Create: `scripts/start-streams.ps1`

**Interfaces:**
- Consumes: `scripts/lib/common.ps1`（Task 4）、`config/sessions.json`（Task 1）、`Content/Maps/Factory.umap`（用户在 Windows 创建）、`third_party/...`（Task 4 安装产物）
- Produces: `Build/exe-path.txt`（打包脚本写、启动脚本读）、`logs/stream-<id>.pid` / `logs/stream-<id>.out.log` / `logs/stream-<id>.err.log`；UE 启动命令行参数契约：`-PixelStreamingSignallingURL=ws://127.0.0.1:<streamerPort> -PixelStreamingID=<id> -RenderOffScreen -Unattended -windowed -ResX=<int> -ResY=<int> -FactoryQuality=<Low|Medium> -FactoryFps=<int>`。

- [ ] **Step 1: 写打包脚本**

`scripts/package.ps1`：

```powershell
param(
    [ValidateSet('Development', 'Shipping')][string]$Config = 'Development',
    [string]$UERoot = '',
    [string]$Map = '/Game/Maps/Factory'
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$ue = Find-UE5Root -Override $UERoot
if (-not $ue) { Fail 'UE 5.8 not found; install it or set UE_ROOT / pass -UERoot' }

$mapFile = Join-Path $root 'Content\Maps\Factory.umap'
if (-not (Test-Path -LiteralPath $mapFile)) {
    Fail 'Content\Maps\Factory.umap missing. In UE Editor create an Empty Level and save it as Content/Maps/Factory (see docs/windows-setup.md).'
}

$project = Join-Path $root 'FactoryCloud.uproject'
$outDir = Join-Path $root 'Build'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$uat = Join-Path $ue 'Engine\Build\BatchFiles\RunUAT.bat'

Write-Step "Packaging $Config Win64 via $uat"
& $uat BuildCookRun "-project=$project" -noP4 -platform=Win64 "-clientconfig=$Config" -build -cook -stage -pak -archive "-archivedirectory=$outDir" "-map=$Map"
if ($LASTEXITCODE -ne 0) { Fail "UAT failed with exit code $LASTEXITCODE" }

$exe = Get-Item -LiteralPath (Join-Path $outDir 'Windows\FactoryCloud.exe') -ErrorAction SilentlyContinue
if (-not $exe) {
    $exe = Get-ChildItem -LiteralPath (Join-Path $outDir 'Windows') -Recurse -Filter 'FactoryCloud.exe' -ErrorAction SilentlyContinue |
        Sort-Object FullName | Select-Object -First 1
}
if (-not $exe) { Fail 'Packaged FactoryCloud.exe not found under Build\Windows' }

Set-Content -LiteralPath (Join-Path $outDir 'exe-path.txt') -Value $exe.FullName -Encoding UTF8
Write-Host "Packaged: $($exe.FullName)"
```

- [ ] **Step 2: 写单路启动脚本**

`scripts/start-stream.ps1`：

```powershell
param(
    [Parameter(Mandatory = $true)][string]$StreamId,
    [string]$SignallingUrl = '',
    [ValidateSet('Low', 'Medium')][string]$Quality = 'Medium',
    [int]$ResX = 1280,
    [int]$ResY = 720,
    [int]$Fps = 30,
    [string]$ExePath = ''
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$cfg = Get-SessionsConfig -RepoRoot $root
$knownIds = @($cfg.streams | ForEach-Object { $_.id })
if ($knownIds -notcontains $StreamId) {
    Fail "Unknown StreamId '$StreamId'. Known: $($knownIds -join ', ')"
}

if ([string]::IsNullOrWhiteSpace($SignallingUrl)) {
    $SignallingUrl = "ws://127.0.0.1:$([int]$cfg.server.streamerPort)"
}

if ([string]::IsNullOrWhiteSpace($ExePath)) {
    $exeFile = Join-Path $root 'Build\exe-path.txt'
    if (Test-Path -LiteralPath $exeFile) {
        $ExePath = (Get-Content -Raw -LiteralPath $exeFile).Trim()
    }
}
if ([string]::IsNullOrWhiteSpace($ExePath) -or -not (Test-Path -LiteralPath $ExePath)) {
    Fail 'Packaged UE executable not found. Run scripts\package.ps1 first or pass -ExePath.'
}

$logs = Join-Path $root 'logs'
New-Item -ItemType Directory -Force -Path $logs | Out-Null
$pidFile = Join-Path $logs "stream-$StreamId.pid"
if (Test-Path -LiteralPath $pidFile) {
    $oldPid = [int](Get-Content -Raw -LiteralPath $pidFile)
    if (Get-Process -Id $oldPid -ErrorAction SilentlyContinue) { Fail "Stream $StreamId already running (pid $oldPid)" }
    Remove-Item -Force -LiteralPath $pidFile
}

$outLog = Join-Path $logs "stream-$StreamId.out.log"
$errLog = Join-Path $logs "stream-$StreamId.err.log"
$argsList = @(
    "-PixelStreamingSignallingURL=$SignallingUrl",
    "-PixelStreamingID=$StreamId",
    '-RenderOffScreen',
    '-Unattended',
    '-windowed',
    "-ResX=$ResX",
    "-ResY=$ResY",
    "-FactoryQuality=$Quality",
    "-FactoryFps=$Fps"
)
$proc = Start-Process -FilePath $ExePath -ArgumentList $argsList -WorkingDirectory (Split-Path -Parent $ExePath) -RedirectStandardOutput $outLog -RedirectStandardError $errLog -WindowStyle Hidden -PassThru
Set-Content -LiteralPath $pidFile -Value $proc.Id -Encoding ASCII
Write-Host "Started stream $StreamId (pid $($proc.Id)) -> $SignallingUrl quality=$Quality ${ResX}x${ResY}@${Fps}"
```

- [ ] **Step 3: 写多路启动脚本**

`scripts/start-streams.ps1`：

```powershell
param(
    [int]$Count = 2,
    [ValidateSet('Low', 'Medium')][string]$Quality = 'Medium',
    [int]$ResX = 1280,
    [int]$ResY = 720,
    [int]$Fps = 30,
    [int]$LaunchDelaySec = 8
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$cfg = Get-SessionsConfig -RepoRoot $root
if ($Count -lt 1 -or $Count -gt $cfg.streams.Count) {
    Fail "Count must be between 1 and $($cfg.streams.Count) (configured streams)"
}

$smi = Get-Command nvidia-smi -ErrorAction SilentlyContinue
if ($smi) {
    $line = (& nvidia-smi --query-gpu=memory.total,memory.used --format=csv,noheader,nounits | Select-Object -First 1)
    $parts = $line -split ','
    $totalMB = [int]$parts[0].Trim()
    $usedMB = [int]$parts[1].Trim()
    $freeMB = $totalMB - $usedMB
    $needMB = 2048 * $Count
    if ($freeMB -lt $needMB) {
        Write-Warning "VRAM free ${freeMB}MB < estimated ${needMB}MB for $Count streams; consider -Quality Low, fewer streams, or another GPU node"
    }
}

$freeRamGB = [math]::Round((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1MB, 1)
if ($freeRamGB -lt (4 * $Count)) {
    Write-Warning "Free RAM ${freeRamGB}GB < estimated $(4 * $Count)GB for $Count streams"
}

for ($i = 0; $i -lt $Count; $i++) {
    $id = $cfg.streams[$i].id
    & (Join-Path $PSScriptRoot 'start-stream.ps1') -StreamId $id -Quality $Quality -ResX $ResX -ResY $ResY -Fps $Fps
    if ($LASTEXITCODE -ne 0) { Fail "Failed to start stream $id" }
    if ($i -lt ($Count - 1)) { Start-Sleep -Seconds $LaunchDelaySec }
}

$ids = @($cfg.streams | Select-Object -First $Count | ForEach-Object { $_.id })
Write-Host "Started $Count stream(s): $($ids -join ', ')"
```

- [ ] **Step 4: 静态检查（macOS 侧）**

Run:

```bash
for f in scripts/package.ps1 scripts/start-stream.ps1 scripts/start-streams.ps1; do test -s "$f" || exit 1; done
grep -q 'BuildCookRun' scripts/package.ps1 && grep -q 'PixelStreamingID' scripts/start-stream.ps1 && grep -q 'PixelStreamingSignallingURL' scripts/start-stream.ps1 && grep -q 'FactoryQuality' scripts/start-stream.ps1 && grep -q 'nvidia-smi' scripts/start-streams.ps1
```

Expected: 退出码 0（实际运行验证在 Task 7 Windows M3–M5）。

- [ ] **Step 5: 提交**

```bash
git add scripts/package.ps1 scripts/start-stream.ps1 scripts/start-streams.ps1
git commit -m "feat: 添加 UE 打包与多路实例启动脚本"
```

---

### Task 6: 文档与入口说明

**Files:**
- Create: `docs/windows-setup.md`
- Create: `docs/run-and-troubleshoot.md`
- Create: `docs/acceptance.md`
- Modify: `README.md`

**Interfaces:**
- Consumes: Task 1–5 产出的文件路径与脚本参数
- Produces: 面向 Windows 执行者的操作手册、排障表与验收/标定记录模板

- [ ] **Step 1: 写 Windows 搭建文档**

`docs/windows-setup.md`：

```markdown
# Windows 笔记本一次性搭建（M1–M3）

所有命令在仓库根目录的 PowerShell 5.1 中执行。若脚本被执行策略拦截，先在当前窗口运行：
`Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass`

## 前置条件

- Windows 10/11 64 位，较新 NVIDIA 驱动，SSD 预留 ≥150GB（建议 200GB）。
- Epic Games Launcher 已安装 **Unreal Engine 5.8**（默认路径 `C:\Program Files\Epic Games\UE_5.8`；其他路径设置环境变量 `UE_ROOT`）。
- Visual Studio 2022，勾选“使用 C++ 的游戏开发”工作负载。
- Git；内网可访问 Epic 与 GitHub。Node.js 无需预装（官方脚本自动下载便携 Node v22.14.0）。

## 拉取仓库

```powershell
git clone <本仓库远端地址> UE5-project
cd UE5-project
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
- 浏览器打开 `http://localhost:8080/` 能看到“数字厂区云渲染”入口页与 3 个工位链接（此时点进去无流属正常）。
- 信令日志 `logs\signalling.out.log` 中应出现 `streamer_port` 8888 与 `player_port` 8080 的监听行。

停止：`.\scripts\stop-all.ps1`。

## M3 创建空关卡并打包

1. 双击 `FactoryCloud.uproject` 打开 UE 5.8 编辑器（首次会提示编译 C++ 模块，同意编译；若提示 PixelStreaming2 插件缺失，把报错贴回）。
2. File → New Level → **Empty Level**，保存为 `Content/Maps/Factory`（生成 `Content/Maps/Factory.umap`，已在 .gitignore 忽略）。
3. 关闭编辑器，打包：

```powershell
.\scripts\package.ps1 -Config Shipping
```

（调试阶段可用 `-Config Development`。）

期望：末尾输出 `Packaged: ...\Build\Windows\...\FactoryCloud.exe`，并生成 `Build\exe-path.txt`。
```

- [ ] **Step 2: 写运行与排障文档**

`docs/run-and-troubleshoot.md`：

```markdown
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
```

- [ ] **Step 3: 写验收与标定文档**

`docs/acceptance.md`：

```markdown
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
若超出本机：按设计文档 6.3 节在第二台 GPU 机器运行同样的打包产物与 `start-stream.ps1 -SignallingUrl ws://<中心机IP>:8888 -StreamId node2-s1`，在 `config/sessions.json` 增加 `node2-s1` 即可。
```

- [ ] **Step 4: 更新 README**

`README.md`：

```markdown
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
- `web/` + `config/sessions.json`：极简入口页与会话配置
- `third_party/`、`Build/`、`logs/`：本机生成，不入库

## macOS 侧单测

```bash
node --test tests/
```
```

- [ ] **Step 5: 文档与脚本路径一致性检查**

Run:

```bash
node -e "
const fs=require('fs');
const refs=['scripts/check-env.ps1','scripts/setup-infra.ps1','scripts/start-server.ps1','scripts/stop-all.ps1','scripts/package.ps1','scripts/start-stream.ps1','scripts/start-streams.ps1','config/sessions.json'];
for (const p of refs) if (!fs.existsSync(p)) { console.error('missing', p); process.exit(1); }
for (const d of ['docs/windows-setup.md','docs/run-and-troubleshoot.md','docs/acceptance.md','README.md']) if (!fs.existsSync(d)) { console.error('missing', d); process.exit(1); }
console.log('docs references ok');
"
node --test tests/
```

Expected: `docs references ok`；测试 PASS。

- [ ] **Step 6: 提交**

```bash
git add README.md docs/windows-setup.md docs/run-and-troubleshoot.md docs/acceptance.md
git commit -m "docs: 添加 Windows 搭建、运行排障与验收标定文档"
```

---

### Task 7: Windows 实机里程碑 M1–M5 与标定迭代

**Files:**
- Modify: `docs/acceptance.md`（记录实测数据与结论）
- Modify: 视 Windows 输出修正 `Source/FactoryCloud/*`、`Config/*` 或 `scripts/*`

**Interfaces:**
- Consumes: Task 1–6 全部产物
- Produces: 通过 M4 四项单路验收与 M5 多路验收的实机记录、标定结论

- [ ] **Step 1: 用户在 Windows 上执行 M1（环境检查）**

Run: `.\scripts\check-env.ps1`
Expected: 全项 `PASS`，最后 `ENV OK`。失败项原样贴回后修正脚本/文档。

- [ ] **Step 2: 用户在 Windows 上执行 M2（基础设施 + 信令 + 入口页）**

Run: `.\scripts\setup-infra.ps1` 然后 `.\scripts\start-server.ps1`
Expected: `Infra ready.`；`Signalling server running (pid ...)`；浏览器打开 `http://localhost:8080/` 看到入口页与 3 个工位链接；`logs\signalling.out.log` 显示 8888（streamer）与 8080（player/http）监听。失败日志贴回后修正脚本。

- [ ] **Step 3: 用户在 Windows 上执行 M3（空关卡 + 编译 + 打包）**

Run: 编辑器保存 `Content/Maps/Factory` → `.\scripts\package.ps1 -Config Development`
Expected: 编译与打包成功，输出 `Packaged: ...FactoryCloud.exe` 且生成 `Build\exe-path.txt`。编译错误原样贴回后修正 C++/配置（注意核对 5.8 引擎中 `PixelStreaming2` 插件路径与 API 差异）。

- [ ] **Step 4: 用户在 Windows 上执行 M4（单路四项验收）**

Run: `.\scripts\start-stream.ps1 -StreamId s1`，另一台内网设备打开 `http://<笔记本内网IP>:8080/` → 工位 1。
Expected: `docs/acceptance.md` M4 四项全部打勾；相机方向/速度若反了或过快，调整 `FactoryCameraPawn.cpp` 的符号与 `MouseSensitivity`/`Speed` 后重新打包。

- [ ] **Step 5: 用户在 Windows 上执行 M5（2–3 路并发 + 标定）**

Run: `.\scripts\start-streams.ps1 -Count 2`，通过后 `.\scripts\start-streams.ps1 -Count 3 -Quality Low`。
Expected: 各浏览器独立操作互不影响；把 `nvidia-smi` 采样、播放器统计帧率、可用内存填入 `docs/acceptance.md` 的标定表并贴回。

- [ ] **Step 6: 记录标定结论并提交**

把实测数据写入 `docs/acceptance.md`，提交：

```bash
git add docs/acceptance.md Source Config scripts
git commit -m "test: 记录 Windows 笔记本单路/多路验收与资源标定结果"
```

---

## Self-Review

**1. Spec coverage**

| Spec 章节 | 覆盖任务 |
|---|---|
| 2.1 本期需求（内网浏览器、多路独立、占位场景、相机漫游、水平扩展基线、本机 1→2–3 路） | Task 1–7 |
| 3.1 选定方案（UE 5.8 + PS2 官方基础设施，含 UE5.8 分支事实修正） | Global Constraints、Task 2、Task 4 |
| 4 环境与约束（纯 C++、无二进制资产、Factory.umap 不入库、仅 Windows 验证 UE） | Global Constraints、Task 1 `.gitignore`、Task 3、Task 7 |
| 6.1 UE 工程与占位场景（几何体/动态光/相机/输入/QE/Shift/画质档/打包） | Task 2、Task 3、Task 5 `package.ps1` |
| 6.2 单路链路（信令/前端/入口页、StreamerId、H.264、四条验收、最小错误处理） | Task 1、Task 4、Task 5、Task 6、Task 7 |
| 6.3 多路与硬件（一人一路约定、start-streams、预检警告、标定表、集群扩展参数、带宽/编码上限说明） | Task 5、Task 6 `acceptance.md` 与 `run-and-troubleshoot.md` |
| 6.4 Windows 执行与验收（M1–M5、命令+期望输出+贴回、开发机仅静态检查） | Task 6、Task 7 |
| 7 数据与配置（sessions.json、logs、Build、third_party、Factory.umap 忽略） | Task 1、Task 2、Task 6 |
| 8 错误处理（脚本失败即停、预检、排障表、pid 校验不误杀） | Task 4、Task 5、Task 6 |
| 9 目录结构 | File Structure、Task 1–6 |
| 10 风险与缓解（版本对齐、显存降档、cook 基础几何体、防火墙、网络、静态检查范围） | Global Constraints、Task 4–7 |

无未覆盖的 spec 需求。

**2. Placeholder scan**

已检查无 `TBD`、`TODO`、未给出的代码、未定义的接口引用。所有脚本与 C++ 文件均给出完整内容；Windows 实机步骤给出确切命令与期望输出。

**3. Type / 接口一致性**

- `config/sessions.json` 字段 `server.playerPort` / `server.streamerPort` / `streams[].id` / `streams[].name`：Task 1 定义；Task 4/5 脚本读取一致。
- `web/app.js` 导出 `playerUrl`、`sessionListHtml`：Task 1 测试与 `web/index.html` 引用一致。
- 命令行参数：Task 3 C++ 解析 `-FactoryQuality=` / `-FactoryFps=`；Task 5 `start-stream.ps1` 传入 `-FactoryQuality=...` / `-FactoryFps=...`，一致。
- 插件名 `PixelStreaming2`：Global Constraints、Task 2 `.uproject`、Task 4 `check-env.ps1` 一致。
- pid/日志命名：Task 4 `stop-all.ps1` 读 `stream-*.pid` / `server.pid`；Task 4 `start-server.ps1` 写 `server.pid`；Task 5 `start-stream.ps1` 写 `stream-<id>.pid`，一致。
- `Build/exe-path.txt`：Task 5 `package.ps1` 写、`start-stream.ps1` 读，一致。
```
