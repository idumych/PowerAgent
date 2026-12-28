// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT

#include "Json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace pc {

namespace {

const Json kNull;

struct Parser {
    const std::string& s;
    size_t i;
    bool ok;

    explicit Parser(const std::string& text) : s(text), i(0), ok(true) {}

    void Ws()
    {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r'))
            i++;
    }

    bool Lit(const char* word)
    {
        size_t n = 0;
        while (word[n] != 0)
            n++;
        if (s.compare(i, n, word) != 0)
            return false;
        i += n;
        return true;
    }

    static void Utf8(std::string& out, unsigned long cp)
    {
        if (cp < 0x80) {
            out += char(cp);
        } else if (cp < 0x800) {
            out += char(0xc0 | (cp >> 6));
            out += char(0x80 | (cp & 0x3f));
        } else if (cp < 0x10000) {
            out += char(0xe0 | (cp >> 12));
            out += char(0x80 | ((cp >> 6) & 0x3f));
            out += char(0x80 | (cp & 0x3f));
        } else {
            out += char(0xf0 | (cp >> 18));
            out += char(0x80 | ((cp >> 12) & 0x3f));
            out += char(0x80 | ((cp >> 6) & 0x3f));
            out += char(0x80 | (cp & 0x3f));
        }
    }

    bool Hex4(unsigned long* out)
    {
        if (i + 4 > s.size())
            return false;
        char buf[5] = {s[i], s[i + 1], s[i + 2], s[i + 3], 0};
        char* end;
        *out = strtoul(buf, &end, 16);
        if (end != buf + 4)
            return false;
        i += 4;
        return true;
    }

    bool Str(std::string& out)
    {
        if (s[i] != '"')
            return false;
        i++;
        while (i < s.size() && s[i] != '"') {
            char c = s[i++];
            if (c != '\\') {
                out += c;
                continue;
            }
            if (i >= s.size())
                return false;
            char e = s[i++];
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    unsigned long cp;
                    if (!Hex4(&cp))
                        return false;
                    if (cp >= 0xd800 && cp < 0xdc00 && s.compare(i, 2, "\\u") == 0) {
                        size_t save = i;
                        i += 2;
                        unsigned long lo;
                        if (Hex4(&lo) && lo >= 0xdc00 && lo < 0xe000)
                            cp = 0x10000 + ((cp - 0xd800) << 10) + (lo - 0xdc00);
                        else
                            i = save;
                    }
                    Utf8(out, cp);
                    break;
                }
                default: return false;
            }
        }
        if (i >= s.size())
            return false;
        i++;
        return true;
    }

    Json Value(int depth)
    {
        Ws();
        if (i >= s.size() || depth > 200) {
            ok = false;
            return Json();
        }
        char c = s[i];
        if (c == '{') {
            i++;
            Json obj = Json::MakeObject();
            Ws();
            if (i < s.size() && s[i] == '}') {
                i++;
                return obj;
            }
            while (ok) {
                Ws();
                std::string key;
                if (i >= s.size() || !Str(key)) {
                    ok = false;
                    break;
                }
                Ws();
                if (i >= s.size() || s[i] != ':') {
                    ok = false;
                    break;
                }
                i++;
                obj.Set(key, Value(depth + 1));
                Ws();
                if (i < s.size() && s[i] == ',') {
                    i++;
                    continue;
                }
                if (i < s.size() && s[i] == '}') {
                    i++;
                    return obj;
                }
                ok = false;
            }
            return Json();
        }
        if (c == '[') {
            i++;
            Json arr = Json::MakeArray();
            Ws();
            if (i < s.size() && s[i] == ']') {
                i++;
                return arr;
            }
            while (ok) {
                arr.Push(Value(depth + 1));
                Ws();
                if (i < s.size() && s[i] == ',') {
                    i++;
                    continue;
                }
                if (i < s.size() && s[i] == ']') {
                    i++;
                    return arr;
                }
                ok = false;
            }
            return Json();
        }
        if (c == '"') {
            std::string str;
            if (!Str(str)) {
                ok = false;
                return Json();
            }
            return Json(str);
        }
        if (Lit("true"))
            return Json(true);
        if (Lit("false"))
            return Json(false);
        if (Lit("null"))
            return Json();
        const char* start = s.c_str() + i;
        char* end;
        double n = strtod(start, &end);
        if (end == start) {
            ok = false;
            return Json();
        }
        i += end - start;
        return Json(n);
    }
};

void Escape(std::string& out, const std::string& str)
{
    out += '"';
    for (unsigned char c : str) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += char(c);
                }
        }
    }
    out += '"';
}

void DumpTo(std::string& out, const Json& v)
{
    switch (v.GetType()) {
        case Json::Null: out += "null"; break;
        case Json::Bool: out += v.Truthy() ? "true" : "false"; break;
        case Json::Number: {
            char buf[32];
            double n = v.Num();
            if (std::floor(n) == n && std::fabs(n) < 9007199254740992.0)
                snprintf(buf, sizeof(buf), "%lld", (long long)n);
            else
                snprintf(buf, sizeof(buf), "%.17g", n);
            out += buf;
            break;
        }
        case Json::String: Escape(out, v.Str()); break;
        case Json::Array: {
            out += '[';
            bool first = true;
            for (const Json& item : v.Items()) {
                if (!first)
                    out += ',';
                first = false;
                DumpTo(out, item);
            }
            out += ']';
            break;
        }
        case Json::Object: {
            out += '{';
            bool first = true;
            for (const auto& kv : v.Members()) {
                if (!first)
                    out += ',';
                first = false;
                Escape(out, kv.first);
                out += ':';
                DumpTo(out, kv.second);
            }
            out += '}';
            break;
        }
    }
}

}  // namespace

Json Json::MakeArray()
{
    Json j;
    j.fType = Array;
    return j;
}

Json Json::MakeObject()
{
    Json j;
    j.fType = Object;
    return j;
}

Json Json::Parse(const std::string& text, bool* ok)
{
    Parser p(text);
    Json v = p.Value(0);
    p.Ws();
    if (p.i != text.size())
        p.ok = false;
    if (ok != nullptr)
        *ok = p.ok;
    return p.ok ? v : Json();
}

std::string Json::Dump() const
{
    std::string out;
    DumpTo(out, *this);
    return out;
}

const Json& Json::operator[](const std::string& key) const
{
    if (fType != Object)
        return kNull;
    auto it = fObject.find(key);
    return it == fObject.end() ? kNull : it->second;
}

const Json& Json::operator[](size_t index) const
{
    if (fType != Array || index >= fArray.size())
        return kNull;
    return fArray[index];
}

size_t Json::Size() const
{
    return fType == Array ? fArray.size() : fType == Object ? fObject.size() : 0;
}

std::string Json::Str(const std::string& def) const
{
    return fType == String ? fString : def;
}

double Json::Num(double def) const
{
    return fType == Number ? fNumber : def;
}

bool Json::Truthy() const
{
    return fType == Bool ? fBool : fType != Null;
}

Json& Json::Set(const std::string& key, const Json& value)
{
    fType = Object;
    fObject[key] = value;
    return *this;
}

Json& Json::Push(const Json& value)
{
    fType = Array;
    fArray.push_back(value);
    return *this;
}

}  // namespace pc
