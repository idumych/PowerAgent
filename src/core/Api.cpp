// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT

#include "Api.h"

#include <cstdio>

namespace pc {

Session ParseSession(const Json& info)
{
    Session s;
    s.id = info["id"].Str();
    s.title = info["title"].Str();
    s.directory = info["location"]["directory"].Str();
    s.updated = info["time"]["updated"].Num();
    return s;
}

std::vector<Session> ParseSessions(const Json& response)
{
    std::vector<Session> out;
    for (const Json& info : response["data"].Items())
        out.push_back(ParseSession(info));
    return out;
}

std::string ContentText(const Json& content)
{
    std::string text;
    for (const Json& part : content.Items()) {
        if (part["type"].Str() != "text")
            continue;
        if (!text.empty() && text.back() != '\n')
            text += '\n';
        text += part["text"].Str();
    }
    return text;
}

std::string ToolSummary(const std::string& name, const Json& input)
{
    static const char* kKeys[] = {"command", "filePath", "path", "pattern", "url",
        "query", "description"};
    for (const char* key : kKeys) {
        std::string value = input[key].Str();
        if (!value.empty())
            return name.empty() ? value : name + ": " + value;
    }
    return name;
}

std::vector<Entry> ParseMessages(const Json& response)
{
    std::vector<Entry> out;
    const std::vector<Json>& items = response["data"].Items();
    for (auto it = items.rbegin(); it != items.rend(); ++it) {
        const Json& m = *it;
        std::string type = m["type"].Str();
        if (type == "user") {
            Entry e;
            e.kind = Entry::User;
            e.messageID = m["id"].Str();
            e.text = m["text"].Str();
            out.push_back(e);
        } else if (type == "assistant") {
            for (const Json& part : m["content"].Items()) {
                Entry e;
                e.messageID = m["id"].Str();
                std::string partType = part["type"].Str();
                if (partType == "text") {
                    e.kind = Entry::Assistant;
                    e.text = part["text"].Str();
                } else if (partType == "tool") {
                    e.kind = Entry::Tool;
                    e.toolID = part["id"].Str();
                    e.text = ToolSummary(part["name"].Str(), part["state"]["input"]);
                    e.detail = ContentText(part["state"]["content"]);
                } else {
                    continue;
                }
                out.push_back(e);
            }
            std::string error = m["error"]["message"].Str();
            if (!error.empty()) {
                Entry e;
                e.kind = Entry::Error;
                e.messageID = m["id"].Str();
                e.text = error;
                out.push_back(e);
            }
        }
    }
    return out;
}

Permission ParsePermission(const Json& info)
{
    Permission p;
    p.id = info["id"].Str();
    p.sessionID = info["sessionID"].Str();
    p.action = info["action"].Str();
    for (const Json& r : info["resources"].Items()) {
        if (!p.resources.empty())
            p.resources += '\n';
        p.resources += r.Str();
    }
    return p;
}

std::vector<Permission> ParsePermissions(const Json& response)
{
    std::vector<Permission> out;
    for (const Json& info : response["data"].Items())
        out.push_back(ParsePermission(info));
    return out;
}

Event ParseEvent(const std::string& text)
{
    Event e;
    bool ok;
    Json j = Json::Parse(text, &ok);
    if (!ok)
        return e;
    const Json& d = j["data"];
    e.type = j["type"].Str();
    e.sessionID = d["sessionID"].Str();
    e.messageID = d["assistantMessageID"].Str();
    const std::string& t = e.type;
    if (t == "session.created" || t == "session.renamed" || t == "session.deleted"
        || t == "session.updated") {
        e.kind = Event::SessionsChanged;
        e.text = d["title"].Str();
    } else if (t == "session.execution.started") {
        e.kind = Event::Busy;
    } else if (t.compare(0, 18, "session.execution.") == 0) {
        // succeeded, failed, interrupted
        e.kind = Event::Idle;
        if (t != "session.execution.succeeded") {
            e.error = d["error"]["message"].Str();
            if (e.error.empty())
                e.error = t == "session.execution.interrupted" ? "Stopped." : "The agent failed.";
        }
    } else if (t == "session.text.delta") {
        e.kind = Event::TextDelta;
        e.text = d["delta"].Str();
    } else if (t == "session.text.ended") {
        e.kind = Event::TextEnded;
        e.text = d["text"].Str();
    } else if (t == "session.tool.input.started") {
        e.kind = Event::ToolCalled;
        e.id = d["id"].Str();
        e.text = d["name"].Str();
    } else if (t == "session.tool.called") {
        // carries the input but not the tool's name
        e.kind = Event::ToolInput;
        e.id = d["id"].Str();
        e.text = ToolSummary("", d["input"]);
    } else if (t == "session.tool.success" || t == "session.tool.failed"
        || t == "session.tool.error") {
        e.kind = Event::ToolEnded;
        e.id = d["id"].Str();
        e.detail = ContentText(d["content"]);
        if (t != "session.tool.success")
            e.error = d["error"]["message"].Str(d["message"].Str("The tool failed."));
    } else if (t == "permission.asked") {
        e.kind = Event::PermissionAsked;
        e.permission = ParsePermission(d);
    } else if (t == "permission.replied") {
        e.kind = Event::PermissionReplied;
        e.id = d["requestID"].Str(d["id"].Str());
    }
    return e;
}

std::string UrlEncode(const std::string& s)
{
    std::string out;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += char(c);
        } else {
            char buf[4];
            snprintf(buf, sizeof(buf), "%%%02X", c);
            out += buf;
        }
    }
    return out;
}

std::string CreateSessionBody(const std::string& directory)
{
    return Json::MakeObject()
        .Set("location", Json::MakeObject().Set("directory", directory))
        .Dump();
}

std::string PromptBody(const std::string& text)
{
    return Json::MakeObject().Set("text", text).Dump();
}

std::string PermissionReplyBody(const std::string& decision)
{
    return Json::MakeObject().Set("decision", decision).Dump();
}

}  // namespace pc
