import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

// PowerShell 5.1 只能在 Windows 运行，这里沿用 startup-args.test.mjs 的源码级契约检查约定。
const commonPath = fileURLToPath(new URL('../scripts/lib/common.ps1', import.meta.url));
const source = readFileSync(commonPath, 'utf8');

test('引擎目录不写死任何磁盘路径', () => {
  // 注册表键名形如 'HKLM:\SOFTWARE\...' 也含冒号，故只禁止「引号 + 单字母盘符 + 反斜杠」。
  assert.doesNotMatch(source, /['"][A-Za-z]:\\/);
});

test('引擎目录由 Epic Launcher 注册表登记项与显式覆盖共同决定', () => {
  // Launcher 安装：HKLM\SOFTWARE\EpicGames\Unreal Engine\<版本>\InstalledDirectory。
  assert.match(source, /HKLM:\\SOFTWARE\\EpicGames\\Unreal Engine/);
  assert.match(source, /InstalledDirectory/);
  // 源码编译安装：HKCU\Software\Epic Games\Unreal Engine\Builds。
  assert.match(source, /HKCU:\\Software\\Epic Games\\Unreal Engine\\Builds/);
  // 显式覆盖优先，且版本偏好取自 .uproject 的 EngineAssociation。
  assert.match(source, /env:UE_ROOT/);
  assert.match(source, /EngineAssociation/);
});
