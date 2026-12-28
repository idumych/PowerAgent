// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT
//
// A plain HTTP/1.1 client for OpenCode's local server: one connection per
// request, Basic auth, Content-Length or chunked bodies, and a streaming GET
// for server-sent events.

#ifndef POWERAGENT_HTTP_H
#define POWERAGENT_HTTP_H

#include <atomic>
#include <functional>
#include <string>

namespace pc {

struct HttpResponse {
    int status = 0;          // 0 when the request never got an answer
    std::string body;
    std::string error;       // why status is 0
};

std::string Base64(const std::string& in);

// Decodes a chunked body as it arrives.
class ChunkDecoder {
public:
    // Appends the decoded bytes of `in` to `out`; false on a malformed chunk.
    bool Feed(const std::string& in, std::string& out);
    bool Done() const { return fState == kDone; }

private:
    enum { kSize, kData, kDataEnd, kDone } fState = kSize;
    std::string fLine;
    size_t fLeft = 0;
};

// Splits a server-sent event stream into the payloads of its `data:` lines
// (one event per blank-line-terminated block, data lines joined by '\n').
class SseParser {
public:
    void Feed(const std::string& in, const std::function<void(const std::string&)>& onEvent);

private:
    std::string fLine;
    std::string fData;
    bool fHasData = false;
};

class HttpClient {
public:
    HttpClient(const std::string& host, int port, const std::string& password);

    HttpResponse Request(const std::string& method, const std::string& path,
        const std::string& body = "");

    // GETs `path` and calls onEvent for each event until the server closes the
    // stream or CancelStream() is called. Returns the error text, or "" if the
    // stream ended normally or was cancelled.
    std::string Stream(const std::string& path,
        const std::function<void(const std::string&)>& onEvent);
    void CancelStream();

private:
    int Connect(std::string& error);
    std::string RequestHead(const std::string& method, const std::string& path,
        size_t bodyLength, bool events) const;

    std::string fHost;
    int fPort;
    std::string fAuth;
    std::atomic<int> fStreamFd;
    std::atomic<bool> fCancelled;
};

}  // namespace pc

#endif  // POWERAGENT_HTTP_H
