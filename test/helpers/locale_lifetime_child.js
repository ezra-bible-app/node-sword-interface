// Child process used by locale_lifetime.test.js. A native crash only kills this process.
const fs = require('fs');
const os = require('os');
const path = require('path');
const NodeSwordInterface = require('../../index.js');

const scenario = process.argv[2];
const home = process.argv[3];
const customLocalesBase = process.argv[4];

function assert(cond, msg) {
  if (!cond) {
    console.error('ASSERTION FAILED: ' + msg);
    process.exit(2);
  }
}

function checkRead(nsi) {
  const verse = nsi.getReferenceText('FIX', 'Gen 1:1');
  assert(verse && verse.content === 'X4', 'unexpected verse content');
  assert(nsi.getReferenceText('FIX', 'Gen 1:2').content === 'X5', 'unexpected verse 2 content');
}

function checkLocales(nsi) {
  assert(nsi.getSwordTranslation('Genesis', 'de') === '1. Mose', 'german translation broken');
  assert(nsi.getBookAbbreviation('FIX', 'Gen', 'de') !== undefined, 'abbreviation failed');
}

if (scenario === 'repeated') {
  let nsi = new NodeSwordInterface(home);
  checkRead(nsi);
  checkLocales(nsi);

  for (let i = 0; i < 5; i++) {
    nsi = new NodeSwordInterface(home);
    global.gc && global.gc();
    checkRead(nsi);
    checkLocales(nsi);
  }
} else if (scenario === 'live') {
  const first = new NodeSwordInterface(home);
  checkRead(first);
  const second = new NodeSwordInterface(home);
  const third = new NodeSwordInterface(home);
  checkRead(second);
  checkRead(first);
  checkRead(third);
  checkLocales(first);
  checkLocales(second);
} else if (scenario === 'custom') {
  const first = new NodeSwordInterface(home);
  checkRead(first);
  const second = new NodeSwordInterface(home, customLocalesBase);
  checkRead(first);
  checkRead(second);
  assert(second.getSwordTranslation('Genesis', 'xx') === 'Genesis-XX', 'custom locale not loaded');
  assert(first.getSwordTranslation('Genesis', 'de') === '1. Mose', 'default locale lost');
  assert(second.getSwordTranslation('Genesis', 'de') === '1. Mose', 'default locale lost (second)');
} else {
  console.error('unknown scenario');
  process.exit(3);
}

console.log('OK');
