// node --test vortex-extension/tests/     (no Vortex and no game needed)
// OGC_BIN=build/linux adds a check that the compilers know every option used.
'use strict';

const assert = require('node:assert');
const { execFileSync, spawnSync } = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const test = require('node:test');

const build = require('../build');
const games = require('../games');

function folder(t, files) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'ogc-vortex-'));
  t.after(() => fs.rmSync(root, { recursive: true, force: true }));
  for (const [name, text] of Object.entries(files)) {
    fs.mkdirSync(path.dirname(path.join(root, name)), { recursive: true });
    fs.writeFileSync(path.join(root, name), text);
  }
  return root;
}

const NGIO = '[GrassConfig]\r\nUse-grass-cache = True\r\nExtend-grass-count=false\r\n' +
  'Only-pregenerate-world-spaces = ""\r\n[RayCastConfig]\r\nRay-cast-height = 200\r\n; Ray-cast-depth = 9\r\n' +
  'Ray-cast-width = wide\r\nRay-cast-collision-layers = 1 2\r\nGrass-cliffs-enabled = 0\r\n';

test('NGIO settings, with its defaults for what is not set', (t) => {
  const data = folder(t, { 'skse/plugins/GrassControl.ini': NGIO, 'skse/plugins/NGIO-NG.dll': '' });
  const ngio = build.readNgio(data);
  assert.deepStrictEqual([ngio.installed, ngio.useCache, ngio.extendGrassCount, ngio.rayCast, ngio.cliffs],
    [true, true, false, true, false]);
  assert.deepStrictEqual(ngio.skip, ['DLC2ApocryphaWorld', 'DLC01Boneyard', 'WindhelmPitWorldspace']);
  assert.deepStrictEqual(build.rayArguments(ngio), ['--ngio-ray-height', '200', '--ngio-collision-layers', '1 2',
    '--ngio-ray-width', '0']);
  const none = build.readNgio(folder(t, {}));
  assert.deepStrictEqual([none.installed, none.useCache, none.extendGrassCount, none.cliffs], [false, false, true, true]);
  assert.deepStrictEqual(build.rayArguments(none), []);
});

test('settings follow NGIO until the user changes them', (t) => {
  const ngio = build.readNgio(folder(t, {}));
  const options = build.withDefaults(games.skyrim, {}, ngio);
  assert.strictEqual(options.extendGrassCount, true);
  const saved = build.toSave(games.skyrim, { ...options, mode: 'ngio', skip: 'Tamriel' }, ngio);
  assert.deepStrictEqual(saved, { mode: 'ngio', skipUnreadable: true, skip: 'Tamriel' });
  assert.strictEqual(build.withDefaults(games.skyrim, saved, ngio).skip, 'Tamriel');
});

test('Skyrim command line', (t) => {
  const ngio = build.readNgio(folder(t, {}));
  const line = (options, settings) => build.compilerArguments(games.skyrim,
    { ...build.withDefaults(games.skyrim, {}, ngio), ...options }, { game: '/g', pluginsTxt: '/p', iniFolder: '/i' },
    '/out', settings ?? ngio).join(' ');
  const start = '--game /g --plugins-txt /p --ini-folder /i --mode';
  const grass = `--generate-grass ${path.join('/out', 'Grass')} --ngio-extend-grass-count --skip-unreadable-grass-models`;
  const skip = '--skip-worldspaces DLC2ApocryphaWorld;DLC01Boneyard;WindhelmPitWorldspace';
  assert.strictEqual(line({}), `${start} engine-matching ${grass} ${skip}`);
  assert.strictEqual(line({ mode: 'ngio' }), `${start} object-aware ${grass} ${skip} --ngio-grass-cliffs`);
  assert.strictEqual(line({ mode: 'improved', only: 'Tamriel' }),
    `${start} object-aware ${grass} --only-worldspaces Tamriel --improved`);
  assert.match(line({ mode: 'ngio' }, { ...ngio, rayCast: false }), /engine-matching/);
});

test('New Vegas and Oblivion command lines', () => {
  const line = (key, options) => build.compilerArguments(games[key],
    { ...build.withDefaults(games[key], {}), ...options }, { game: '/g' }, '/out').join(' ');
  const out = `--out ${path.join('/out', 'Grass')}`;
  assert.strictEqual(line('fallout-nv', {}), `--game /g ${out} --density 4`);
  assert.strictEqual(line('fallout-nv', { land: true, trees: true, checkObjects: false }), `--game /g ${out} --density 4 ` +
    `--keep-in-objects --lod-parts land,trees --lod ${path.join('/out', 'Distance')} ` +
    `--lod-archive ${path.join('/out', 'Grass', 'Distance')} --lod-textures 1024 --lod-detail medium`);
  assert.strictEqual(line('oblivion', { objects: true }),
    `--game /g ${out} --density 2 --lod-parts objects --lod ${path.join('/out', 'Distance')}`);
});

test('the compilers know every option', { skip: process.env.OGC_BIN === undefined }, (t) => {
  const all = { land: true, objects: true, trees: true, checkObjects: false, only: 'Tamriel', cliffs: true };
  const ngio = build.readNgio(folder(t, { 'SKSE/Plugins/GrassControl.ini': NGIO }));
  for (const [key, game] of Object.entries(games)) {
    const help = execFileSync(path.join(process.env.OGC_BIN, game.program), ['--help'], { encoding: 'utf8' });
    for (const mode of ['vanilla', 'ngio', 'improved']) {
      const options = { ...build.withDefaults(game, {}, ngio), ...all, mode };
      for (const only of ['Tamriel', '']) {
        build.compilerArguments(game, { ...options, only }, { game: 'g', pluginsTxt: 'p', iniFolder: 'i' }, 'o', ngio)
          .filter((a) => a.startsWith('--')).forEach((a) => assert.ok(help.includes(`${a} `), `${key}: ${a}`));
      }
    }
  }
});

test('the output of the compilers', () => {
  const plain = new build.Output(games.oblivion);
  plain.line('skipped [Bad Mod.esp] Tamriel cell 1 2: not placed: x');
  plain.line('[  5.7 s] 61 files written');
  assert.deepStrictEqual([plain.files, plain.skipped, plain.log.length], [61, { 'Bad Mod.esp': 1 }, 2]);
  plain.error('error: --density: bad value x\nusage: ...');
  assert.deepStrictEqual(plain.errors, ['--density: bad value x']);

  const events = new build.Output(games.skyrim);
  events.line('{"event":"progress","stage":"place","completed":1,"total":2}');
  events.line('{"event":"failed-cells","cells":3,"records":[{"plugin":"A.esp"}]}');
  events.line('{"event":"complete","files_published":12,"files_failed":0}');
  assert.deepStrictEqual(events.progress, { stage: 'Placing grass', percent: 55 });
  assert.deepStrictEqual([events.files, events.skipped], [12, { 'A.esp': 3 }]);
});

test('running: a wrong option, a missing program, stopping', async () => {
  const run = (args, onStart) => build.run(games.oblivion, process.execPath, args, () => undefined, onStart ?? (() => undefined));
  const bad = await run(['-e', 'console.error("error: no such thing"); process.exit(2)']);
  assert.deepStrictEqual(bad.errors, ['no such thing']);
  const good = await run(['-e', 'console.log("[  1.0 s] 2 files written"); console.error("note: x")']);
  assert.deepStrictEqual([good.errors, good.files], [[], 2]);
  const stopped = await run(['-e', 'setTimeout(() => {}, 60000)'], (stop) => stop());
  assert.strictEqual(stopped.stopped, true);
  await assert.rejects(build.run(games.oblivion, '/no/such/program', [], () => undefined, () => undefined));
});

test('installing keeps what the player changed and breaks links to old files', async (t) => {
  const root = folder(t, {
    'files/GrassCacheOB.dll': 'new', 'files/GrassCacheOB.ini': '[DistantGrass]\r\nCells=12\r\n',
    'mod/OBSE/Plugins/GrassCacheOB.dll': 'old',
    'mod/OBSE/Plugins/GrassCacheOB.ini': '[DistantGrass]\r\nCells=5\r\nMine=1\r\n[DistantTrees]\r\nAsFarAsObjects=0\r\n',
    'mod/Grass/Old.obgrass': '', 'mod/meshes/old.nif': '', 'mod/readme.txt': 'mine',
    'build/Grass/Tamriel.obgrass': 'grass', 'build/Distance/DistantLOD/a.lod': '',
  });
  const deployed = path.join(root, 'deployed.dll');
  fs.linkSync(path.join(root, 'mod/OBSE/Plugins/GrassCacheOB.dll'), deployed);
  const mod = path.join(root, 'mod');
  await build.install(games.oblivion, { cells: 10, thin: true, trees: true }, path.join(root, 'build'), mod,
    path.join(root, 'files'));
  assert.deepStrictEqual(fs.readdirSync(mod).sort(), ['DistantLOD', 'Grass', 'OBSE', 'readme.txt']);
  assert.deepStrictEqual(fs.readdirSync(path.join(mod, 'Grass')), ['Tamriel.obgrass']);
  assert.strictEqual(fs.readFileSync(path.join(mod, 'OBSE/Plugins/GrassCacheOB.dll'), 'utf8'), 'new');
  assert.strictEqual(fs.readFileSync(deployed, 'utf8'), 'old');
  assert.strictEqual(fs.readFileSync(path.join(mod, 'OBSE/Plugins/GrassCacheOB.ini'), 'utf8'),
    '[DistantGrass]\r\nThinWithDistance=1\r\nCells=10\r\nMine=1\r\n[DistantTrees]\r\nAsFarAsObjects=1\r\n');
});

test('warnings', (t) => {
  const root = folder(t, { 'Data/grass/Tamriel.obgrass': '', 'obse_loader.exe': '' });
  const notes = build.warnings(games.oblivion, { trees: true }, path.join(root, 'Data'));
  assert.strictEqual(notes.length, 3);
  assert.match(notes[0], /1 grass cache files/);
  assert.match(notes[1], /Unofficial Oblivion Patch/);
  assert.match(notes[2], /Without Land/);
  const skyrim = build.warnings(games.skyrim, { mode: 'ngio' }, folder(t, {}), build.readNgio(folder(t, {})));
  assert.match(skyrim.at(-1), /NGIO\) was not found/);
});

test('every script can be read', () => {
  for (const name of ['index.js', 'build.js', 'games.js']) {
    assert.strictEqual(spawnSync(process.execPath, ['--check', path.join(__dirname, '..', name)]).status, 0);
  }
});
