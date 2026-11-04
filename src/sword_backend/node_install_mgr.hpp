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

#ifndef _NODE_INSTALL_MGR
#define _NODE_INSTALL_MGR

#include <atomic>
#include <memory>

#include <installmgr.h>

#include "http_bridge.hpp"

/** An InstallMgr that uses NodeHttpTransport for HTTP and HTTPS sources when a bridge is available. */
class NodeInstallMgr : public sword::InstallMgr {
public:
    NodeInstallMgr(const char* privatePath, sword::StatusReporter* statusReporter, std::shared_ptr<HttpBridge> bridge);

    void setHttpBridge(std::shared_ptr<HttpBridge> bridge);

    /** Requests cancellation. The request is sticky: it also applies to transports created later,
        until resetCancel() is called. */
    void cancel();

    /** Clears a previous cancellation request. Call at the start of an installation. */
    void resetCancel();

    bool isCancelRequested() const;

protected:
    virtual sword::RemoteTransport* createHTTPTransport(const char* host, sword::StatusReporter* statusReporter);
    virtual sword::RemoteTransport* createFTPTransport(const char* host, sword::StatusReporter* statusReporter);

private:
    std::shared_ptr<HttpBridge> _bridge;
    std::atomic<bool> _cancelRequested{false};
};

#endif // _NODE_INSTALL_MGR
