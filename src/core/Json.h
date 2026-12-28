// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT
//
// A small JSON value: enough to read and write OpenCode's API.

#ifndef POWERAGENT_JSON_H
#define POWERAGENT_JSON_H

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace pc {

class Json {
public:
    enum Type { Null, Bool, Number, String, Array, Object };

    Json() : fType(Null), fBool(false), fNumber(0) {}
    Json(bool b) : fType(Bool), fBool(b), fNumber(0) {}
    Json(double n) : fType(Number), fBool(false), fNumber(n) {}
    Json(int n) : fType(Number), fBool(false), fNumber(n) {}
    Json(const char* s) : fType(String), fBool(false), fNumber(0), fString(s) {}
    Json(const std::string& s) : fType(String), fBool(false), fNumber(0), fString(s) {}

    static Json MakeArray();
    static Json MakeObject();

    // Parses text; on a syntax error returns Null and sets *ok to false.
    static Json Parse(const std::string& text, bool* ok = nullptr);
    std::string Dump() const;

    Type GetType() const { return fType; }
    bool IsNull() const { return fType == Null; }
    bool IsObject() const { return fType == Object; }
    bool IsArray() const { return fType == Array; }
    bool IsString() const { return fType == String; }

    // Lenient accessors: a missing key or wrong type gives the default.
    const Json& operator[](const std::string& key) const;
    const Json& operator[](size_t index) const;
    size_t Size() const;
    std::string Str(const std::string& def = "") const;
    double Num(double def = 0) const;
    bool Truthy() const;
    const std::vector<Json>& Items() const { return fArray; }
    const std::map<std::string, Json>& Members() const { return fObject; }

    // Building
    Json& Set(const std::string& key, const Json& value);
    Json& Push(const Json& value);

private:
    Type fType;
    bool fBool;
    double fNumber;
    std::string fString;
    std::vector<Json> fArray;
    std::map<std::string, Json> fObject;
};

}  // namespace pc

#endif  // POWERAGENT_JSON_H
