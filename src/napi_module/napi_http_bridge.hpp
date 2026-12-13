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

#ifndef _NAPI_HTTP_BRIDGE
#define _NAPI_HTTP_BRIDGE

#include <napi.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <set>

#include "http_bridge.hpp"

/** Forwards HTTP requests from arbitrary worker threads to a JavaScript handler running on the main thread. */
class NapiHttpBridge : public HttpBridge {
public:
    struct State;

    virtual ~NapiHttpBridge();

    virtual bool isAvailable() const { return _available; }
    virtual HttpResult request(const HttpRequest& request);

    /** Installs the JS handler: handler(request, callbacks). Replaces a previously set handler. */
    void setHandler(Napi::Env env, const Napi::Function& handler);

    /** Removes the handler. Requests in flight are failed with a connection error. */
    void clearHandler();

private:
    std::mutex _mutex;
    Napi::ThreadSafeFunction _tsfn;
    std::atomic<bool> _available{false};
    std::shared_ptr<std::atomic<bool>> _tsfnAlive;
    std::set<std::shared_ptr<State>> _pending;
};

#endif // _NAPI_HTTP_BRIDGE
