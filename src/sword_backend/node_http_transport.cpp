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

#include <cctype>
#include <cstdlib>
#include <cstring>

#include <filemgr.h>
#include <swlog.h>

#include "node_http_transport.hpp"

using namespace std;
using namespace sword;

namespace {
    // The size starts after the 2nd "<td" and the ">" following it (Apache style directory index)
    const char* findSizeStart(const char* buffer)
    {
        const char* pEnd = strstr(buffer, "<td");
        if (pEnd == NULL) return NULL;

        const char* listing = pEnd + 2;
        pEnd = strstr(listing, "<td");
        if (pEnd == NULL) return NULL;

        listing = pEnd + 2;
        pEnd = strchr(listing, '>');
        if (pEnd == NULL) return NULL;

        return pEnd + 1;
    }
}

NodeHttpTransport::NodeHttpTransport(const char* host, StatusReporter* statusReporter, shared_ptr<HttpBridge> bridge)
    : RemoteTransport(host, statusReporter), _bridge(bridge)
{
}

char NodeHttpTransport::getURL(const char* destPath, const char* sourceURL, SWBuf* destBuf)
{
    if (!_bridge || !_bridge->isAvailable()) return -2;
    if (term) return -1;

    HttpRequest request;
    request.url = sourceURL ? sourceURL : "";
    request.toBuffer = (destBuf != 0);
    request.timeoutMillis = timeoutMillis;
    request.caInfo = caInfo.c_str();
    request.unverifiedPeerAllowed = unverifiedPeerAllowed;

    if (!request.toBuffer) {
        if (!destPath || !*destPath) return -10;
        request.destPath = destPath;
        FileMgr::createParent(destPath);
    }

    StatusReporter* reporter = statusReporter;
    request.progress = [reporter](unsigned long total, unsigned long completed) {
        if (reporter) reporter->update(total, completed);
    };

    const bool* termFlag = &term;
    request.isTerminated = [termFlag]() { return *termFlag; };

    HttpResult result = _bridge->request(request);

    if (result.status == 0 && destBuf) {
        *destBuf = "";
        destBuf->append(result.body.data(), (long)result.body.size());
    }

    return (char)result.status;
}

char NodeHttpTransport::putURL(const char* /* destURL */, const char* /* sourcePath */, SWBuf* /* sourceBuf */)
{
    return -5;
}

vector<struct DirEntry> NodeHttpTransport::getDirList(const char* dirURL)
{
    vector<struct DirEntry> dirList;

    SWBuf dirBuf;
    if (getURL("", dirURL, &dirBuf)) {
        SWLog::getSystemLog()->logWarning("NodeHttpTransport::getDirList: failed to get dir %s\n", dirURL);
        return dirList;
    }

    const char* pBuf = strstr(dirBuf.c_str(), "<a href=\"");
    while (pBuf != NULL) {
        pBuf += 9;
        const char* pBufEnd = strchr(pBuf, '\"');
        if (!pBufEnd) break;

        int nameLength = (int)(pBufEnd - pBuf);
        SWBuf possibleName;
        possibleName.setFormatted("%.*s", nameLength, pBuf);

        if (isalnum((unsigned char)possibleName[0])) {
            pBuf = pBufEnd;
            double size = 0;
            const char* sizeStart = findSizeStart(pBuf);
            if (sizeStart != NULL) {
                char* sizeEnd = 0;
                size = strtod(sizeStart, &sizeEnd);
                if (sizeEnd[0] == 'K') size *= 1024;
                else if (sizeEnd[0] == 'M') size *= 1048576;
                pBuf = sizeEnd;
            }

            struct DirEntry entry;
            entry.name = possibleName;
            entry.size = (unsigned long)size;
            entry.isDirectory = possibleName.endsWith("/");
            entry.modTime = 0;
            dirList.push_back(entry);
        } else {
            pBuf += nameLength;
        }

        pBuf++;
        pBuf = strstr(pBuf, "<a href=\"");
    }

    return dirList;
}

RemoteTransport* NodeInstallMgr::createHTTPTransport(const char* host, StatusReporter* statusReporter)
{
    if (_bridge && _bridge->isAvailable()) {
        return new NodeHttpTransport(host, statusReporter, _bridge);
    }

    return InstallMgr::createHTTPTransport(host, statusReporter);
}
