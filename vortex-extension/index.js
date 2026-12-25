// The Vortex extension of the Offline Grass Compiler, for one game: a button on
// the Mods page that builds the grass and installs it as a mod.
// Vortex puts mods into the game's Data folder, so the compiler reads the game
// as it is there (--game); the build is always deployed first.
'use strict';

const fs = require('fs');
const path = require('path');
const { createAction } = require('redux-act');
const { actions, log, selectors, util } = require('vortex-api');
const build = require('./build');

const { game: GAME_KEY } = require('./game.json');
const { version: VERSION } = require('./info.json');
const GAME = require('./games')[GAME_KEY];

const TITLE = 'Offline Grass Compiler';
const MOD_ID = `offline-grass-${GAME_KEY}`;
const NOTIFICATION = `${MOD_ID}-build`;
const ISSUES = 'https://github.com/SulfurNitride/Offline-Grass-Compiler/issues';
// Vortex writes plugins.txt a moment after a deployment.
const PLUGINS_DELAY_MS = 2000;

const setOptions = createAction(`SET_OFFLINE_GRASS_${GAME_KEY.toUpperCase()}`, (options) => ({ options }));
const SETTINGS = ['settings', MOD_ID];
const reducer = {
  reducers: { [setOptions]: (state, payload) => ({ ...state, options: payload.options }) },
  defaults: { options: {} },
};

class Stopped extends Error {}

let running = false;

// The window ---------------------------------------------------------------------

const input = (id, label, value, type) => ({ id, label, type: type ?? 'text', value: String(value ?? '') });
const box = (id, text, value) => ({ id, text, value: value === true });

function skyrimWindow(options) {
  return {
    text: 'Builds the grass caches of the active profile without starting the game.\n\n' +
      'Match Vanilla: the game\'s own grass, byte for byte; it grows through rocks and floors.\n' +
      'Match NGIO: grass kept out of rocks, buildings and roads, like a No Grass In Objects precache.\n' +
      'Improved: Match NGIO with less grass clipping through objects.\n\n' +
      'The other settings start as your GrassControl.ini has them.',
    choices: [
      box('vanilla', 'Match Vanilla', options.mode === 'vanilla'),
      box('ngio', 'Match NGIO', options.mode === 'ngio'),
      box('improved', 'Improved (beta)', options.mode === 'improved'),
    ],
    checkboxes: [
      box('extendGrassCount', 'Extend grass count (must match NGIO\'s setting)', options.extendGrassCount),
      box('cliffs', 'Grass cliffs (beta, only for Match NGIO)', options.cliffs),
      box('skipUnreadable', 'Skip grass models the compiler cannot read (listed in the log)', options.skipUnreadable),
    ],
    input: [
      input('only', 'Only these worldspaces (separated by ; - empty for all)', options.only),
      input('skip', 'Leave out these worldspaces (separated by ;)', options.skip),
    ],
    options: { order: ['text', 'choices', 'checkboxes', 'input'], wrap: true },
  };
}

function cacheWindow(options) {
  const content = {
    text: 'Builds grass for the active profile without starting the game, with the plugin that shows it.\n\n' +
      `Density: 1 is as much grass as the game has, ${GAME.density} is recommended.\n` +
      `Distant grass: how many cells away grass is shown; the game's own reach is ${GAME.reach}.\n` +
      (GAME.details === undefined ? 'The distant view is optional and work in progress.' :
        'The distant view: land, buildings, rocks and trees far away, made from your mods.'),
    input: [
      input('density', 'Density (1 to 10)', options.density, 'number'),
      input('cells', `Distant grass, in cells (${GAME.reach} to 20)`, options.cells, 'number'),
    ],
    checkboxes: [
      box('checkObjects', 'Keep grass out of roads, rocks, buildings and other objects', options.checkObjects),
      box('thin', 'Fewer plants far away (more FPS)', options.thin),
      // One switch where the game has qualities to choose from.
      ...(GAME.details !== undefined ? [box('land', 'Build the distant view (LOD)', options.land)] : [
        box('land', 'Distant view: land', options.land),
        box('objects', 'Distant view: objects', options.objects),
        box('trees', 'Distant view: trees', options.trees),
      ]),
    ],
    options: { order: ['text', 'input', 'checkboxes', 'choices'], wrap: true },
  };
  if (GAME.details !== undefined) {
    content.choices = GAME.details.map((detail) =>
      box(detail, `Distant view: ${detail} quality`, options.detail === detail));
  }
  return content;
}

function readWindow(result) {
  if (GAME.plugin === undefined) {
    return {
      mode: ['ngio', 'improved'].find((mode) => result[mode]) ?? 'vanilla',
      extendGrassCount: result.extendGrassCount,
      cliffs: result.cliffs,
      skipUnreadable: result.skipUnreadable,
      only: (result.only ?? '').trim(),
      skip: (result.skip ?? '').trim(),
    };
  }
  const { checkObjects, thin, land } = result;
  const { objects, trees } = GAME.details === undefined ? result : { objects: land, trees: land };
  return {
    checkObjects, thin, land, objects, trees,
    density: build.clampNumber(result.density, 1, 10, GAME.density),
    cells: build.clampNumber(result.cells, GAME.reach, 20, 12),
    ...(GAME.details === undefined ? {} : {
      detail: GAME.details.find((detail) => result[detail]) ?? GAME.details[0],
    }),
  };
}

/** Asks for the settings; undefined when the user cancels. */
async function askOptions(api, ngio) {
  const saved = util.getSafe(api.getState(), [...SETTINGS, 'options'], {});
  const options = build.withDefaults(GAME, saved, ngio);
  const answer = await api.showDialog('question', TITLE,
    GAME.plugin === undefined ? skyrimWindow(options) : cacheWindow(options),
    [{ label: 'Cancel' }, { label: 'Build', default: true }]);
  if (answer.action !== 'Build') {
    return undefined;
  }
  const chosen = readWindow(answer.input);
  api.store.dispatch(setOptions(build.toSave(GAME, chosen, ngio)));
  return chosen;
}

// Vortex --------------------------------------------------------------------------

/** The game's plugins.txt and INI folder, where Vortex has them; the compiler
 *  looks for what is not found here. */
function userFiles(discovery) {
  const folder = GAME.folder + (GAME.storeFolders?.[discovery.store] ?? '');
  const local = process.env.LOCALAPPDATA ?? path.resolve(util.getVortexPath('appData'), '..', 'Local');
  const documents = path.join(util.getVortexPath('documents'), 'My Games');
  const iniFolder = [folder, GAME.folder].map((name) => build.find(documents, [name]))
    .find((found) => found !== undefined && build.find(found, [GAME.firstIni]) !== undefined);
  return { pluginsTxt: build.find(local, [GAME.vortexFolder ?? folder, 'plugins.txt']), iniFolder };
}

const deploy = (api) => util.toPromise((cb) => api.events.emit('deploy-mods', cb));

const isEnabled = (api, profileId) =>
  util.getSafe(api.getState(), ['persistent', 'profiles', profileId, 'modState', MOD_ID, 'enabled'], false);

async function enable(api, profileId, on) {
  api.store.dispatch(actions.setModEnabled(profileId, MOD_ID, on));
  await deploy(api);
}

/** The mod's folder. The mod is made at the first build. */
async function ensureMod(api) {
  const staging = selectors.installPathForGame(api.getState(), GAME.vortexId);
  const mod = util.getSafe(api.getState(), ['persistent', 'mods', GAME.vortexId, MOD_ID], undefined);
  if (mod === undefined) {
    await util.toPromise((cb) => api.events.emit('create-mod', GAME.vortexId, {
      id: MOD_ID,
      state: 'installed',
      type: '',
      installationPath: MOD_ID,
      attributes: { name: GAME.modName, source: 'user-generated', author: TITLE, version: VERSION },
    }, cb));
  }
  api.store.dispatch(actions.setModAttribute(GAME.vortexId, MOD_ID, 'version', VERSION));
  api.store.dispatch(actions.setModAttribute(GAME.vortexId, MOD_ID, 'installTime', new Date().toISOString()));
  return path.join(staging, mod?.installationPath ?? MOD_ID);
}

function showLog(api, output) {
  api.showDialog('info', `${TITLE}: log`, { message: output.log.join('\n'), options: { wrap: false } },
    [{ label: 'Close', default: true }]);
}

function saveLog(output) {
  const file = path.join(util.getVortexPath('userData'), `${MOD_ID}.log`);
  fs.writeFile(file, `${output.log.join('\n')}\n`, () => undefined);
}

function showResult(api, output, seconds) {
  const skipped = Object.entries(output.skipped).sort((a, b) => b[1] - a[1]);
  const what = GAME.plugin === undefined ? `${output.files} grass cache files` : `grass for ${output.files} maps`;
  api.sendNotification({
    id: `${NOTIFICATION}-done`,
    type: skipped.length > 0 ? 'warning' : 'success',
    title: TITLE,
    message: `Built ${what} in ${seconds.toFixed(0)} s` + (skipped.length > 0 ? '; some data was skipped' : ''),
    actions: [
      ...(skipped.length === 0 ? [] : [{
        title: 'More',
        action: () => api.showDialog('info', TITLE, {
          text: 'Some data in these files could not be read or built, and was skipped. Everything else was built. ' +
            `Please report it with the log, on the mod's Nexus page or at ${ISSUES}`,
          message: skipped.map(([name, count]) => `${name}: ${count}`).join('\n'),
        }, [{ label: 'Close', default: true }]),
      }]),
      { title: 'Log', action: () => showLog(api, output) },
    ],
  });
}

// The build -------------------------------------------------------------------------

async function compile(api, options, ngio, discovery, buildFolder) {
  const program = path.join(__dirname, 'bin', GAME.program + (process.platform === 'win32' ? '.exe' : ''));
  if (process.platform !== 'win32') {
    await fs.promises.chmod(program, 0o755);  // Vortex unpacks without it
  }
  const args = build.compilerArguments(GAME, options, { game: discovery.path, ...userFiles(discovery) },
    buildFolder, ngio);
  const first = build.chosenParts(options).length > 0 ? 'Growing grass and building the distant view' : 'Growing grass';
  let shown = '';
  const notify = (output, stop) => {
    const { stage, percent } = output?.progress ?? { stage: first };
    if (shown !== `${stage}${percent}`) {
      shown = `${stage}${percent}`;
      api.sendNotification({
        id: NOTIFICATION, type: 'activity', title: TITLE, message: stage, progress: percent, noDismiss: true,
        actions: [{ title: 'Cancel', action: stop }],
      });
    }
  };
  let stop = () => undefined;
  const output = await build.run(GAME, program, args, (out) => notify(out, () => stop()), (kill) => {
    stop = kill;
    notify(undefined, () => stop());
  });
  saveLog(output);
  if (output.stopped) {
    throw new Stopped();
  }
  if (output.errors.length > 0) {
    throw Object.assign(new Error(output.errors.join('\n')), { output });
  }
  return output;
}

async function start(api) {
  const profile = selectors.activeProfile(api.getState());
  const discovery = selectors.discoveryByGame(api.getState(), GAME.vortexId);
  if (profile?.gameId !== GAME.vortexId || discovery?.path === undefined) {
    return;
  }
  const data = build.find(discovery.path, ['Data']);
  if (data === undefined) {
    throw new Error(`There is no Data folder in ${discovery.path}.`);
  }
  const options = await askOptions(api, GAME.plugin === undefined ? build.readNgio(data) : undefined);
  if (options === undefined) {
    return;
  }
  // Or the next result only changes the old one, and is not shown.
  api.dismissNotification(`${NOTIFICATION}-done`);
  const activity = (message) => api.sendNotification({
    id: NOTIFICATION, type: 'activity', title: TITLE, message, noDismiss: true,
  });
  const staging = selectors.installPathForGame(api.getState(), GAME.vortexId);
  const buildFolder = path.join(staging, `${MOD_ID}.building`);
  const wasEnabled = isEnabled(api, profile.id);
  let done = false;
  try {
    // An earlier build is not read as input, and Vortex must not find files
    // replaced that it has deployed.
    activity('Deploying the other mods');
    await (wasEnabled ? enable(api, profile.id, false) : deploy(api));
    await new Promise((resolve) => { setTimeout(resolve, PLUGINS_DELAY_MS); });

    const ngio = GAME.plugin === undefined ? build.readNgio(data) : undefined;
    const notes = build.warnings(GAME, options, data, ngio);
    if (notes.length > 0) {
      const answer = await api.showDialog('info', TITLE, {
        text: 'Before you build:', message: notes.map((note) => `- ${note}`).join('\n\n'), options: { wrap: true },
      }, [{ label: 'Cancel' }, { label: 'Build anyway', default: true }]);
      if (answer.action !== 'Build anyway') {
        throw new Stopped();
      }
    }

    await fs.promises.rm(buildFolder, { recursive: true, force: true });
    await fs.promises.mkdir(buildFolder, { recursive: true });
    const started = Date.now();
    const output = await compile(api, options, ngio, discovery, buildFolder);
    const seconds = (Date.now() - started) / 1000;
    activity('Installing the grass');
    await build.install(GAME, options, buildFolder, await ensureMod(api), path.join(__dirname, 'files'));
    done = true;
    await enable(api, profile.id, true);
    showResult(api, output, seconds);
  } finally {
    await fs.promises.rm(buildFolder, { recursive: true, force: true }).catch(() => undefined);
    if (!done && wasEnabled) {
      await enable(api, profile.id, true);  // the earlier build, unchanged
    }
    api.dismissNotification(NOTIFICATION);
  }
}

async function onButton(api) {
  if (running) {
    return;
  }
  running = true;
  try {
    await start(api);
  } catch (err) {
    if (err instanceof Stopped || err instanceof util.UserCanceled) {
      return;
    }
    log('error', 'grass build failed', { error: err.message });
    api.showDialog('error', `${TITLE}: the build failed`, {
      text: `The grass of an earlier build was not changed. If this looks like a fault, please report it at ${ISSUES}`,
      message: [err.message, ...(err.output === undefined ? [] : ['', 'Log:', ...err.output.log])].join('\n'),
      options: { wrap: true },
    }, [{ label: 'Close', default: true }]);
  } finally {
    running = false;
  }
}

function init(context) {
  context.registerReducer(SETTINGS, reducer);
  context.registerAction('mod-icons', 300, 'refresh', {}, 'Build grass', () => { onButton(context.api); },
    () => selectors.activeGameId(context.api.getState()) === GAME.vortexId);
  return true;
}

module.exports = { default: init };
