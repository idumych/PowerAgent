// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT
//
// OpenCode's v2 server API, as PowerAgent uses it: parsing its answers and
// events into plain structs, and building request bodies. No I/O here.

#ifndef POWERAGENT_API_H
#define POWERAGENT_API_H

#include <string>
#include <vector>

#include "Json.h"

namespace pc {

struct Session {
    std::string id;
    std::string title;
    std::string directory;
    double updated = 0;    // ms since the epoch
};

// One block of the conversation, as the window shows it.
struct Entry {
    enum Kind { User, Assistant, Tool, Error };
    Kind kind = Assistant;
    std::string messageID;  // the assistant message a text or tool belongs to
    std::string toolID;     // tools only
    std::string text;       // the words; for a tool, "name: what it works on"
    std::string detail;     // a tool's output
};

struct Permission {
    std::string id;
    std::string sessionID;
    std::string action;     // e.g. "shell", "edit"
    std::string resources;  // what it applies to, one per line
};

struct Event {
    enum Kind {
        Other,
        SessionsChanged,    // created, renamed or deleted: reload the list
        Busy,               // the agent started working
        Idle,               // the agent finished (failed: see error)
        TextDelta,          // text: the next piece of an assistant reply
        TextEnded,          // text: the whole reply
        ToolCalled,         // id, text: a tool started (its name)
        ToolInput,          // id, text: what it works on ("ls -la")
        ToolEnded,          // id, detail: its output
        PermissionAsked,    // permission
        PermissionReplied
    };
    Kind kind = Other;
    std::string type;       // OpenCode's event type
    std::string sessionID;
    std::string messageID;
    std::string id;
    std::string text;
    std::string detail;
    std::string error;      // Idle after a failure, or a failed tool
    Permission permission;
};

std::vector<Session> ParseSessions(const Json& response);
Session ParseSession(const Json& info);
// The messages endpoint lists newest first; this returns them oldest first.
std::vector<Entry> ParseMessages(const Json& response);
std::vector<Permission> ParsePermissions(const Json& response);
Permission ParsePermission(const Json& info);
Event ParseEvent(const std::string& data);

// "shell: ls -la", "read: src/main.cpp"; without a name just "ls -la"
std::string ToolSummary(const std::string& name, const Json& input);
std::string ContentText(const Json& content);

std::string UrlEncode(const std::string& s);
std::string CreateSessionBody(const std::string& directory);
std::string PromptBody(const std::string& text);
std::string PermissionReplyBody(const std::string& decision);

}  // namespace pc

#endif  // POWERAGENT_API_H
