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

#include "node_install_mgr.hpp"

#include "node_http_transport.hpp"

using namespace std;
using namespace sword;

NodeInstallMgr::NodeInstallMgr(const char* privatePath, StatusReporter* statusReporter, shared_ptr<HttpBridge> bridge)
    : InstallMgr(privatePath, statusReporter), _bridge(bridge)
{
}

void NodeInstallMgr::setHttpBridge(shared_ptr<HttpBridge> bridge)
{
    _bridge = bridge;
}

void NodeInstallMgr::cancel()
{
    _cancelRequested = true;
    terminate();
}

void NodeInstallMgr::resetCancel()
{
    _cancelRequested = false;
}

bool NodeInstallMgr::isCancelRequested() const
{
    return _cancelRequested;
}

RemoteTransport* NodeInstallMgr::createHTTPTransport(const char* host, StatusReporter* statusReporter)
{
    RemoteTransport* transport;

    if (_bridge && _bridge->isAvailable()) {
        transport = new NodeHttpTransport(host, statusReporter, _bridge);
    } else {
        transport = InstallMgr::createHTTPTransport(host, statusReporter);
    }

    // SWORD creates a new transport per download, so a cancel arriving between downloads would be lost
    if (_cancelRequested) transport->terminate();
    return transport;
}

RemoteTransport* NodeInstallMgr::createFTPTransport(const char* host, StatusReporter* statusReporter)
{
    RemoteTransport* transport = InstallMgr::createFTPTransport(host, statusReporter);
    if (_cancelRequested) transport->terminate();
    return transport;
}
