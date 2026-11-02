/* This file is part of node-sword-interface.

   Copyright (C) 2019 - 2026 Tobias Klein <contact@tklein.info>

   node-sword-interface is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 2 of the License, or
   (at your option) any later version.

   node-sword-interface is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of 
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
   See the GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with node-sword-interface. See the file COPYING.
   If not, see <http://www.gnu.org/licenses/>. */

// Note that this uses the sources within this directory structure.
// After installing via NPM you would use this require call: require('node-sword-interface');
const NodeSwordInterface = require('../index.js');

// All HTTP(S) downloads are performed by the Node.js based transport built into index.js (this is the default).
// Pass { useNodeHttps: false } as the fourth argument to use the transport built into SWORD (libcurl) instead.
const nsi = new NodeSwordInterface(undefined, undefined, undefined, { useNodeHttps: true });

async function installKJV() {
  console.log("Updating repository configuration ...");
  await nsi.updateRepositoryConfig();

  console.log("Installing King James module");
  // Install the King James Version (Uses the internet connection to download and install the module)
  await nsi.installModule('CrossWire', 'KJV', (progress) => {
    // KJV is a single file download, so the progress is reported as file percentage
    process.stdout.write(`\r${progress.filePercent}%`);
  });
  process.stdout.write('\n');
}

installKJV().then(() => {
  console.log("Installation of KJV successfully completed!");
});
