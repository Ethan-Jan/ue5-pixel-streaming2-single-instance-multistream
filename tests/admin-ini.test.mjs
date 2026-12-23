// cook 清单写入：保留 ini 其他行与中文注释。
import test from 'node:test';
import assert from 'node:assert/strict';
import { mkdtemp, readFile, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { writeCookConfig } from '../admin/ini.mjs';

test('writes MapsToCook and GameDefaultMap without losing other lines', async () => {
  const dir = await mkdtemp(join(tmpdir(), 'admin-ini-'));
  const gameIni = join(dir, 'DefaultGame.ini'); const engineIni = join(dir, 'DefaultEngine.ini');
  await writeFile(gameIni, '; 注释\n[/Script/UnrealEd.ProjectPackagingSettings]\n+MapsToCook=(FilePath="/Game/Maps/Factory")\n+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")\n');
  await writeFile(engineIni, '[/Script/EngineSettings.GameMapsSettings]\nGameDefaultMap=/Game/Maps/Factory.Factory\nEditorStartupMap=/Game/Maps/Factory.Factory\n');
  await writeCookConfig({ gameIni, engineIni, maps: ['/Game/Maps/Factory', '/Game/Maps/PlantB'], defaultMap: '/Game/Maps/PlantB' });
  const game = await readFile(gameIni, 'utf8');
  assert.match(game, /\+MapsToCook=\(FilePath="\/Game\/Maps\/PlantB"\)/);
  assert.match(game, /\+DirectoriesToAlwaysCook=\(Path="\/Engine\/BasicShapes"\)/);
  const engine = await readFile(engineIni, 'utf8');
  assert.match(engine, /GameDefaultMap=\/Game\/Maps\/PlantB\.PlantB/);
  assert.match(engine, /EditorStartupMap=\/Game\/Maps\/Factory\.Factory/);
});
