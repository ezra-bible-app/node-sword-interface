// Run with: node --test test/build_sword_regression.js
// Git and patch operate on local fixtures; CMake and native compilation are stubbed.
const assert = require('node:assert/strict');
const { spawnSync, execFileSync } = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { before, after, beforeEach, afterEach, test } = require('node:test');

const root = path.resolve(__dirname, '..');
const script = path.join(root, 'scripts', 'build_sword.sh');
const realGit = execFileSync('which', ['git'], { encoding: 'utf8' }).trim();
const gitEnv = {
  ...process.env,
  GIT_AUTHOR_NAME: 'Build test',
  GIT_AUTHOR_EMAIL: 'build-test@example.invalid',
  GIT_COMMITTER_NAME: 'Build test',
  GIT_COMMITTER_EMAIL: 'build-test@example.invalid',
};
let fixtures;
let workspace;
let swordRevision;

function git(cwd, ...args) {
  return execFileSync(realGit, args, { cwd, env: gitEnv, encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'] }).trim();
}

function initFixture(name, content) {
  const dir = path.join(fixtures, name);
  fs.mkdirSync(dir);
  git(dir, 'init', '-q');
  fs.writeFileSync(path.join(dir, 'CMakeLists.txt'), content);
  if (name === 'biblesync') {
    fs.mkdirSync(path.join(dir, 'src'));
    fs.mkdirSync(path.join(dir, 'include'));
    fs.writeFileSync(path.join(dir, 'src', 'biblesync.cc'), '// fixture\n');
    fs.writeFileSync(path.join(dir, 'include', 'biblesync.hh'), '// fixture\n');
  }
  git(dir, 'add', '.');
  git(dir, 'commit', '-qm', 'Fixture');
  return dir;
}

before(() => {
  fixtures = fs.mkdtempSync(path.join(os.tmpdir(), 'nsi-build-fixtures-'));
  const sword = initFixture('sword', [
    '################################################################################################',
    '# Some random user settings',
    '#',
    'ADD_DEFINITIONS(-DGLOBCONFPATH="${SYSCONF_INSTALL_DIR}/sword.conf")',
    'SET(CONFFILE "[Install]',
    'DataPath=${SHARE_INSTALL_PREFIX}/sword")',
    'FILE(WRITE "${CMAKE_CURRENT_BINARY_DIR}/sword.conf" "${CONFFILE}")',
    '',
  ].join('\n'));
  swordRevision = git(sword, 'rev-parse', 'HEAD');
  const biblesync = initFixture('biblesync', '# BibleSync fixture\n');
  git(biblesync, 'tag', '2.1.0');
});

after(() => {
  fs.rmSync(fixtures, { recursive: true, force: true });
});

beforeEach(() => {
  workspace = fs.mkdtempSync(path.join(os.tmpdir(), 'nsi-build-test-'));
  fs.mkdirSync(path.join(workspace, 'patch'));
  fs.copyFileSync(path.join(root, 'patch', 'sword_globconf.patch'),
    path.join(workspace, 'patch', 'sword_globconf.patch'));
  const bin = path.join(workspace, 'bin');
  fs.mkdirSync(bin);
  fs.writeFileSync(path.join(bin, 'git'), `#!/bin/sh
printf '%s\\n' "$*" >> "$GIT_LOG"
if [ "$1" = clone ] && [ "$2" = https://github.com/ezra-bible-app/crosswire-sword ]; then
  exec "$REAL_GIT" clone "$SWORD_FIXTURE" "$3"
elif [ "$1" = clone ] && [ "$2" = https://github.com/karlkleinpaste/biblesync.git ]; then
  exec "$REAL_GIT" clone "$BIBLESYNC_FIXTURE" "$3"
elif [ "$1" = -C ] && [ "$2" = sword ] && [ "$3" = checkout ]; then
  exec "$REAL_GIT" -C sword checkout "$SWORD_FIXTURE_REV"
fi
exec "$REAL_GIT" "$@"
`, { mode: 0o755 });
  // Fake archives list one member per line; universal ones prefix each line with "<arch> ".
  const stubs = {
    cmake: ':',
    make: `for arch in $FIXTURE_ARCHS; do
  for obj in swmgr.c.o unzip.c.o ioapi.c.o; do
    case "$FIXTURE_ARCHS" in *' '*) echo "$arch $obj" ;; *) echo "$obj" ;; esac
  done
done > libsword.a`,
    ar: `if grep -q ' ' "$2"; then echo "ar: $2 is a fat file" >&2; exit 1; fi
if [ "$1" = -d ]; then
  [ -z "$AR_DELETE_FAILS" ] || exit 1
  grep -vxF "$3" "$2" > "$2.tmp"
  mv "$2.tmp" "$2"
else
  cat "$2"
fi`,
    lipo: `if [ "$1" = -archs ]; then
  echo $FIXTURE_ARCHS
elif [ "$2" = -thin ]; then
  sed -n "s/^$3 //p" "$1" > "$5"
else
  shift
  while [ "$1" != -output ]; do
    arch=\${1#libsword-}
    sed "s/^/\${arch%.a} /" "$1"
    shift
  done > lipo.tmp
  mv lipo.tmp "$2"
fi`,
  };
  for (const [command, body] of Object.entries(stubs)) {
    fs.writeFileSync(path.join(bin, command), `#!/bin/sh
printf '%s\\n' '${command}' >> "$BUILD_LOG"
${body}
`, { mode: 0o755 });
  }
});

afterEach(() => {
  fs.rmSync(workspace, { recursive: true, force: true });
});

function runBuild(platform, overrides = {}) {
  const args = platform === '--android'
    ? [platform, 'arm64']
    : platform === '--ios' ? [platform, 'iphoneos', '13.0', 'arm64'] : [];
  return spawnSync('sh', [script, ...args], {
    cwd: workspace,
    env: {
      ...gitEnv,
      PATH: `${path.join(workspace, 'bin')}${path.delimiter}${process.env.PATH}`,
      REAL_GIT: realGit,
      SWORD_FIXTURE: path.join(fixtures, 'sword'),
      SWORD_FIXTURE_REV: swordRevision,
      BIBLESYNC_FIXTURE: path.join(fixtures, 'biblesync'),
      GIT_LOG: path.join(workspace, 'git.log'),
      BUILD_LOG: path.join(workspace, 'build.log'),
      LINK_SYSTEM_SWORD: '0',
      FIXTURE_ARCHS: 'arm64',
      ANDROID_NDK_HOME: '/fixture/ndk',
      ...overrides,
    },
    encoding: 'utf8',
  });
}

function assertSuccess(result) {
  assert.ifError(result.error);
  assert.equal(result.status, 0, `${result.stdout}\n${result.stderr}`);
}

function gitLog() {
  return fs.readFileSync(path.join(workspace, 'git.log'), 'utf8');
}

for (const platform of ['--android', '--ios']) {
  test(`${platform}: clones and checks out BibleSync, then rebuilds in place`, () => {
    assertSuccess(runBuild(platform));
    assertSuccess(runBuild(platform));
    const log = gitLog();
    assert.equal((log.match(/clone https:\/\/github\.com\/ezra-bible-app\/crosswire-sword sword/g) || []).length, 1);
    assert.equal((log.match(/clone https:\/\/github\.com\/karlkleinpaste\/biblesync\.git biblesync/g) || []).length, 1);
    assert.equal((log.match(/-C biblesync checkout 2\.1\.0/g) || []).length, 1);
    assert.match(fs.readFileSync(path.join(workspace, 'sword', 'CMakeLists.txt'), 'utf8'),
      /#ADD_DEFINITIONS\(-DGLOBCONFPATH=/);
    assert.equal(fs.readFileSync(path.join(workspace, 'build.log'), 'utf8').split('\n').filter(x => x === 'make').length, 2);
  });

  test(`${platform}: reuses pre-populated BibleSync without a Git directory`, () => {
    git(workspace, 'init', '-q');
    fs.mkdirSync(path.join(workspace, 'biblesync'));
    fs.writeFileSync(path.join(workspace, 'biblesync', 'CMakeLists.txt'), 'consumer sources\n');
    fs.mkdirSync(path.join(workspace, 'biblesync', 'src'));
    fs.mkdirSync(path.join(workspace, 'biblesync', 'include'));
    fs.writeFileSync(path.join(workspace, 'biblesync', 'src', 'biblesync.cc'), '// consumer source\n');
    fs.writeFileSync(path.join(workspace, 'biblesync', 'include', 'biblesync.hh'), '// consumer header\n');
    assertSuccess(runBuild(platform));
    assertSuccess(runBuild(platform));
    assert.doesNotMatch(gitLog(), /biblesync/);
    assert.equal(fs.readFileSync(path.join(workspace, 'biblesync', 'CMakeLists.txt'), 'utf8'), 'consumer sources\n');
    assert.equal(fs.existsSync(path.join(workspace, 'biblesync', '.git')), false);
  });

  for (const contents of ['empty', 'partial', 'cmake-only']) {
    test(`${platform}: rejects ${contents} BibleSync directory`, () => {
      fs.mkdirSync(path.join(workspace, 'biblesync'));
      if (contents === 'partial') fs.writeFileSync(path.join(workspace, 'biblesync', 'partial.txt'), 'incomplete');
      if (contents === 'cmake-only') fs.writeFileSync(path.join(workspace, 'biblesync', 'CMakeLists.txt'), 'incomplete');
      const result = runBuild(platform);
      assert.notEqual(result.status, 0);
      assert.match(result.stderr, /biblesync exists but is missing required source files/);
      assert.doesNotMatch(gitLog(), /biblesync/);
      assert.equal(fs.existsSync(path.join(workspace, 'build.log')), false);
    });
  }
}

for (const [archs, expected] of [
  ['arm64', 'swmgr.c.o\n'],
  ['arm64 x86_64', 'arm64 swmgr.c.o\nx86_64 swmgr.c.o\n'],
]) {
  test(`--ios: strips minizip objects from a ${archs} archive`, () => {
    assertSuccess(runBuild('--ios', { FIXTURE_ARCHS: archs }));
    const buildDir = path.join(workspace, 'sword_build');
    assert.equal(fs.readFileSync(path.join(buildDir, 'libsword.a'), 'utf8'), expected);
    assert.deepEqual(fs.readdirSync(buildDir), ['libsword.a']);
  });

  test(`--ios: fails when stripping a ${archs} archive fails`, () => {
    assert.notEqual(runBuild('--ios', { FIXTURE_ARCHS: archs, AR_DELETE_FAILS: '1' }).status, 0);
  });
}

test('rejects an incomplete SWORD checkout instead of using an enclosing Git repository', () => {
  git(workspace, 'init', '-q');
  fs.mkdirSync(path.join(workspace, 'sword'));
  fs.writeFileSync(path.join(workspace, 'sword', 'CMakeLists.txt'), 'incomplete\n');
  const result = runBuild('--android');
  assert.notEqual(result.status, 0);
  assert.match(result.stderr, /sword exists but is not a SWORD Git checkout/);
  assert.equal(fs.existsSync(path.join(workspace, 'git.log')), false);
});

test('rejects a SWORD tree where the patch is neither applicable nor already applied', () => {
  assertSuccess(runBuild('--android'));
  fs.writeFileSync(path.join(workspace, 'sword', 'CMakeLists.txt'), 'unexpected contents\n');
  const result = runBuild('--android');
  assert.notEqual(result.status, 0);
  assert.match(result.stderr, /SWORD patch cannot be applied or identified as already applied/);
  assert.equal(fs.readFileSync(path.join(workspace, 'build.log'), 'utf8').split('\n').filter(x => x === 'make').length, 1);
});

test('also reuses SWORD for non-mobile builds', () => {
  assertSuccess(runBuild());
  assertSuccess(runBuild());
  assert.equal((gitLog().match(/clone https:\/\/github\.com\/ezra-bible-app\/crosswire-sword sword/g) || []).length, 1);
  assert.doesNotMatch(gitLog(), /biblesync/);
});

for (const [failure, fixture] of [['clone', 'missing'], ['checkout', 'sword']]) {
  test(`propagates BibleSync ${failure} failures`, () => {
    const result = runBuild('--android', { BIBLESYNC_FIXTURE: path.join(fixtures, fixture) });
    assert.notEqual(result.status, 0);
    assert.equal(fs.existsSync(path.join(workspace, 'build.log')), false);
  });
}
