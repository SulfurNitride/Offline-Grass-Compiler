// What does not need Vortex: settings, the compiler's command line, running it
// and putting its files into the mod's folder.
'use strict';

const { spawn } = require('child_process');
const fs = require('fs');
const path = require('path');

// What a build replaces in the mod. Everything else in it stays.
const OUTPUT_FOLDERS = ['Grass', 'DistantLOD', 'Meshes', 'Textures'];
const PARTS = ['land', 'objects', 'trees'];

// Files --------------------------------------------------------------------

/** The path below `root` with these names in any case, or undefined. */
function find(root, names) {
  let found = root;
  for (const name of names) {
    let entries;
    try {
      entries = fs.readdirSync(found);
    } catch (err) {
      return undefined;
    }
    const entry = entries.includes(name) ? name
      : entries.find((e) => e.toLowerCase() === name.toLowerCase());
    if (entry === undefined) {
      return undefined;
    }
    found = path.join(found, entry);
  }
  return found;
}

function exists(file) {
  return file !== undefined && fs.existsSync(file);
}

// NGIO's settings ------------------------------------------------------------
// As mo2-plugin/offline_grass_compiler/inputs.py reads them, with the same rules
// as NGIO's own reader (ADR 0127). What the file does not set is left to the
// compiler, whose defaults are NGIO's.

const RAY_SETTINGS = [
  ['Ray-cast-height', '--ngio-ray-height', true],
  ['Ray-cast-depth', '--ngio-ray-depth', true],
  ['Ray-cast-collision-layers', '--ngio-collision-layers', false],
  ['Ray-cast-width', '--ngio-ray-width', true],
  ['Ray-cast-width-multiplier', '--ngio-ray-width-multiplier', true],
  ['Ray-cast-ignore-forms', '--ngio-ignore-forms', false],
  ['Ray-cast-ignore-grass-forms', '--ngio-ignore-grass-forms', false],
  ['Grass-cliffs-forms', '--ngio-grass-cliff-forms', false],
];
const NGIO_SKIPPED = 'DLC2ApocryphaWorld;DLC01Boneyard;WindhelmPitWorldspace';

function parseIni(text) {
  const values = {};
  let section = '';
  for (const raw of text.replace(/^\uFEFF/, '').split(/\r\n|\r|\n/)) {
    const line = raw.trim();
    if (line === '' || line[0] === ';' || line[0] === '#') {
      continue;
    }
    if (line[0] === '[') {
      const close = line.indexOf(']');
      if (close > 0) {
        section = line.slice(1, close).trim().toLowerCase();
      }
      continue;
    }
    const equals = line.indexOf('=');
    if (equals > 0) {
      values[`${section}/${line.slice(0, equals).trim().toLowerCase()}`] = line.slice(equals + 1).trim();
    }
  }
  return values;
}

/** NGIO's GrassControl.ini in this Data folder. */
function readNgio(data) {
  const plugins = find(data, ['SKSE', 'Plugins']);
  const has = (name) => plugins !== undefined && find(plugins, [name]) !== undefined;
  const ini = plugins === undefined ? undefined : find(plugins, ['GrassControl.ini']);
  const values = ini === undefined ? {} : parseIni(fs.readFileSync(ini, 'utf8'));
  const text = (section, key, normal) => values[`${section}/${key}`.toLowerCase()] ?? normal;
  const flag = (section, key, normal) => /^([ty1]|on)/i.test(text(section, key, normal));
  const names = (value) => value.replace(/^["\s]+|["\s]+$/g, '').split(';').filter((n) => n !== '');
  const only = names(text('GrassConfig', 'Only-pregenerate-world-spaces', ''));
  return {
    installed: has('NGIO-NG.dll') || has('GrassControl.dll'),
    text,
    useCache: flag('GrassConfig', 'Use-grass-cache', 'false'),
    extendGrassCount: flag('GrassConfig', 'Extend-grass-count', 'true'),
    superDense: flag('GrassConfig', 'Super-dense-grass', 'false'),
    rayCast: flag('RayCastConfig', 'Ray-cast-enabled', 'true'),
    cliffs: flag('RayCastConfig', 'Grass-cliffs-enabled', 'true'),
    textureForms: text('RayCastConfig', 'Ray-cast-texture-forms', ''),
    maxTypes: parseInt(text('GrassConfig', 'Ensure-max-grass-types-setting', '-1'), 10) || 0,
    minSize: parseInt(text('GrassConfig', 'Overwrite-min-grass-size', '-1'), 10) || 0,
    only,
    skip: only.length > 0 ? [] : names(text('GrassConfig', 'Skip-pregenerate-world-spaces', NGIO_SKIPPED)),
  };
}

function rayArguments(ngio) {
  const result = [];
  for (const [key, option, number] of RAY_SETTINGS) {
    const value = ngio.text('RayCastConfig', key, undefined);
    if (value === undefined) {
      continue;
    }
    if (!number) {
      result.push(option, value);
      continue;
    }
    // NGIO reads what is not a number as 0.
    const parsed = value === '' || Number.isNaN(Number(value)) ? 0 : Number(value);
    if (parsed < 0 || parsed > 1000000) {
      throw new Error(`${key} = ${value} in GrassControl.ini is not supported (a number from 0 to 1000000).`);
    }
    result.push(option, String(parsed));
  }
  return result;
}

// Command line -----------------------------------------------------------------

function clampNumber(value, low, high, normal) {
  const number = Math.round(Number(value));
  return value === '' || Number.isNaN(number) ? normal : Math.min(high, Math.max(low, number));
}

/** The settings that come from NGIO's own. */
function ngioDefaults(ngio) {
  return {
    extendGrassCount: ngio.extendGrassCount,
    cliffs: ngio.cliffs,
    only: ngio.only.join(';'),
    skip: ngio.skip.join(';'),
  };
}

/** What to save: what is as in NGIO's settings goes on following them. */
function toSave(game, options, ngio) {
  if (game.plugin !== undefined) {
    return options;
  }
  const follows = ngioDefaults(ngio);
  return Object.fromEntries(Object.entries(options).filter(([key, value]) => follows[key] !== value));
}

/** What the user can choose, with the defaults for what was not saved. */
function withDefaults(game, saved, ngio) {
  if (game.plugin === undefined) {
    return { mode: 'vanilla', skipUnreadable: true, ...ngioDefaults(ngio), ...saved };
  }
  return {
    density: game.density, cells: 12, checkObjects: true, thin: false,
    land: false, objects: false, trees: false,
    detail: game.details?.[0], textures: game.textures?.[0],
    ...saved,
  };
}

function chosenParts(options) {
  return PARTS.filter((part) => options[part]);
}

/** `where`: { game, pluginsTxt, iniFolder }, the last two only when known. */
function compilerArguments(game, options, where, outputFolder, ngio) {
  const args = ['--game', where.game];
  if (where.pluginsTxt !== undefined) {
    args.push('--plugins-txt', where.pluginsTxt);
  }
  if (where.iniFolder !== undefined) {
    args.push('--ini-folder', where.iniFolder);
  }
  if (game.plugin === undefined) {
    const improved = options.mode === 'improved';
    // With NGIO's ray cast off, NGIO keeps grass out of nothing.
    const aware = improved || (options.mode === 'ngio' && ngio.rayCast);
    args.push('--mode', aware ? 'object-aware' : 'engine-matching',
      '--generate-grass', path.join(outputFolder, 'Grass'));
    if (options.extendGrassCount) {
      args.push('--ngio-extend-grass-count');
    }
    if (options.skipUnreadable) {
      args.push('--skip-unreadable-grass-models');
    }
    if (options.only) {
      args.push('--only-worldspaces', options.only);
    } else if (options.skip) {
      args.push('--skip-worldspaces', options.skip);
    }
    if (aware) {
      args.push(...rayArguments(ngio));
      if (improved) {
        args.push('--improved');
      } else if (options.cliffs) {
        args.push('--ngio-grass-cliffs');
      }
    }
    return args;
  }
  args.push('--out', path.join(outputFolder, 'Grass'), '--density', String(options.density));
  if (!options.checkObjects) {
    args.push('--keep-in-objects');
  }
  const parts = chosenParts(options);
  if (parts.length > 0) {
    args.push('--lod-parts', parts.join(','), '--lod', path.join(outputFolder, 'Distance'));
    if (game.distanceArchive !== undefined) {
      args.push('--lod-archive', path.join(outputFolder, 'Grass', game.distanceArchive));
    }
    if (game.textures !== undefined) {
      args.push('--lod-textures', String(options.textures));
    }
    if (game.details !== undefined) {
      args.push('--lod-detail', options.detail);
    }
  }
  return args;
}

/** What the user should know before the build. `data`: without our own mod. */
function warnings(game, options, data, ngio) {
  const notes = [];
  if (!exists(find(path.dirname(data), [game.extender.file]))) {
    notes.push(`${game.extender.name} (${game.extender.file}) was not found in the game's folder. ` +
      'The game uses the new grass only when it runs with it.');
  }
  const grass = find(data, ['Grass']);
  const others = grass === undefined ? 0
    : fs.readdirSync(grass).filter((n) => n.toLowerCase().endsWith(game.cacheExtension)).length;
  if (others > 0) {
    notes.push(`The game's Data\\Grass folder already has ${others} grass cache files from another mod or tool, ` +
      'which would mix with the new ones. Disable that mod or delete the files.');
  }
  if (game.plugin === undefined) {
    if (!ngio.installed) {
      notes.push('No Grass In Objects (NGIO) was not found. The game only loads grass caches with NGIO and ' +
        'its Use-grass-cache setting.');
      return notes;
    }
    if (!ngio.useCache) {
      notes.push('NGIO\'s Use-grass-cache is off, so the game will ignore these files. Set ' +
        'Use-grass-cache = True in GrassControl.ini.');
    }
    if (ngio.superDense) {
      notes.push('NGIO\'s Super-dense-grass is on; the compiler does not model it.');
    }
    if (ngio.maxTypes > 0) {
      notes.push('NGIO\'s Ensure-max-grass-types-setting is set; the compiler uses the INI\'s ' +
        'iMaxGrassTypesPerTexure instead.');
    }
    if (ngio.minSize >= 0) {
      notes.push('NGIO\'s Overwrite-min-grass-size is set; the compiler uses the INI\'s iMinGrassSize instead.');
    }
    if (options.mode !== 'vanilla') {
      if (options.mode === 'ngio' && !ngio.rayCast) {
        notes.push('NGIO\'s ray cast is off, so NGIO itself does not keep grass out of objects: Match NGIO ' +
          'builds Match Vanilla\'s output.');
      }
      if (ngio.textureForms !== '') {
        notes.push('NGIO\'s Ray-cast-texture-forms is set but not applied yet: grass still grows on those textures.');
      }
      const configs = fs.readdirSync(data).filter((n) => n.includes('_NGIO') && n.toLowerCase().endsWith('.ini'));
      if (configs.length > 0) {
        notes.push(`NGIO object configs are not applied yet: ${configs.join(', ')}.`);
      }
    }
    return notes;
  }
  const parts = chosenParts(options);
  for (const need of game.needs) {
    if ((need.part === 'any' ? parts.length > 0 : parts.includes(need.part)) && !exists(find(data, need.file))) {
      notes.push(`The distant view needs "${need.name}", which was not found.`);
    }
  }
  for (const part of parts) {
    if (game.notes[part] !== undefined) {
      notes.push(game.notes[part]);
    }
  }
  if (parts.length > 0 && !parts.includes('land')) {
    notes.push('Without Land, some distant objects and trees float over the game\'s rough distant land or sink into it.');
  }
  return notes;
}

// Running ----------------------------------------------------------------------

/** Reads the compilers' output: Skyrim's events (one JSON object a line) or plain lines. */
class Output {
  constructor(game) {
    this.events = game.plugin === undefined;
    this.log = [];
    this.errors = [];
    this.files = 0;
    this.failed = 0;
    this.skipped = {};  // plugin or archive -> how much of it was left out
    this.progress = undefined;  // { stage, percent }
  }

  skip(name, count) {
    this.skipped[name] = (this.skipped[name] ?? 0) + count;
  }

  line(text) {
    if (!this.events) {
      this.log.push(text);
      let match = /\] (\d+) files written$/.exec(text);
      if (match !== null) {
        this.files = Number(match[1]);
      }
      match = /^skipped \[(.+?\.(?:es[mp]|bsa)|.+?)\] /i.exec(text);
      if (match !== null) {
        this.skip(match[1], 1);
      }
      return;
    }
    if (text.includes('"event":"cell"')) {
      return;
    }
    let event;
    try {
      event = JSON.parse(text);
    } catch (err) {
      return;
    }
    if (event.event === 'progress') {
      const [from, to, stage] = Output.STAGES[event.stage] ?? [];
      if (stage !== undefined) {
        const share = event.total ? (event.completed ?? 0) / event.total : 0;
        this.progress = { stage, percent: Math.round(from + (to - from) * share) };
      }
      return;
    }
    this.log.push(text);
    if (event.event === 'error') {
      this.errors.push(String(event.message));
    } else if (event.event === 'complete') {
      this.files = event.files_published ?? 0;
      this.failed = event.files_failed ?? 0;
    } else if (event.event === 'failed-cells') {
      this.skip(event.records?.[0]?.plugin ?? '?', event.cells ?? 0);
    } else if (event.event === 'landscape-failure') {
      this.skip(event.plugin ?? '?', 1);
    }
  }

  /** Text on stderr: notes, or why it stopped; the usage may follow. */
  error(text) {
    for (const line of text.split(/\r?\n/).filter((l) => l !== '')) {
      this.log.push(line);
      if (line.startsWith('error: ')) {
        this.errors.push(line.slice('error: '.length));
      }
    }
  }
}
// Share of the progress bar for each of the compiler's stages, in percent.
Output.STAGES = {
  scan: [0, 8, 'Reading plugins'],
  plan: [8, 40, 'Planning cells'],
  place: [40, 70, 'Placing grass'],
  assemble: [70, 85, 'Assembling caches'],
  write: [85, 100, 'Writing files'],
};

/** Runs the compiler. `onProgress(output)` comes with each piece of output;
 *  `onStart(stop)` gives a function that stops it. Resolves with the Output,
 *  `stopped` set if it was. */
function run(game, program, args, onProgress, onStart) {
  return new Promise((resolve, reject) => {
    const output = new Output(game);
    output.log.push(`${path.basename(program)} ${args.map((a) => (/[\s;]/.test(a) ? `"${a}"` : a)).join(' ')}`);
    const child = spawn(program, args, { windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'] });
    let rest = '';
    let errors = '';
    child.stdout.setEncoding('utf8');
    child.stderr.setEncoding('utf8');
    child.stdout.on('data', (data) => {
      const lines = (rest + data).split(/\r?\n/);
      rest = lines.pop();
      lines.filter((l) => l !== '').forEach((l) => output.line(l));
      onProgress(output);
    });
    child.stderr.on('data', (data) => { errors += data; });
    child.on('error', reject);
    child.on('close', (code) => {
      if (rest !== '') {
        output.line(rest);
      }
      output.error(errors);
      output.code = code;
      if (!output.stopped && output.errors.length === 0) {
        if (code !== 0) {
          output.errors.push(errors.trim() || `The compiler stopped with code ${code}.`);
        } else if (output.failed > 0) {
          output.errors.push(`${output.failed} files could not be written.`);
        } else if (output.files === 0) {
          output.errors.push('No grass was found in this load order.');
        }
      }
      resolve(output);
    });
    onStart(() => {
      output.stopped = true;
      child.kill();
    });
  });
}

// Installing -------------------------------------------------------------------

/** The plugin's ini with one value changed; everything else stays. */
function iniWith(text, section, key, value) {
  const line = new RegExp(`^([ \\t]*${key}[ \\t]*=)[^\\r\\n]*`, 'mi');
  if (line.test(text)) {
    return text.replace(line, (all, start) => `${start}${value}`);
  }
  // Into the section that is there: Windows reads only the first of a name.
  const header = new RegExp(`^[ \\t]*\\[${section}\\][^\\r\\n]*`, 'mi');
  return header.test(text) ? text.replace(header, (all) => `${all}\r\n${key}=${value}`)
    : `${text.trimEnd()}\r\n\r\n[${section}]\r\n${key}=${value}\r\n`;
}

/** Moves a finished build into the mod's folder, with the game's plugin beside it. */
async function install(game, options, buildFolder, modFolder, gameFiles) {
  const { mkdir, rm, rename, copyFile, readFile, writeFile } = fs.promises;
  await mkdir(modFolder, { recursive: true });
  for (const name of game.plugin === undefined ? ['Grass'] : OUTPUT_FOLDERS) {
    const old = find(modFolder, [name]);
    if (old !== undefined) {
      await rm(old, { recursive: true, force: true, maxRetries: 5 });
    }
    const made = path.join(buildFolder, ...(name === 'Grass' ? [name] : ['Distance', name]));
    if (exists(made)) {
      await rename(made, path.join(modFolder, name));
    }
  }
  if (game.plugin === undefined) {
    return;
  }
  const folder = path.join(modFolder, ...game.plugin.folder);
  await mkdir(folder, { recursive: true });
  // New files, not new content: Vortex' links to the old ones must not change.
  const dll = path.join(folder, `${game.plugin.name}.dll`);
  await rm(dll, { force: true });
  await copyFile(path.join(gameFiles, `${game.plugin.name}.dll`), dll);
  // An ini from an earlier build keeps what the player changed in it.
  const ini = path.join(folder, `${game.plugin.name}.ini`);
  let text = await readFile(exists(ini) ? ini : path.join(gameFiles, `${game.plugin.name}.ini`), 'latin1');
  text = iniWith(text, 'DistantGrass', 'Cells', options.cells);
  text = iniWith(text, 'DistantGrass', 'ThinWithDistance', options.thin ? 1 : 0);
  if (game.treesAsObjects) {
    text = iniWith(text, 'DistantTrees', 'AsFarAsObjects', options.trees ? 1 : 0);
  }
  await rm(ini, { force: true });
  await writeFile(ini, text, 'latin1');
}

module.exports = {
  Output, chosenParts, clampNumber, compilerArguments, exists, find, iniWith, install, parseIni, rayArguments,
  readNgio, run, toSave, warnings, withDefaults,
};
