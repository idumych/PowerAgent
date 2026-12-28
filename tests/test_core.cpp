// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT
//
// Tests of the portable core. `test_core DATA_DIR` runs the unit tests against
// recorded server answers; `test_core DATA_DIR --live` also starts a real
// `opencode serve` (tests/live.sh sets up its config and fake model).

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <thread>
#include <unistd.h>

#include "Api.h"
#include "Http.h"
#include "Json.h"
#include "Server.h"

using namespace pc;

static int sChecks = 0;
static int sFailures = 0;

#define CHECK(cond) \
    do { \
        sChecks++; \
        if (!(cond)) { \
            sFailures++; \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

static std::string ReadFile(const std::string& path)
{
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static void TestJson()
{
    bool ok;
    Json j = Json::Parse(
        "{\"a\":[1,2.5,-3e2,true,false,null],\"s\":\"x\\\"\\n\\u00e9\\ud83d\\ude00\"}", &ok);
    CHECK(ok);
    CHECK(j["a"].Size() == 6);
    CHECK(j["a"][1].Num() == 2.5);
    CHECK(j["a"][2].Num() == -300);
    CHECK(j["a"][3].Truthy() && !j["a"][4].Truthy() && j["a"][5].IsNull());
    CHECK(j["s"].Str() == "x\"\n\xc3\xa9\xf0\x9f\x98\x80");
    CHECK(j["missing"]["deeper"].Str("def") == "def");
    CHECK(Json::Parse(j.Dump())["s"].Str() == j["s"].Str());
    Json::Parse("{\"a\":", &ok);
    CHECK(!ok);
    Json::Parse("[1,]", &ok);
    CHECK(!ok);
    Json::Parse("{} x", &ok);
    CHECK(!ok);
    CHECK(Json::MakeObject().Set("n", 42).Set("t", "a\tb").Dump()
        == "{\"n\":42,\"t\":\"a\\tb\"}");
    CHECK(Json(1798431419206.0).Dump() == "1798431419206");
}

static void TestHttpParts()
{
    CHECK(Base64("opencode:pw") == "b3BlbmNvZGU6cHc=");
    CHECK(Base64("ab") == "YWI=");
    CHECK(Base64("") == "");

    // chunked body split at awkward places
    ChunkDecoder d;
    std::string out;
    const char* wire = "5\r\nhello\r\n7;ext=1\r\n, world\r\n0\r\n\r\n";
    for (const char* p = wire; *p != 0; p++)
        CHECK(d.Feed(std::string(1, *p), out));
    CHECK(out == "hello, world");
    CHECK(d.Done());
    ChunkDecoder bad;
    CHECK(!bad.Feed("zz\r\n", out));

    std::vector<std::string> events;
    SseParser sse;
    auto add = [&](const std::string& e) { events.push_back(e); };
    sse.Feed("data: {\"a\":1}\r\n\r\n: heartbeat\n\nda", add);
    sse.Feed("ta: one\ndata: two\n\nid: 5\n", add);
    CHECK(events.size() == 2);
    CHECK(events.size() == 2 && events[0] == "{\"a\":1}");
    CHECK(events.size() == 2 && events[1] == "one\ntwo");
}

static void TestApi(const std::string& data)
{
    std::vector<Entry> entries = ParseMessages(Json::Parse(ReadFile(data + "/messages2.json")));
    CHECK(entries.size() == 3);
    if (entries.size() == 3) {
        CHECK(entries[0].kind == Entry::User && entries[0].text == "run echo tool-ok");
        CHECK(entries[1].kind == Entry::Tool && entries[1].text == "bash: echo tool-ok");
        CHECK(entries[1].detail.find("tool-ok") != std::string::npos);
        CHECK(entries[2].kind == Entry::Assistant
            && entries[2].text.find("The command printed:") == 0);
    }
    std::vector<Session> sessions = ParseSessions(Json::Parse(ReadFile(data + "/sessions.json")));
    CHECK(!sessions.empty());
    CHECK(!sessions.empty() && sessions[0].id.compare(0, 4, "ses_") == 0
        && sessions[0].directory == "/home/user/proj" && sessions[0].updated > 0);

    // Every recorded event parses, and the ones PowerAgent acts on carry what it needs.
    std::ifstream in(data + "/events.txt");
    std::string line, deltas;
    int busy = 0, idle = 0, toolCalled = 0, toolInput = 0, toolEnded = 0, asked = 0, replied = 0,
        changed = 0;
    while (std::getline(in, line)) {
        Event e = ParseEvent(line.substr(6));
        CHECK(!e.type.empty());
        switch (e.kind) {
            case Event::Busy: busy++; break;
            case Event::Idle: idle++; CHECK(e.error.empty()); break;
            case Event::TextDelta: deltas += e.text; break;
            case Event::ToolCalled:
                toolCalled++;
                CHECK(e.id == "call_1" && e.text == "bash");
                break;
            case Event::ToolInput:
                toolInput++;
                CHECK(e.id == "call_1" && e.text.compare(0, 5, "echo ") == 0);
                break;
            case Event::ToolEnded: toolEnded++; CHECK(!e.detail.empty()); break;
            case Event::PermissionAsked:
                asked++;
                CHECK(e.permission.id.compare(0, 4, "per_") == 0);
                CHECK(e.permission.action == "shell" && e.permission.resources == "echo perm-ok");
                break;
            case Event::PermissionReplied: replied++; break;
            case Event::SessionsChanged: changed++; break;
            default: break;
        }
    }
    CHECK(busy == 3 && idle == 3);
    CHECK(toolCalled == 2 && toolInput == 2 && toolEnded == 2);
    CHECK(asked == 1 && replied == 1);
    CHECK(changed >= 2);
    CHECK(deltas.find("Fake model reply to: second turn") != std::string::npos);

    Event failed = ParseEvent("{\"type\":\"session.execution.failed\",\"data\":"
        "{\"sessionID\":\"s\",\"error\":{\"message\":\"no key\"}}}");
    CHECK(failed.kind == Event::Idle && failed.error == "no key");
    CHECK(ParseEvent("not json").kind == Event::Other);

    CHECK(UrlEncode("/a b/ä") == "%2Fa%20b%2F%C3%A4");
    CHECK(PromptBody("hi \"x\"") == "{\"text\":\"hi \\\"x\\\"\"}");
    CHECK(CreateSessionBody("/p") == "{\"location\":{\"directory\":\"/p\"}}");
}

static void TestServerHelpers()
{
    CHECK(FreePort() > 0);
    CHECK(RandomPassword().size() == 48);
    CHECK(RandomPassword() != RandomPassword());
    CHECK(!FindInPath("sh").empty());
    CHECK(FindInPath("no-such-command-poweragent").empty());
}

// Starts the real server, sends a prompt and reads the reply from the events.
static void TestLive(const std::string& data)
{
    ServerProcess server;
    std::string error;
    std::string log = data + "/../../obj/live-server.log";
    CHECK(server.Start("opencode", log, &error));
    if (!error.empty()) {
        fprintf(stderr, "live: %s\n", error.c_str());
        return;
    }
    HttpClient http("127.0.0.1", server.Port(), server.Password());
    HttpResponse r;
    for (int i = 0; i < 120 && r.status != 200; i++) {
        usleep(500000);
        r = http.Request("GET", "/api/location");
    }
    CHECK(r.status == 200);
    HttpClient wrong("127.0.0.1", server.Port(), "wrong");
    CHECK(wrong.Request("GET", "/api/location").status == 401);

    std::string replies;
    bool idle = false;
    std::thread events([&] {
        http.Stream("/api/event", [&](const std::string& d) {
            Event e = ParseEvent(d);
            if (e.kind == Event::TextEnded)
                replies += e.text;
            if (e.kind == Event::Idle)
                idle = true;
        });
    });
    char cwd[1024];
    CHECK(getcwd(cwd, sizeof(cwd)) != nullptr);
    r = http.Request("POST", "/api/session", CreateSessionBody(cwd));
    std::string sid = Json::Parse(r.body)["data"]["id"].Str();
    CHECK(r.status == 200 && !sid.empty());
    r = http.Request("POST", "/api/session/" + sid + "/prompt", PromptBody("hello live"));
    CHECK(r.status == 200);
    for (int i = 0; i < 120 && !idle; i++)
        usleep(250000);
    http.CancelStream();
    events.join();
    CHECK(replies.find("Fake model reply to: hello live") != std::string::npos);
    r = http.Request("GET", "/api/session/" + sid + "/message");
    std::vector<Entry> entries = ParseMessages(Json::Parse(r.body));
    CHECK(entries.size() == 2 && entries.back().kind == Entry::Assistant);
    server.Stop();
    CHECK(!server.Running());
    CHECK(http.Request("GET", "/api/location").status == 0);
}

int main(int argc, char** argv)
{
    std::string data = argc > 1 ? argv[1] : "tests/data";
    TestJson();
    TestHttpParts();
    TestApi(data);
    TestServerHelpers();
    if (argc > 2 && strcmp(argv[2], "--live") == 0)
        TestLive(data);
    printf("%d checks, %d failures\n", sChecks, sFailures);
    return sFailures == 0 ? 0 : 1;
}
