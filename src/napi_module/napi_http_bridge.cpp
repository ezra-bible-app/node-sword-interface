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

#include <future>
#include <vector>

#include "napi_http_bridge.hpp"

struct NapiHttpBridge::State {
    HttpRequest request;
    std::promise<HttpResult> promise;
    std::atomic<bool> completed{false};

    // Only the first completion counts, later ones (e.g. a misbehaving handler) are ignored
    void complete(HttpResult result) {
        if (!completed.exchange(true)) {
            promise.set_value(std::move(result));
        }
    }
};

typedef std::shared_ptr<NapiHttpBridge::State> StatePtr;

static void invokeHandler(Napi::Env env, Napi::Function handler, StatePtr* holder)
{
    StatePtr state = *holder;
    delete holder;

    if (static_cast<napi_env>(env) == nullptr) { // the function is being torn down
        state->complete(HttpResult());
        return;
    }

    Napi::HandleScope scope(env);

    Napi::Object jsRequest = Napi::Object::New(env);
    jsRequest.Set("url", Napi::String::New(env, state->request.url));
    jsRequest.Set("destPath", Napi::String::New(env, state->request.destPath));
    jsRequest.Set("toBuffer", Napi::Boolean::New(env, state->request.toBuffer));
    jsRequest.Set("timeoutMillis", Napi::Number::New(env, (double)state->request.timeoutMillis));
    jsRequest.Set("caInfo", Napi::String::New(env, state->request.caInfo));
    jsRequest.Set("unverifiedPeerAllowed", Napi::Boolean::New(env, state->request.unverifiedPeerAllowed));

    Napi::Object callbacks = Napi::Object::New(env);

    callbacks.Set("progress", Napi::Function::New(env, [state](const Napi::CallbackInfo& info) {
        if (!state->completed && state->request.progress && info.Length() >= 2
            && info[0].IsNumber() && info[1].IsNumber()) {
            double total = info[0].As<Napi::Number>().DoubleValue();
            double completed = info[1].As<Napi::Number>().DoubleValue();
            state->request.progress((unsigned long)(total < 0 ? 0 : total),
                                    (unsigned long)(completed < 0 ? 0 : completed));
        }
    }));

    callbacks.Set("isTerminated", Napi::Function::New(env, [state](const Napi::CallbackInfo& info) {
        bool terminated = !state->completed && state->request.isTerminated && state->request.isTerminated();
        return Napi::Boolean::New(info.Env(), terminated);
    }));

    callbacks.Set("done", Napi::Function::New(env, [state](const Napi::CallbackInfo& info) {
        HttpResult result;
        if (info.Length() >= 1 && info[0].IsNumber()) {
            result.status = info[0].As<Napi::Number>().Int32Value();
        }
        if (result.status == 0 && info.Length() >= 2 && info[1].IsBuffer()) {
            Napi::Buffer<char> buffer = info[1].As<Napi::Buffer<char>>();
            result.body.assign(buffer.Data(), buffer.Length());
        }
        state->complete(std::move(result));
    }));

    handler.Call({ jsRequest, callbacks });

    if (env.IsExceptionPending()) {
        env.GetAndClearPendingException();
        state->complete(HttpResult());
    }
}

NapiHttpBridge::~NapiHttpBridge()
{
    clearHandler();
}

void NapiHttpBridge::setHandler(Napi::Env env, const Napi::Function& handler)
{
    clearHandler();

    std::lock_guard<std::mutex> lock(_mutex);
    // At environment teardown Node destroys the thread-safe function itself. The finalizer records
    // this, so that a later clearHandler() (from the object finalizer) does not release a dead function.
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
    _tsfnAlive = alive;
    _tsfn = Napi::ThreadSafeFunction::New(env, handler, "SwordHttpsHandler", 0, 1,
                                          [alive](Napi::Env) { alive->store(false); });
    _tsfn.Unref(env); // an idle handler must not keep the process alive
    _available = true;
}

void NapiHttpBridge::clearHandler()
{
    std::vector<StatePtr> pending;
    bool release = false;
    Napi::ThreadSafeFunction tsfn;

    {
        std::lock_guard<std::mutex> lock(_mutex);
        release = _available && _tsfnAlive && _tsfnAlive->load();
        _available = false;
        tsfn = _tsfn;
        pending.assign(_pending.begin(), _pending.end());
    }

    for (size_t i = 0; i < pending.size(); i++) {
        pending[i]->complete(HttpResult());
    }

    if (release) {
        tsfn.Release();
    }
}

HttpResult NapiHttpBridge::request(const HttpRequest& request)
{
    StatePtr state = std::make_shared<State>();
    state->request = request;
    std::future<HttpResult> future = state->promise.get_future();

    Napi::ThreadSafeFunction tsfn;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (!_available) return HttpResult();

        tsfn = _tsfn;
        if (tsfn.Acquire() != napi_ok) return HttpResult();
        _pending.insert(state);
    }

    StatePtr* holder = new StatePtr(state);
    if (tsfn.BlockingCall(holder, invokeHandler) != napi_ok) {
        delete holder;
        state->complete(HttpResult());
    }

    HttpResult result = future.get();

    {
        std::lock_guard<std::mutex> lock(_mutex);
        _pending.erase(state);
    }
    tsfn.Release();

    return result;
}
