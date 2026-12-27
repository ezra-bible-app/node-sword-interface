const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const NodeSwordInterface = require('../index.js');

const tempDir = fs.mkdtempSync(path.join(os.tmpdir(), 'nsi-devotional-'));
const swordDir = path.join(tempDir, '.sword');
const installDir = path.join(swordDir, 'InstallMgr');
const repoDir = path.join(installDir, 'fixture');

function createModule(root, name, config) {
  const moduleName = name.toLowerCase();
  const dataDir = path.join(root, 'modules', 'lexdict', 'rawld', moduleName);
  const modsDir = path.join(root, 'mods.d');
  fs.mkdirSync(dataDir, { recursive: true });
  fs.mkdirSync(modsDir, { recursive: true });

  const entries = [
    ['01.01', '<p>New year <reference osisRef="John.1.1">John 1:1</reference></p>'],
    ['02.28', '<p>February</p>'],
    ['03.01', '<p>March</p>'],
    ['12.31', '<p>Year end</p>']
  ];
  const index = Buffer.alloc(entries.length * 6);
  const data = [];
  let offset = 0;
  entries.forEach(([key, text], i) => {
    const entry = Buffer.from(`${key}\r\n${text}`);
    index.writeUInt32LE(offset, i * 6);
    index.writeUInt16LE(entry.length, i * 6 + 4);
    data.push(entry, Buffer.from('\n'));
    offset += entry.length + 1;
  });
  fs.writeFileSync(path.join(dataDir, `${moduleName}.idx`), index);
  fs.writeFileSync(path.join(dataDir, `${moduleName}.dat`), Buffer.concat(data));
  fs.writeFileSync(path.join(modsDir, `${moduleName}.conf`), [
    `[${name}]`,
    `DataPath=./modules/lexdict/rawld/${moduleName}/${moduleName}`,
    'ModDrv=RawLD',
    'Encoding=UTF-8',
    'SourceType=OSIS',
    'Lang=en',
    `Description=${name}`,
    ...config,
    ''
  ].join('\n'));
}

try {
  for (const root of [swordDir, repoDir]) {
    createModule(root, 'DAILY', ['Feature=GreekDef', 'Feature=DailyDevotion']);
    createModule(root, 'CATEGORY', ['Category=Daily Devotional']);
    createModule(root, 'ORDINARY', []);
    createModule(root, 'SIMILAR', ['Feature=DailyDevotionExtra']);
  }
  fs.writeFileSync(path.join(installDir, 'InstallMgr.conf'),
    '[Sources]\nHTTPSource=Fixture|fixture|/repository\n');

  const nsi = new NodeSwordInterface(tempDir);
  const checkMetadata = modules => {
    const byName = new Map(modules.map(module => [module.name, module]));
    assert.equal(byName.get('DAILY').hasDailyDevotion, true);
    assert.equal(byName.get('CATEGORY').hasDailyDevotion, false);
    assert.equal(byName.get('CATEGORY').category, 'Daily Devotional');
    assert.equal(byName.get('ORDINARY').hasDailyDevotion, false);
    assert.equal(byName.get('SIMILAR').hasDailyDevotion, false);
  };

  checkMetadata(nsi.getAllLocalModules('DICT'));
  checkMetadata(nsi.getAllRepoModules('Fixture', 'DICT'));
  checkMetadata(nsi.getRepoModulesByLang('Fixture', 'en', 'DICT'));
  assert.deepEqual(nsi.getAllLocalModules('DEVOTIONAL').map(module => module.name), ['CATEGORY']);
  assert.deepEqual(nsi.getAllRepoModules('Fixture', 'DEVOTIONAL').map(module => module.name), ['CATEGORY']);
  assert.deepEqual(nsi.getRepoModulesByLang('Fixture', 'en', 'DEVOTIONAL').map(module => module.name), ['CATEGORY']);
  assert.deepEqual(nsi.getRepoLanguages('Fixture', 'DEVOTIONAL'), ['en']);
  assert.equal(nsi.getRepoModuleCount('Fixture', 'DEVOTIONAL'), 1);
  assert.equal(nsi.getRepoLanguageModuleCount('Fixture', 'en', 'DEVOTIONAL'), 1);
  assert.equal(nsi.getLocalModule('DAILY').hasDailyDevotion, true);
  assert.equal(nsi.getRepoModule('Fixture', 'DAILY').hasDailyDevotion, true);
  assert.match(nsi.getRawModuleEntry('DAILY', '01.01'), /John\.1\.1/);
  assert.match(nsi.getRawModuleEntry('DAILY', '12.31'), /Year end/);
  assert.equal(nsi.getRawModuleEntry('DAILY', '02.29'), undefined);
  assert.equal(nsi.getRawModuleEntry('DAILY', '01.02'), undefined);
  console.log('Daily devotional metadata and exact-key checks passed.');
} finally {
  fs.rmSync(tempDir, { recursive: true, force: true });
}
