// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT

#include "Http.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>

#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace pc {

std::string Base64(const std::string& in)
{
    static const char kTable[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3) {
        unsigned n = (unsigned char)in[i] << 16 | (unsigned char)in[i + 1] << 8
            | (unsigned char)in[i + 2];
        out += kTable[n >> 18];
        out += kTable[(n >> 12) & 63];
        out += kTable[(n >> 6) & 63];
        out += kTable[n & 63];
    }
    if (i + 1 == in.size()) {
        unsigned n = (unsigned char)in[i] << 16;
        out += kTable[n >> 18];
        out += kTable[(n >> 12) & 63];
        out += "==";
    } else if (i + 2 == in.size()) {
        unsigned n = (unsigned char)in[i] << 16 | (unsigned char)in[i + 1] << 8;
        out += kTable[n >> 18];
        out += kTable[(n >> 12) & 63];
        out += kTable[(n >> 6) & 63];
        out += '=';
    }
    return out;
}

bool ChunkDecoder::Feed(const std::string& in, std::string& out)
{
    size_t i = 0;
    while (i < in.size() && fState != kDone) {
        if (fState == kData) {
            size_t n = std::min(fLeft, in.size() - i);
            out.append(in, i, n);
            i += n;
            fLeft -= n;
            if (fLeft == 0)
                fState = kDataEnd;
            continue;
        }
        char c = in[i++];
        if (c != '\n') {
            if (c != '\r')
                fLine += c;
            continue;
        }
        if (fState == kDataEnd) {
            // the CRLF after a chunk's data
            if (!fLine.empty())
                return false;
            fState = kSize;
            continue;
        }
        char* end;
        fLeft = strtoul(fLine.c_str(), &end, 16);
        if (end == fLine.c_str())
            return false;
        fLine.clear();
        fState = fLeft == 0 ? kDone : kData;
    }
    return true;
}

void SseParser::Feed(const std::string& in,
    const std::function<void(const std::string&)>& onEvent)
{
    for (char c : in) {
        if (c != '\n') {
            if (c != '\r')
                fLine += c;
            continue;
        }
        if (fLine.empty()) {
            if (fHasData)
                onEvent(fData);
            fData.clear();
            fHasData = false;
        } else if (fLine.compare(0, 5, "data:") == 0) {
            size_t start = fLine.size() > 5 && fLine[5] == ' ' ? 6 : 5;
            if (fHasData)
                fData += '\n';
            fData.append(fLine, start, std::string::npos);
            fHasData = true;
        }
        fLine.clear();
    }
}

HttpClient::HttpClient(const std::string& host, int port, const std::string& password)
    :
    fHost(host),
    fPort(port),
    fAuth(password.empty() ? "" : Base64("opencode:" + password)),
    fStreamFd(-1),
    fCancelled(false)
{
}

int HttpClient::Connect(std::string& error)
{
    struct addrinfo hints = {};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo* res = nullptr;
    std::string port = std::to_string(fPort);
    int rc = getaddrinfo(fHost.c_str(), port.c_str(), &hints, &res);
    if (rc != 0) {
        error = std::string("cannot resolve ") + fHost + ": " + gai_strerror(rc);
        return -1;
    }
    int fd = -1;
    for (struct addrinfo* ai = res; ai != nullptr; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0)
            continue;
        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0)
            break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    if (fd < 0)
        error = "cannot connect to " + fHost + ":" + port + ": " + strerror(errno);
    return fd;
}

std::string HttpClient::RequestHead(const std::string& method, const std::string& path,
    size_t bodyLength, bool events) const
{
    std::string head = method + " " + path + " HTTP/1.1\r\nHost: " + fHost + ":"
        + std::to_string(fPort) + "\r\nConnection: close\r\n";
    if (!fAuth.empty())
        head += "Authorization: Basic " + fAuth + "\r\n";
    head += events ? "Accept: text/event-stream\r\n" : "Accept: application/json\r\n";
    if (method != "GET")
        head += "Content-Type: application/json\r\nContent-Length: "
            + std::to_string(bodyLength) + "\r\n";
    return head + "\r\n";
}

namespace {

bool SendAll(int fd, const std::string& data)
{
    size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = send(fd, data.data() + sent, data.size() - sent, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        sent += n;
    }
    return true;
}

// Reads the status line and headers. Leaves any body bytes already read in `rest`.
bool ReadHead(int fd, int& status, bool& chunked, long& length, std::string& rest)
{
    std::string buf;
    char tmp[4096];
    size_t end;
    while ((end = buf.find("\r\n\r\n")) == std::string::npos) {
        ssize_t n = recv(fd, tmp, sizeof(tmp), 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0 || buf.size() > 65536)
            return false;
        buf.append(tmp, n);
    }
    rest = buf.substr(end + 4);
    buf.resize(end + 2);
    if (buf.compare(0, 5, "HTTP/") != 0)
        return false;
    size_t sp = buf.find(' ');
    status = sp == std::string::npos ? 0 : atoi(buf.c_str() + sp + 1);
    chunked = false;
    length = -1;
    size_t pos = buf.find("\r\n") + 2;
    while (pos < buf.size()) {
        size_t eol = buf.find("\r\n", pos);
        std::string line = buf.substr(pos, eol - pos);
        pos = eol + 2;
        size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        std::string name = line.substr(0, colon);
        for (char& c : name)
            c = tolower((unsigned char)c);
        std::string value = line.substr(colon + 1);
        while (!value.empty() && value[0] == ' ')
            value.erase(0, 1);
        if (name == "content-length")
            length = atol(value.c_str());
        else if (name == "transfer-encoding" && value.find("chunked") != std::string::npos)
            chunked = true;
    }
    return status > 0;
}

}  // namespace

HttpResponse HttpClient::Request(const std::string& method, const std::string& path,
    const std::string& body)
{
    HttpResponse res;
    int fd = Connect(res.error);
    if (fd < 0)
        return res;
    struct timeval tv = {120, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    int status;
    bool chunked;
    long length;
    std::string rest;
    if (!SendAll(fd, RequestHead(method, path, body.size(), false) + body)
        || !ReadHead(fd, status, chunked, length, rest)) {
        res.error = "no answer from the OpenCode server";
        close(fd);
        return res;
    }
    ChunkDecoder decoder;
    std::string data = rest;
    char tmp[16384];
    bool ok = true;
    for (;;) {
        if (chunked) {
            ok = decoder.Feed(data, res.body);
            data.clear();
            if (!ok || decoder.Done())
                break;
        } else {
            res.body += data;
            data.clear();
            if (length >= 0 && (long)res.body.size() >= length)
                break;
        }
        ssize_t n = recv(fd, tmp, sizeof(tmp), 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            ok = !chunked && length < 0;  // a body that ends with the connection
            break;
        }
        data.assign(tmp, n);
    }
    close(fd);
    if (!ok) {
        res.error = "the OpenCode server's answer was cut off";
        return res;
    }
    res.status = status;
    return res;
}

std::string HttpClient::Stream(const std::string& path,
    const std::function<void(const std::string&)>& onEvent)
{
    std::string error;
    fCancelled = false;
    int fd = Connect(error);
    if (fd < 0)
        return error;
    fStreamFd = fd;
    int status;
    bool chunked;
    long length;
    std::string rest;
    if (!SendAll(fd, RequestHead("GET", path, 0, true))
        || !ReadHead(fd, status, chunked, length, rest)) {
        error = fCancelled ? "" : "no answer from the OpenCode server";
    } else if (status != 200) {
        error = "the OpenCode server answered " + std::to_string(status);
    } else {
        ChunkDecoder decoder;
        SseParser sse;
        std::string data = rest;
        char tmp[16384];
        for (;;) {
            std::string plain;
            if (chunked) {
                if (!decoder.Feed(data, plain)) {
                    error = "bad chunk in the event stream";
                    break;
                }
            } else {
                plain = data;
            }
            sse.Feed(plain, onEvent);
            if (decoder.Done())
                break;
            ssize_t n = recv(fd, tmp, sizeof(tmp), 0);
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0) {
                if (n < 0 && !fCancelled)
                    error = std::string("event stream: ") + strerror(errno);
                break;
            }
            data.assign(tmp, n);
        }
    }
    fStreamFd = -1;
    close(fd);
    return fCancelled ? "" : error;
}

void HttpClient::CancelStream()
{
    fCancelled = true;
    int fd = fStreamFd;
    if (fd >= 0)
        shutdown(fd, SHUT_RDWR);
}

}  // namespace pc
