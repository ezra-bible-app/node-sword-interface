# Node.js based HTTP(S) transport

## Motivation

SWORD downloads remote modules and repository configuration through a `RemoteTransport`. The built-in HTTP(S) implementation requires libcurl (or `NSURLSession` on Apple platforms). Where no suitable HTTPS library is available for native code, the HTTP(S) work can instead be delegated to the Node.js `http`/`https` modules.

This is done **without modifying the SWORD sources** (the `sword/` directory), by using the extension points SWORD already provides:

- `InstallMgr::createHTTPTransport()` is a protected virtual method. `InstallMgr::remoteCopy()` uses it for both the `HTTP` and the `HTTPS` source types.
- `RemoteTransport` can be subclassed. Only `getURL()`, `putURL()` and `getDirList()` need to be implemented.

## Components

```
 JavaScript (main thread)                     C++ (SWORD worker threads)
 ------------------------                     --------------------------
 index.js                                     RepositoryInterface
   NodeSwordInterface constructor               creates NodeInstallMgr
   setHttpsHandler(handler) ---------+                 |
                                     |                 v
 node_https_handler.js               |          NodeInstallMgr : InstallMgr
   nodeHttpsHandler(req, cb)         |            createHTTPTransport()
   (http / https modules)            |                 |
          ^                          |                 v
          |                          |          NodeHttpTransport : RemoteTransport
          |                          |            getURL / putURL / getDirList
          |                          |                 |
          |                          |                 v
          |                          |          HttpBridge  (abstract, no N-API)
          |                          |                 ^
          |                          v                 |
          +------------ ThreadSafeFunction ----- NapiHttpBridge
```

| File | Responsibility |
|---|---|
| `src/sword_backend/http_bridge.hpp` | `HttpRequest`, `HttpResult` and the abstract `HttpBridge`. No N-API dependency. The base implementation is never available, which triggers the fallback to the default transport. |
| `src/sword_backend/node_http_transport.hpp/.cpp` | `NodeHttpTransport`, a `RemoteTransport` that turns SWORD calls into `HttpRequest`s and hands them to the bridge. `getDirList()` parses HTML directory indexes like SWORD's libcurl transport does. `putURL()` is not supported and returns -5. |
| `src/sword_backend/node_install_mgr.hpp/.cpp` | `NodeInstallMgr`, an `InstallMgr` subclass that overrides `createHTTPTransport()`. It returns a `NodeHttpTransport` if a bridge is available and otherwise falls back to `InstallMgr::createHTTPTransport()` (libcurl). |
| `src/napi_module/napi_http_bridge.hpp/.cpp` | `NapiHttpBridge`, the `HttpBridge` implementation built on `Napi::ThreadSafeFunction`. |
| `src/napi_module/node_sword_interface.cpp` | Exposes `setHttpsHandler(fn)` and clears the handler when the interface is destroyed. |
| `node_https_handler.js` | The default JavaScript handler `nodeHttpsHandler(req, cb)` implemented with `http`/`https`. |
| `index.js` | Installs the default handler in the constructor and exposes `setHttpsHandler()`. |

## Threading model

All SWORD network I/O runs on worker threads (`Napi::AsyncProgressWorker::Execute` and `std::async` for repository refreshes), while JavaScript may only be called from the main thread. The bridge therefore works as a blocking request/response:

1. A worker thread calls `NodeHttpTransport::getURL()`, which builds an `HttpRequest` and calls `HttpBridge::request()`.
2. `NapiHttpBridge::request()` creates a `std::promise`, calls the `ThreadSafeFunction` with `BlockingCall` and then blocks on the corresponding future.
3. On the main thread the handler is invoked as `handler(req, cb)`.
4. The handler performs the transfer asynchronously and reports back through `cb`. Calling `cb.done()` fulfils the promise and unblocks the worker thread.

`HttpRequest` carries the URL, the destination path (or a flag to return a buffer), the timeout, the CA bundle path and the `unverifiedPeerAllowed` flag, plus two callbacks: `progress` (forwarded to SWORD's `StatusReporter::update`) and `isTerminated` (reads SWORD's `term` flag).

## JavaScript handler contract

```js
handler(req, cb)
```

`req`:

| Property | Meaning |
|---|---|
| `url` | URL to download |
| `destPath` | File to write to (unless `toBuffer`) |
| `toBuffer` | Return the body as a `Buffer` instead of writing a file |
| `timeoutMillis` | Socket timeout (0 = none) |
| `caInfo` | Optional path to a PEM CA bundle |
| `unverifiedPeerAllowed` | If true, TLS certificates are not verified |

`cb`:

| Function | Meaning |
|---|---|
| `cb.progress(total, completed)` | Report transferred bytes |
| `cb.isTerminated()` | True if SWORD requested termination |
| `cb.done(status, buffer?)` | Must be called exactly once (later calls are ignored) |

Status codes (the SWORD transport codes): `0` ok, `-1` terminated, `-2` connection error, `-3` access denied, `-4` not found, `-5` other HTTP error, `-10` other error.

The default handler in `node_https_handler.js`:

- writes to `destPath + '.part'` and renames the file on success, so a failed transfer never leaves a truncated file;
- polls `cb.isTerminated()` every 200 ms and aborts the request if termination was requested;
- follows up to 10 redirects and sends no credentials;
- maps HTTP status codes to the codes above (401/403 -> -3, 404/410 -> -4, others -> -5);
- reads a CA bundle given in `caInfo` once and caches it per path.

A custom handler can be installed with `setHttpsHandler(fn)`. Passing `null` switches back to the transport built into SWORD.

## Configuration

```js
// Default: the Node.js handler is installed
const nsi = new NodeSwordInterface();

// Use the transport built into SWORD (libcurl) instead
const nsi = new NodeSwordInterface(undefined, undefined, undefined, { useNodeHttps: false });

// Replace or remove the handler at runtime
nsi.setHttpsHandler(myHandler);
nsi.setHttpsHandler(null);
```

TLS verification follows SWORD's defaults: `InstallMgr` sets `unverifiedPeerAllowed = true`, so certificates are not verified unless that is changed. The Node.js transport simply honours the flag it receives.

## Sample workflow

This describes what happens for `examples/install_kjv.js`.

1. **Construction.** `new NodeSwordInterface(undefined, undefined, undefined, { useNodeHttps: true })` creates the native interface. `RepositoryInterface::resetMgr()` creates a `NodeInstallMgr`. The constructor then calls `setHttpsHandler(nodeHttpsHandler)`, which stores the handler in a `ThreadSafeFunction` inside the `NapiHttpBridge` and makes the bridge available.
2. **Refresh.** `await nsi.updateRepositoryConfig()` starts a refresh on a worker thread. SWORD asks the `NodeInstallMgr` for a transport for each source. Because the bridge is available, `createHTTPTransport()` returns a `NodeHttpTransport` (HTTP and HTTPS sources both go through it).
3. **Directory listing and config files.** `NodeHttpTransport::getDirList()` and `getURL()` fetch the remote `mods.d` listing and the configuration files into buffers or files, each as a separate bridge request.
4. **Install.** `await nsi.installModule('CrossWire', 'KJV', progressCallback)` runs `InstallMgr::installModule` on a worker thread. SWORD first tries the single archive `packages/KJV.zip` via `getURL()`; if that is not available it copies the module directory file by file via `copyDirectory()`.
5. **One request round trip.**
   1. `getURL()` fills an `HttpRequest` and calls `NapiHttpBridge::request()`.
   2. The worker thread posts the request to the main thread through the `ThreadSafeFunction` and waits on a future.
   3. On the main thread `nodeHttpsHandler(req, cb)` starts a `https.get`, follows redirects and streams the response to `KJV.zip.part`.
   4. For every chunk it calls `cb.progress(total, completed)`. This reaches SWORD's `StatusReporter::update()`, then the `InstallModuleWorker` computes the percentages and sends them to the JavaScript progress callback.
   5. When the transfer ends, the file is renamed and `cb.done(0)` is called. The future is fulfilled and the worker thread continues.
6. **Unpack.** SWORD unzips the archive and removes it.
7. **Result.** The promise returned by `installModule()` resolves.

### Progress reporting

For single-file downloads such as module archives SWORD does not call `StatusReporter::preStatus()` (only `RemoteTransport::copyDirectory()` does), so no overall byte count is known. In that case the `InstallModuleWorker` reports the file percentage as `totalPercent`. For directory copies `totalPercent` is computed from the overall size and the progress messages ("Downloading (n of m): ...") are delivered.

### Failure and cancellation paths

- **Network or HTTP error:** the handler calls `cb.done()` with a negative status. SWORD sees the transport error and the operation fails the way it does with libcurl.
- **Exception in the handler:** the bridge clears the pending exception and completes the request with a failure (-2) instead of leaving the worker thread blocked.
- **Termination:** when SWORD sets its termination flag, the handler notices it through `cb.isTerminated()` within 200 ms, destroys the request, removes the `.part` file and calls `cb.done(-1)`.
- **No handler / `setHttpsHandler(null)`:** `NodeInstallMgr::createHTTPTransport()` falls back to the default libcurl transport.
- **Shutdown or handler replacement:** clearing the handler completes all pending requests with a failure, so no worker thread stays blocked on a request that can no longer be answered.

## Limitations

- `putURL()` (uploads) is not supported.
- Only HTTP and HTTPS are handled; FTP sources still use SWORD's own FTP transport.
- Cancellation: `cancelInstallation()` calls `NodeInstallMgr::cancel()`, which sets a sticky flag and calls `InstallMgr::terminate()`. SWORD creates a new transport per download and `terminate()` is a no-op without an active transport, so `NodeInstallMgr` re-applies the flag to every transport it creates (HTTP and FTP). The active download is aborted through the handler's `isTerminated()` polling and `installModule` rejects with `-1`. The flag is cleared at the start of each `installModule`. A cancel arriving after the download finished (during unzip/installation) cannot be honoured, because SWORD offers no way to interrupt that step.
