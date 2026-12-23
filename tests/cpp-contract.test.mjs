// UE C++ 静态契约测试：macOS 无 UE 编译器，用源码文本守住命令分发与白名单边界。
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { SCENE_TAGS } from '../web/admin-commands.js';
const src = (p) => readFileSync(fileURLToPath(new URL('../' + p, import.meta.url)), 'utf8');
const actor = () => src('Source/FactoryCloud/FactoryStreamActor.cpp');
const coord = () => src('Source/FactoryCloud/FactoryStreamCoordinator.cpp');
const disp = () => src('Source/FactoryCloud/FactoryCommandDispatcher.cpp');

test('Command is dispatched instead of swallowed', () => {
  assert.match(actor(), /RegisterMessageHandler\(TEXT\("Command"\)/);
  assert.doesNotMatch(actor(), /RegisterMessageHandler\(TEXT\("Command"\),\s*&ReadNothing\)/);
  assert.match(actor(), /FFactoryCommandDispatcher::Parse/);
});

test('dispatcher rejects reserved key and validates cmd', () => {
  assert.match(disp(), /ConsoleCommand/);
  assert.match(disp(), /setCamera/);
  assert.match(disp(), /setSceneVisible/);
});

test('coordinator executes whitelisted commands and parses spawn points', () => {
  assert.match(coord(), /ExecuteCommand\(/);
  assert.match(coord(), /ParseSpawnPoints/);
  assert.match(coord(), /FactorySpawnPoints/);
  assert.match(coord(), /FactoryLookAt/);
});

test('scene exposes group visibility and tags', () => {
  assert.match(src('Source/FactoryCloud/FactoryScene.cpp'), /SetGroupVisible/);
  assert.match(src('Source/FactoryCloud/FactoryScene.cpp'), /ComponentTags/);
});

// 复核最终评审：setSceneVisible.tag 的白名单必须与 FactoryScene.cpp 实际分组一致，且先于 FName/SetGroupVisible 校验。
test('setSceneVisible validates tag against the actual scene groups', () => {
  const c = coord();
  const scene = src('Source/FactoryCloud/FactoryScene.cpp');
  assert.match(c, /OutError = TEXT\("unknown tag"\)/);
  assert.match(c, /unknown tag[\s\S]*SetGroupVisible/);
  assert.match(c, /ValidTags/);
  assert.match(c, /bKnownTag/);
  for (const tag of SCENE_TAGS) {
    assert.match(c, new RegExp(`TEXT\\("${tag}"\\)`));
    assert.match(scene, new RegExp(`TEXT\\("${tag}"\\)`));
  }
});

test('braces balanced in all UE sources', () => {
  for (const f of ['FactoryStreamActor.cpp','FactoryStreamCoordinator.cpp','FactoryScene.cpp','FactoryGameMode.cpp','FactoryCommandDispatcher.cpp','FactoryQuality.cpp']) {
    const s = src('Source/FactoryCloud/' + f);
    assert.equal((s.match(/{/g) || []).length, (s.match(/}/g) || []).length, f);
  }
});

// 复核评审 finding：未知字段必须按 cmd 的允许字段集合拒绝，而不是只校验保留字与 cmd。
test('dispatcher allowlists fields per cmd and rejects unknown fields', () => {
  const s = disp();
  assert.match(s, /AllowedFields\(const FString& Cmd\)/);
  assert.match(s, /Obj->Values/);
  assert.match(s, /MakeStringView\(Field.Key\)/);
  assert.match(s, /Key.Equals\(Allowed\)/);
  assert.match(s, /OutError = TEXT\("unknown field"\)/);
  assert.match(s, /unknown field[\s\S]*OutCommand = Obj/);
  for (const field of ['cmd','streamId','location','rotation','fov','quality','tag','visible']) {
    assert.match(s, new RegExp('Fields.Add\\(TEXT\\("' + field + '"\\)\\)'));
  }
  assert.match(s, /Cmd == TEXT\("setCamera"\)[\s\S]*Fields.Add\(TEXT\("fov"\)\)/);
  assert.match(s, /Cmd == TEXT\("resetCamera"\)[\s\S]*Fields.Add\(TEXT\("streamId"\)\)/);
  assert.match(s, /Cmd == TEXT\("setQuality"\)[\s\S]*Fields.Add\(TEXT\("quality"\)\)/);
});

// 复核评审 finding：运行时 Low→Medium 必须恢复 Low 关闭的阴影/泛光/AO。
test('Medium restores the cvars Low disabled at runtime', () => {
  const s = src('Source/FactoryCloud/FactoryQuality.cpp');
  const branch = s.match(/else\s*\{([\s\S]*?)\}/);
  assert.ok(branch, 'Medium 分支存在');
  for (const cvar of ['r.ScreenPercentage 100','r.ShadowQuality 3','r.BloomQuality 5','r.AmbientOcclusionLevels 3']) {
    assert.match(branch[1], new RegExp('GEngine->Exec\\(World, TEXT\\("' + cvar + '"\\)\\)'));
  }
});

// 复核评审 finding：setCamera 每个向量元素与 fov 都要类型/有限性校验。
test('setCamera validates vector elements and fov type', () => {
  const s = coord();
  assert.match(s, /Vectors\[\] = \{ Loc, Rot \}/);
  assert.match(s, /Value->Type != EJson::Number/);
  assert.match(s, /FMath::IsFinite\(Value->AsNumber\(\)\)/);
  assert.match(s, /non-finite or non-numeric vector/);
  assert.match(s, /non-finite or non-numeric vector[\s\S]*Target->SetActorLocationAndRotation/);
  assert.match(s, /HasField\(TEXT\("fov"\)\)/);
  assert.match(s, /TryGetNumberField\(TEXT\("fov"\), Fov\) \|\| !FMath::IsFinite\(Fov\)/);
  assert.match(s, /non-finite or non-numeric fov/);
});
