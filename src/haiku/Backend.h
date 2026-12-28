// Copyright 2026, the PowerCode contributors
// SPDX-License-Identifier: MIT
//
// Talks to OpenCode's server so the window never blocks: starts the server
// (or uses the one POWERCODE_SERVER and POWERCODE_PASSWORD name), runs every
// request on this looper's thread, and forwards the event stream from a
// thread of its own. Results go back to the window as messages.

#ifndef POWERCODE_BACKEND_H
#define POWERCODE_BACKEND_H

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
    Backend(const BMessenger& window, const std::string& logPath);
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
    pc::ServerProcess fServer;
    std::unique_ptr<pc::HttpClient> fHttp;
    std::thread fEvents;
    std::atomic<bool> fQuitting;
};

#endif  // POWERCODE_BACKEND_H
