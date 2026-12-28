// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT
//
// Talks to OpenCode's server so the window never blocks: starts the server
// (or uses one elsewhere, from the settings or POWERAGENT_SERVER and
// POWERAGENT_PASSWORD), runs every
// request on this looper's thread, and forwards the event stream from a
// thread of its own. Results go back to the window as messages.

#ifndef POWERAGENT_BACKEND_H
#define POWERAGENT_BACKEND_H

#include <atomic>
#include <memory>
#include <string>
#include <thread>

#include <Looper.h>
#include <Messenger.h>

#include "Http.h"
#include "Server.h"

class Backend : public BLooper {
public:
    // remote: use the server at address ("host:port") with password instead
    // of starting one.
    Backend(const BMessenger& window, const std::string& logPath, bool remote,
        const std::string& address, const std::string& password);
    virtual ~Backend();

    virtual void MessageReceived(BMessage* message);
    // Stops the event thread and the server; call before Quit().
    void Shutdown();

private:
    void _Start();
    void _Status(const char* text, bool ready = false, bool failed = false);
    void _Failed(const std::string& what, const pc::HttpResponse& r);
    bool _Check(const std::string& what, const pc::HttpResponse& r);
    void _LoadSessions();
    void _LoadMessages(const std::string& session);
    void _EventLoop();

    BMessenger fWindow;
    std::string fLogPath;
    bool fRemote;
    std::string fAddress;
    std::string fPassword;
    pc::ServerProcess fServer;
    std::unique_ptr<pc::HttpClient> fHttp;
    std::thread fEvents;
    std::atomic<bool> fQuitting;
};

#endif  // POWERAGENT_BACKEND_H
