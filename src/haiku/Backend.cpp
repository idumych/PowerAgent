// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT

#include "Backend.h"

#include <cstdlib>
#include <fstream>
#include <unistd.h>
#include <vector>

#include "Api.h"
#include "Json.h"
#include "Messages.h"

using namespace pc;

namespace {

const uint32 kStart = 'strt';

std::string LastLines(const std::string& path, size_t count)
{
    std::ifstream in(path);
    std::string line, out;
    std::vector<std::string> lines;
    while (std::getline(in, line))
        lines.push_back(line);
    size_t start = lines.size() > count ? lines.size() - count : 0;
    for (size_t i = start; i < lines.size(); i++)
        out += lines[i] + "\n";
    return out;
}

std::string Field(BMessage* message, const char* name)
{
    const char* value = message->FindString(name);
    return value != nullptr ? value : "";
}

}  // namespace

Backend::Backend(const BMessenger& window, const std::string& logPath, bool remote,
    const std::string& address, const std::string& password)
    :
    BLooper("backend"),
    fWindow(window),
    fLogPath(logPath),
    fRemote(remote),
    fAddress(address),
    fPassword(password),
    fQuitting(false)
{
    PostMessage(kStart);
}

Backend::~Backend()
{
    Shutdown();
}

void Backend::Shutdown()
{
    fQuitting = true;
    if (fHttp)
        fHttp->CancelStream();
    if (fEvents.joinable())
        fEvents.join();
    fServer.Stop();
}

void Backend::_Status(const char* text, bool ready, bool failed)
{
    BMessage m(kServerStatus);
    m.AddString("text", text);
    m.AddBool("ready", ready);
    m.AddBool("failed", failed);
    fWindow.SendMessage(&m);
}

void Backend::_Failed(const std::string& what, const HttpResponse& r)
{
    std::string text = what + ": ";
    if (r.status == 0) {
        text += r.error;
    } else {
        std::string message = Json::Parse(r.body)["message"].Str();
        text += message.empty() ? "the server answered " + std::to_string(r.status) : message;
    }
    BMessage m(kRequestFailed);
    m.AddString("text", text.c_str());
    fWindow.SendMessage(&m);
}

bool Backend::_Check(const std::string& what, const HttpResponse& r)
{
    if (r.status >= 200 && r.status < 300)
        return true;
    _Failed(what, r);
    return false;
}

void Backend::_Start()
{
    // The environment wins over the settings (tests use it).
    const char* env = getenv("POWERAGENT_SERVER");
    if (env != nullptr && *env != 0) {
        fRemote = true;
        fAddress = env;
        const char* pw = getenv("POWERAGENT_PASSWORD");
        fPassword = pw != nullptr ? pw : "";
    }
    bool external = fRemote;
    std::string host = "127.0.0.1";
    int port;
    std::string password;
    if (external) {
        size_t colon = fAddress.rfind(':');
        host = fAddress.substr(0, colon);
        port = colon == std::string::npos ? 4096 : atoi(fAddress.c_str() + colon + 1);
        password = fPassword;
        _Status(("Connecting to OpenCode at " + fAddress + "…").c_str());
    } else {
        const char* command = getenv("POWERAGENT_OPENCODE");
        std::string error;
        _Status("Starting OpenCode…");
        if (!fServer.Start(command != nullptr ? command : "opencode", fLogPath, &error)) {
            error += "\n\nInstall OpenCode from https://opencode.ai, or connect to an "
                "OpenCode server on another computer in Settings.";
            _Status(error.c_str(), false, true);
            return;
        }
        port = fServer.Port();
        password = fServer.Password();
    }
    fHttp.reset(new HttpClient(host, port, password));

    // Node takes a while to load OpenCode on a slow machine.
    HttpResponse r;
    for (int i = 0; i < 360 && !fQuitting; i++) {
        r = fHttp->Request("GET", "/api/location");
        // OpenCode answers 503 "service_starting" for a few seconds while it loads.
        if (r.status != 0 && r.status != 503)
            break;
        if (!external && !fServer.Running()) {
            std::string text = "OpenCode's server stopped.\n\n" + LastLines(fLogPath, 8);
            _Status(text.c_str(), false, true);
            return;
        }
        usleep(500000);
    }
    if (r.status != 200) {
        std::string text = r.status == 401 ? "OpenCode's server refused the password."
            : r.status == 0 ? "OpenCode's server didn't answer: " + r.error
                            : "OpenCode's server answered " + std::to_string(r.status) + ".";
        _Status(text.c_str(), false, true);
        return;
    }
    fEvents = std::thread(&Backend::_EventLoop, this);
    BMessage ready(kServerStatus);
    ready.AddString("text", "Ready");
    ready.AddBool("ready", true);
    ready.AddBool("remote", external);
    ready.AddString("folder", Json::Parse(r.body)["directory"].Str().c_str());
    fWindow.SendMessage(&ready);
    _LoadSessions();
}

void Backend::_EventLoop()
{
    while (!fQuitting) {
        std::string error = fHttp->Stream("/api/event", [this](const std::string& data) {
            BMessage m(kServerEvent);
            m.AddString("data", data.c_str());
            fWindow.SendMessage(&m);
        });
        if (fQuitting)
            break;
        _Status(("Lost OpenCode's events" + (error.empty() ? "" : ": " + error)
            + ". Reconnecting…").c_str());
        sleep(1);
        _Status("Ready", true);
    }
}

void Backend::_LoadSessions()
{
    HttpResponse r = fHttp->Request("GET", "/api/session?limit=200&order=desc");
    if (!_Check("Can't list the sessions", r))
        return;
    BMessage m(kSessionsLoaded);
    for (const Session& s : ParseSessions(Json::Parse(r.body))) {
        m.AddString("id", s.id.c_str());
        m.AddString("title", s.title.c_str());
        m.AddString("folder", s.directory.c_str());
    }
    fWindow.SendMessage(&m);

    r = fHttp->Request("GET", "/api/permission/request");
    if (r.status != 200)
        return;
    BMessage p(kPermissionsLoaded);
    for (const Permission& perm : ParsePermissions(Json::Parse(r.body))) {
        p.AddString("session", perm.sessionID.c_str());
        p.AddString("request", perm.id.c_str());
        p.AddString("action", perm.action.c_str());
        p.AddString("resources", perm.resources.c_str());
    }
    if (!p.IsEmpty())
        fWindow.SendMessage(&p);
}

void Backend::_LoadMessages(const std::string& session)
{
    HttpResponse r = fHttp->Request("GET",
        "/api/session/" + UrlEncode(session) + "/message?limit=500&order=desc");
    if (!_Check("Can't load the conversation", r))
        return;
    BMessage m(kMessagesLoaded);
    m.AddString("session", session.c_str());
    for (const Entry& e : ParseMessages(Json::Parse(r.body))) {
        m.AddInt32("kind", e.kind);
        m.AddString("text", e.text.c_str());
        m.AddString("detail", e.detail.c_str());
        m.AddString("message", e.messageID.c_str());
        m.AddString("tool", e.toolID.c_str());
    }
    fWindow.SendMessage(&m);
}

void Backend::MessageReceived(BMessage* message)
{
    if (message->what != kStart && !fHttp) {
        BLooper::MessageReceived(message);
        return;
    }
    std::string session = Field(message, "session");
    std::string path = "/api/session/" + UrlEncode(session);
    switch (message->what) {
        case kStart:
            _Start();
            break;
        case kLoadSessions:
            _LoadSessions();
            break;
        case kLoadMessages:
            _LoadMessages(session);
            break;
        case kSendPrompt: {
            if (session.empty()) {
                HttpResponse r = fHttp->Request("POST", "/api/session",
                    CreateSessionBody(Field(message, "folder")));
                if (!_Check("Can't start a session", r))
                    break;
                session = Json::Parse(r.body)["data"]["id"].Str();
                path = "/api/session/" + UrlEncode(session);
                BMessage created(kSessionCreated);
                created.AddString("session", session.c_str());
                fWindow.SendMessage(&created);
            }
            _Check("Can't send the message", fHttp->Request("POST", path + "/prompt",
                PromptBody(Field(message, "text"))));
            break;
        }
        case kInterrupt:
            _Check("Can't stop the agent", fHttp->Request("POST", path + "/interrupt"));
            break;
        case kReplyPermission:
            _Check("Can't answer the permission request",
                fHttp->Request("POST", path + "/permission/"
                    + UrlEncode(Field(message, "request")) + "/reply",
                    PermissionReplyBody(Field(message, "decision"))));
            break;
        case kDeleteSession:
            if (_Check("Can't delete the session", fHttp->Request("DELETE", path)))
                _LoadSessions();
            break;
        default:
            BLooper::MessageReceived(message);
    }
}
