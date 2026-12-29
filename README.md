# node-sword-interface
node-sword-interface is a [Node.js](https://nodejs.org) N-API module that wraps the [SWORD library](http://www.crosswire.org/sword/)
and provides access to Bible texts and other SWORD modules. It was created for use in the
[Ezra Bible App](https://github.com/ezra-bible-app/ezra-bible-app), but can be used by any Node.js application
that needs to read or manage SWORD modules.

It supports Bibles, dictionaries and lexicons, commentaries and daily devotional modules. The package works on
Windows, macOS, Linux, Android (via [nodejs-mobile](https://code.janeasystems.com/nodejs-mobile)) and iOS.

Source builds use SWORD commit `cc09a6185e17c3cb10de804a65e46e7c15e75473` from
the Ezra Bible App fork. Windows builds use the corresponding
[sword-build-win32 v1.9.0-2026-12-27 release](https://github.com/ezra-bible-app/sword-build-win32/releases/tag/v1.9.0-2026-12-27).

## Features

node-sword-interface focuses on discovery, installation/removal and text loading of SWORD modules.

- Manage and refresh the local SWORD repository configuration
- List repositories and modules by repository, language and module type
- Filter modules by headings, Strong's support or dictionary Strong's keys
- Discover updated modules, including optional beta-repository modules
- Install, cancel and uninstall modules
- Save unlock keys and check whether modules are readable
- Work with Bible, dictionary/lexicon (`DICT`), commentary (`COMMENTARY`) and daily devotional (`DEVOTIONAL`) modules
- Read raw module entries and complete verses, chapters, books or Bibles
- Read book introductions and section headers
- Navigate verse references, OSIS reference ranges and chapter/verse counts
- Map verse references between Bible modules
- Enable or disable module markup, including Strong's markup
- Search Bible modules with phrase, multi-word or Strong's search options
- Cancel an ongoing module search
- Retrieve Hebrew and Greek Strong's entries and dictionary keys
- Translate SWORD strings and Bible abbreviations for supported locales
- Access platform-specific SWORD paths and library version information
- Extract `.zip` and `.tar.gz` archives

### HTTP(S) downloads

Remote repository operations and module downloads use a Node.js `http`/`https` transport by default.
The built-in SWORD transport can be selected instead, and a custom transport handler can be installed at
runtime. See [the HTTP(S) transport documentation](doc/https_transport.md) for details.

## Example: Installing the KJV module

The following example can be executed (after building node-sword-interface) using the following command:

    node examples/install_kjv.js

```javascript
const NodeSwordInterface = require('node-sword-interface');

// The Node.js HTTP(S) transport is used by default.
const sword = new NodeSwordInterface();

async function installKJV() {
  console.log('Updating repository configuration ...');
  await sword.updateRepositoryConfig();

  console.log('Installing King James module');
  await sword.installModule('CrossWire', 'KJV', (progress) => {
    console.log(progress);
  });
}

installKJV().then(() => {
  console.log('Installation of KJV successfully completed!');
});
```

## Example: Printing module info and the Gospel of Matthew (KJV)

The following example can be executed (after building node-sword-interface) using the following command:

    node examples/print_kjv_matthew.js

```javascript
const NodeSwordInterface = require('node-sword-interface');
var interface = new NodeSwordInterface();

function printKjvInfo() {
  // Print some module information
  var kjv = interface.getLocalModule('KJV');
  console.log(kjv.description);
  console.log(kjv.about);
}

function printMatthew() {
  // Get the verses of the Gospel of Matthew
  var verses = interface.getBookText('KJV', 'Mat');

  // Do something with the verses
  for (var i = 0; i < verses.length; i++) {
    var currentVerse = verses[i];
    var verseReference = currentVerse.chapter + ':' + currentVerse.verseNr;
    console.log(verseReference + ' '  + currentVerse.content);
  }
}

printKjvInfo();
printMatthew();
```

## API Docs

The Javascript API of node-sword-interface is documented [here](API.md).

## Installation

### Dependencies

Before installing node-sword-interface you need to make sure that the following dependencies are installed:
- C++11-compatible compiler toolchain
- Node.js with a sufficiently recent N-API runtime (Node 18 or newer is used by the project CI)
- Git
- Mac/Linux dependencies:
    - CURL library with development headers
    - CMake (for building the SWORD library)

Below you find the OS-specific instructions for installing the dependencies.

#### Install dependencies on Linux

These installation instructions are working on Debian/Ubuntu based Linux distributions.

To install the dependencies issue the following command on a Debian/Ubuntu based distribution:
    
    sudo apt-get install build-essential nodejs npm libcurl4-gnutls-dev zlib1g-dev pkg-config cmake subversion

#### Install dependencies on macOS

1. Install Xcode from the App Store.
2. Install the Command Line Developer Tools (which include the compiler toolchain and Git): `xcode-select --install`
3. Install [Homebrew](https://brew.sh/) if needed.
4. Install the required build tools: `brew install pkg-config cmake npm`

#### Install dependencies on Windows

1. Install [Git](https://git-scm.com/download/win).
2. Install [Node.js](https://nodejs.org). The Windows build is currently tested with a 32-bit (`ia32`) Node.js installation.
   When the setup assistant asks about tools for native modules, enable *Automatically install the necessary tools* to install the Windows build tools required by node-sword-interface.

![Tools for native addons](https://raw.githubusercontent.com/ezra-bible-app/ezrabibleapp.net/master/assets/screenshots/nodejs_tools_for_native_addons.png)

### Install from npmjs

Once the dependencies are available you can install and build the latest node-sword-interface release from [npmjs.com](https://www.npmjs.com/package/node-sword-interface) by issuing the following command:

    npm install node-sword-interface

On Windows, the tested build is 32-bit; add `--arch=ia32` to the install command:

    npm install node-sword-interface --arch=ia32

### Build from source

The native addon is built with `node-gyp`. After the platform dependencies above are installed:

    npm install
    npm run build

The build scripts compile SWORD locally on macOS, Linux, Android and iOS. On Windows they download the
matching prebuilt SWORD library artifacts. Use `npm run clean` to remove native build output.
Android and iOS builds reuse an existing `biblesync` directory containing `CMakeLists.txt`,
`src/biblesync.cc`, and `include/biblesync.hh`, without changing its version; otherwise they clone
BibleSync 2.1.0. An incomplete existing directory must be removed or restored before building.
Existing SWORD Git checkouts are reused and checked out at the required revision; the local SWORD
patch is applied only if needed.
