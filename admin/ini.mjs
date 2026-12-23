// 重建前按 scene.maps 写 cook 清单与默认地图；保留文件里其余行与中文注释。
import { readFile, writeFile } from 'node:fs/promises';

export async function writeCookConfig({ gameIni, engineIni, maps, defaultMap }) {
  const game = (await readFile(gameIni, 'utf8')).split(/\r?\n/);
  const kept = game.filter((l) => !l.startsWith('+MapsToCook='));
  const idx = kept.findIndex((l) => l.startsWith('[/Script/UnrealEd.ProjectPackagingSettings]'));
  const lines = maps.map((m) => `+MapsToCook=(FilePath="${m}")`);
  kept.splice(idx + 1, 0, ...lines);
  await writeFile(gameIni, kept.join('\n'), 'utf8');

  const leaf = defaultMap.split('/').pop();
  const engine = (await readFile(engineIni, 'utf8')).split(/\r?\n/)
    .map((l) => (l.startsWith('GameDefaultMap=') ? `GameDefaultMap=${defaultMap}.${leaf}` : l));
  await writeFile(engineIni, engine.join('\n'), 'utf8');
}
