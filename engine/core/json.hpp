#pragma once
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace mm {

struct JsonVal {
    enum Kind { Null, Bool, Num, Str, Arr, Obj };
    Kind kind = Null;
    double num = 0;
    std::string str;
    std::vector<JsonVal> arr;
    std::map<std::string, JsonVal> obj;

    const JsonVal* get(const std::string& k) const {
        if (kind != Obj) return nullptr;
        auto it = obj.find(k);
        return it == obj.end() ? nullptr : &it->second;
    }
    const JsonVal* at(size_t i) const { return (kind == Arr && i < arr.size()) ? &arr[i] : nullptr; }
    int asInt(int def = 0) const { return kind == Num ? int(std::lround(num)) : def; }
    float asFloat(float def = 0.0f) const { return kind == Num ? float(num) : def; }
    bool asBool(bool def = false) const { return kind == Bool ? (num != 0.0) : def; }
    std::string asStr() const { return kind == Str ? str : std::string(); }
};

struct JsonParser {
    const char* s;
    size_t n;
    size_t i = 0;

    void ws() {
        while (i < n && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    }
    bool eat(char c) {
        ws();
        if (i < n && s[i] == c) {
            ++i;
            return true;
        }
        return false;
    }
    bool parseStr(std::string& out) {
        if (!eat('"')) return false;
        out.clear();
        while (i < n) {
            const char c = s[i++];
            if (c == '"') return true;
            if (c == '\\' && i < n) {
                const char esc = s[i++];
                if (esc == 'n') out.push_back('\n');
                else if (esc == 'r') out.push_back('\r');
                else if (esc == 't') out.push_back('\t');
                else out.push_back(esc);
            } else {
                out.push_back(c);
            }
        }
        return false;
    }
    bool parseVal(JsonVal& out) {
        ws();
        if (i >= n) return false;
        const char ch = s[i];
        if (ch == '"') {
            out.kind = JsonVal::Str;
            return parseStr(out.str);
        }
        if (ch == '{') {
            out.kind = JsonVal::Obj;
            ++i;
            if (eat('}')) return true;
            while (true) {
                std::string key;
                if (!parseStr(key) || !eat(':')) return false;
                JsonVal val;
                if (!parseVal(val)) return false;
                out.obj.emplace(std::move(key), std::move(val));
                if (eat('}')) return true;
                if (!eat(',')) return false;
            }
        }
        if (ch == '[') {
            out.kind = JsonVal::Arr;
            ++i;
            if (eat(']')) return true;
            while (true) {
                JsonVal item;
                if (!parseVal(item)) return false;
                out.arr.push_back(std::move(item));
                if (eat(']')) return true;
                if (!eat(',')) return false;
            }
        }
        if (ch == 't' && i + 4 <= n && std::memcmp(s + i, "true", 4) == 0) {
            i += 4;
            out.kind = JsonVal::Bool;
            out.num = 1;
            return true;
        }
        if (ch == 'f' && i + 5 <= n && std::memcmp(s + i, "false", 5) == 0) {
            i += 5;
            out.kind = JsonVal::Bool;
            out.num = 0;
            return true;
        }
        if (ch == 'n' && i + 4 <= n && std::memcmp(s + i, "null", 4) == 0) {
            i += 4;
            out.kind = JsonVal::Null;
            return true;
        }
        if (ch == '-' || std::isdigit(static_cast<unsigned char>(ch))) {
            char* endPtr = nullptr;
            out.num = std::strtod(s + i, &endPtr);
            if (endPtr == s + i) return false;
            i = size_t(endPtr - s);
            out.kind = JsonVal::Num;
            return true;
        }
        return false;
    }
};

inline bool parseJson(const std::string& text, JsonVal& out) {
    JsonParser parser{text.c_str(), text.size(), 0};
    if (!parser.parseVal(out)) return false;
    parser.ws();
    return parser.i == parser.n;
}

}  // namespace mm
