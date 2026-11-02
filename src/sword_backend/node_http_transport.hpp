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

#ifndef _NODE_HTTP_TRANSPORT
#define _NODE_HTTP_TRANSPORT

#include <memory>
#include <vector>

#include <remotetrans.h>
#include <installmgr.h>

#include "http_bridge.hpp"

/** A SWORD RemoteTransport that delegates HTTP(S) requests to an HttpBridge. */
class NodeHttpTransport : public sword::RemoteTransport {
public:
    NodeHttpTransport(const char* host, sword::StatusReporter* statusReporter, std::shared_ptr<HttpBridge> bridge);

    /**
     * Downloads a URL through the HTTP bridge, writing the response to destBuf
     * when provided or to destPath otherwise. File downloads create parent
     * directories; requests use the configured timeout and TLS settings and
     * report progress or termination through SWORD's status reporter.
     * Returns 0 on success, -1 if terminated, -2 if the bridge is unavailable
     * or the connection fails, -3 for access denied, -4 if not found, -5 for
     * another HTTP error, or -10 for another error (including a missing
     * destPath when destBuf is not provided).
     */
    virtual char getURL(const char* destPath, const char* sourceURL, sword::SWBuf* destBuf = 0);

    /**
     * Uploads a file or buffer to a URL. Uploads are not supported by this
     * transport; this method always returns -5.
     */
    virtual char putURL(const char* destURL, const char* sourcePath, sword::SWBuf* sourceBuf = 0);

    /**
     * Retrieves and parses a remote directory listing.
     * Entry sizes are reported in bytes, directory status is inferred from the
     * entry name, and modification times are unavailable (zero). Returns an
     * empty vector if the listing cannot be fetched.
     */
    virtual std::vector<struct sword::DirEntry> getDirList(const char* dirURL);

private:
    std::shared_ptr<HttpBridge> _bridge;
};

/** An InstallMgr that uses NodeHttpTransport for HTTP and HTTPS sources as long as a bridge is available. */
class NodeInstallMgr : public sword::InstallMgr {
public:
    NodeInstallMgr(const char* privatePath, sword::StatusReporter* statusReporter, std::shared_ptr<HttpBridge> bridge)
        : sword::InstallMgr(privatePath, statusReporter), _bridge(bridge) {}

    void setHttpBridge(std::shared_ptr<HttpBridge> bridge) { _bridge = bridge; }

protected:
    virtual sword::RemoteTransport* createHTTPTransport(const char* host, sword::StatusReporter* statusReporter);

private:
    std::shared_ptr<HttpBridge> _bridge;
};

#endif // _NODE_HTTP_TRANSPORT
