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

const https = require('https');
const http = require('http');
const fs = require('fs');
const { URL } = require('url');

const HTTP_MAX_REDIRECTS = 10;
const HTTP_TERMINATION_POLL_MS = 200;
const caBundleCache = new Map();

/** Reads a PEM CA bundle from disk and caches it per path, so repeated requests do not re-read the file. */
function readCaBundle(caInfo) {
  if (!caBundleCache.has(caInfo)) {
    caBundleCache.set(caInfo, fs.readFileSync(caInfo));
  }
  return caBundleCache.get(caInfo);
}

/**
 * Default HTTP(S) transport handler that is used by the native SWORD library for all HTTP and HTTPS transfers.
 * It is implemented with the Node.js http/https modules.
 *
 * @param {Object} req - The request.
 * @param {String} req.url - The URL to download.
 * @param {String} req.destPath - The file to write to (unless req.toBuffer is set).
 * @param {Boolean} req.toBuffer - If true the response is returned as a Buffer instead of being written to a file.
 * @param {Number} req.timeoutMillis - Socket timeout in milliseconds (0 for none).
 * @param {String} req.caInfo - Optional path to a PEM bundle of CA certificates.
 * @param {Boolean} req.unverifiedPeerAllowed - If true, TLS certificates are not verified.
 * @param {Object} cb - Callbacks provided by the native layer.
 * @param {Function} cb.progress - progress(totalBytes, completedBytes)
 * @param {Function} cb.isTerminated - isTerminated() returns true if the user requested termination.
 * @param {Function} cb.done - done(status, buffer?) must be called exactly once.
 * Status codes: 0 ok, -1 terminated, -2 connection error, -3 access denied, -4 not found, -5 other HTTP error, -10 other error.
 */
function nodeHttpsHandler(req, cb) {
  let finished = false;
  let currentRequest = null;
  let currentFile = null;
  let tempPath = null;

  // Closes the output file and deletes the temporary .part file of an unsuccessful transfer.
  const cleanupPartialFile = () => {
    if (currentFile) {
      currentFile.destroy();
      currentFile = null;
    }
    if (tempPath) {
      try { fs.unlinkSync(tempPath); } catch (e) { /* ignore */ }
      tempPath = null;
    }
  };

  // Periodically asks the native layer whether the user requested termination and aborts the transfer if so.
  const terminationPoll = setInterval(() => {
    if (cb.isTerminated()) {
      finish(-1);
    }
  }, HTTP_TERMINATION_POLL_MS);

  // Ends the transfer exactly once: stops polling, aborts the request, removes partial files on failure and reports the result to the native layer.
  function finish(status, body) {
    if (finished) {
      return;
    }
    finished = true;
    clearInterval(terminationPoll);
    if (currentRequest) {
      currentRequest.destroy();
    }
    if (status !== 0) {
      cleanupPartialFile();
    }
    cb.done(status, body);
  }

  // Maps an HTTP status code to the native status codes (-3 access denied, -4 not found, -5 other).
  const statusForHttpCode = (code) => {
    if (code === 401 || code === 403) return -3;
    if (code === 404 || code === 410) return -4;
    return -5;
  };

  // Performs one GET request (following redirects recursively) and streams the response to a buffer or to the destination file.
  function fetchUrl(urlString, redirectsLeft) {
    let url;
    try {
      url = new URL(urlString);
    } catch (e) {
      return finish(-2);
    }

    const client = url.protocol === 'https:' ? https : (url.protocol === 'http:' ? http : null);
    if (!client) {
      return finish(-2);
    }

    const options = {
      method: 'GET',
      headers: { 'User-Agent': 'node-sword-interface', 'Accept-Encoding': 'identity' }
    };
    if (req.timeoutMillis > 0) {
      options.timeout = req.timeoutMillis;
    }
    if (url.protocol === 'https:') {
      options.rejectUnauthorized = !req.unverifiedPeerAllowed;
      if (req.caInfo) {
        try {
          options.ca = readCaBundle(req.caInfo);
        } catch (e) {
          return finish(-10);
        }
      }
    }

    currentRequest = client.get(url, options, (res) => {
      const code = res.statusCode;

      if (code >= 300 && code < 400 && res.headers.location) {
        res.resume();
        if (redirectsLeft <= 0) {
          return finish(-5);
        }
        return fetchUrl(new URL(res.headers.location, url).toString(), redirectsLeft - 1);
      }

      if (code !== 200) {
        res.resume();
        return finish(statusForHttpCode(code));
      }

      const total = parseInt(res.headers['content-length'], 10) || 0;
      let received = 0;
      res.on('data', (chunk) => {
        received += chunk.length;
        if (!finished) cb.progress(total, received);
      });
      res.on('error', () => finish(-2));
      res.on('aborted', () => finish(-2));

      if (req.toBuffer) {
        const chunks = [];
        res.on('data', (chunk) => chunks.push(chunk));
        res.on('end', () => finish(0, Buffer.concat(chunks)));
      } else {
        // Write to a temporary file first, so that a failed transfer never leaves a truncated destination file
        tempPath = req.destPath + '.part';
        currentFile = fs.createWriteStream(tempPath);
        currentFile.on('error', () => finish(-10));
        currentFile.on('finish', () => {
          try {
            fs.renameSync(tempPath, req.destPath);
            tempPath = null;
            finish(0);
          } catch (e) {
            finish(-10);
          }
        });
        res.pipe(currentFile);
      }
    });

    currentRequest.on('timeout', () => finish(-2));
    currentRequest.on('error', () => finish(-2));
  }

  try {
    fetchUrl(req.url, HTTP_MAX_REDIRECTS);
  } catch (e) {
    finish(-2);
  }
}

module.exports = nodeHttpsHandler;
