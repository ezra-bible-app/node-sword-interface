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

#ifndef _HTTP_BRIDGE
#define _HTTP_BRIDGE

#include <string>
#include <functional>

struct HttpRequest {
    std::string url;
    std::string destPath;
    bool toBuffer = false;
    long timeoutMillis = 0;
    std::string caInfo;
    bool unverifiedPeerAllowed = false;

    std::function<void(unsigned long total, unsigned long completed)> progress;
    std::function<bool()> isTerminated;
};

struct HttpResult {
    // SWORD transport codes: 0 ok, -1 terminated, -2 connection error, -3 access denied,
    // -4 not found, -5 other HTTP error, -10 other error
    int status = -2;
    std::string body;
};

/** Executes HTTP(S) requests on behalf of the SWORD transport layer.
 * The base implementation is never available, in which case SWORD falls back to its default transport. */
class HttpBridge {
public:
    virtual ~HttpBridge() {}

    virtual bool isAvailable() const { return false; }

    /** Blocks the calling thread until the request has finished. May be called from any thread. */
    virtual HttpResult request(const HttpRequest& /* request */) { return HttpResult(); }
};

#endif // _HTTP_BRIDGE
