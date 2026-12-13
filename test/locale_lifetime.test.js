// Regression tests for SWORD locale manager lifetime (SIGSEGV in VerseKey::freshtext when
// several NodeSwordInterface instances were created in one process).
// Every scenario runs in a child process so that a native crash does not kill the test runner.

const fs = require('fs');
const os = require('os');
const path = require('path');
const { spawnSync } = require('child_process');

const childScript = path.join(__dirname, 'helpers', 'locale_lifetime_child.js');
let tmpDir;
let homeDir;
let customLocalesBase;

// Writes a tiny RawText module (KJV versification) with local data only.
// Index 4 of the OT index is Gen 1:1 (module/testament/book/chapter headings come first).
function createFixtureModule(home) {
  const dataDir = path.join(home, '.sword', 'modules', 'texts', 'rawtext', 'fix');
  fs.mkdirSync(dataDir, { recursive: true });
  fs.mkdirSync(path.join(home, '.sword', 'mods.d'), { recursive: true });

  const entryCount = 12;
  const index = Buffer.alloc(entryCount * 6);
  const chunks = [];
  let offset = 0;

  for (let i = 0; i < entryCount; i++) {
    const text = Buffer.from(`X${i}\n`);
    index.writeUInt32LE(offset, i * 6);
    index.writeUInt16LE(text.length, i * 6 + 4);
    offset += text.length;
    chunks.push(text);
  }

  fs.writeFileSync(path.join(dataDir, 'ot'), Buffer.concat(chunks));
  fs.writeFileSync(path.join(dataDir, 'ot.vss'), index);
  fs.writeFileSync(path.join(dataDir, 'nt'), Buffer.alloc(0));
  fs.writeFileSync(path.join(dataDir, 'nt.vss'), Buffer.alloc(0));

  fs.writeFileSync(path.join(home, '.sword', 'mods.d', 'fix.conf'), [
    '[FIX]',
    'DataPath=./modules/texts/rawtext/fix/',
    'ModDrv=RawText',
    'Encoding=UTF-8',
    'SourceType=Plaintext',
    'Lang=en',
    'Description=Fixture',
    'Versification=KJV',
    ''
  ].join('\n'));
}

function runScenario(scenario) {
  const result = spawnSync(process.execPath, [childScript, scenario, homeDir, customLocalesBase], {
    encoding: 'utf8',
    timeout: 60000
  });
  const diagnostics = `status=${result.status} signal=${result.signal}\n${result.stdout}\n${result.stderr}`;
  return { result, diagnostics };
}

beforeAll(() => {
  tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'nsi-locale-'));
  homeDir = path.join(tmpDir, 'home');
  createFixtureModule(homeDir);

  customLocalesBase = path.join(tmpDir, 'custom');
  fs.mkdirSync(path.join(customLocalesBase, 'locales.d'), { recursive: true });
  fs.writeFileSync(path.join(customLocalesBase, 'locales.d', 'xx-utf8.conf'),
    '[Meta]\nName=xx\nDescription=Test locale\nEncoding=UTF-8\n\n[Text]\nGenesis=Genesis-XX\n');
});

afterAll(() => {
  fs.rmSync(tmpDir, { recursive: true, force: true });
});

describe('locale manager lifetime', () => {
  test.each([
    ['repeated', 'reinitialization with reads before and after'],
    ['live', 'multiple live instances read interleaved'],
    ['custom', 'custom locale path alongside default locales']
  ])('%s: %s', (scenario) => {
    const { result, diagnostics } = runScenario(scenario);
    expect({ signal: result.signal, diagnostics: result.signal ? diagnostics : '' }).toEqual({ signal: null, diagnostics: '' });
    expect(result.status).toBe(0);
    expect(result.stdout).toContain('OK');
  });
});
