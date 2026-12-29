#pragma once
#include <cmath>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/json.hpp"
#include "engine/core/vecmath.hpp"

namespace game {

template <typename Enum>
using NameTable = std::vector<std::pair<const char*, Enum>>;

template <typename Container>
int indexOfId(const Container& all, const std::string& id) {
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].id == id) return int(i);
    return -1;
}

class JsonReader {
public:
    JsonReader(const mm::JsonVal& value, std::string where, std::vector<std::string>& problems)
        : value_(value), where_(std::move(where)), problems_(problems) {}

    const mm::JsonVal& json() const { return value_; }
    bool has(const char* key) const { return value_.get(key) != nullptr; }
    void complain(const std::string& what) const { problems_.push_back(where_ + ": " + what); }

    std::string text(const char* key, bool required = false) const {
        const mm::JsonVal* v = value_.get(key);
        if (v && v->kind == mm::JsonVal::Str && !v->str.empty()) return v->str;
        if (required || (v && v->kind != mm::JsonVal::Str)) complain(std::string("'") + key + "' muss ein Text sein");
        return {};
    }
    void number(const char* key, float& out, float low, float high, bool required = false) const {
        const mm::JsonVal* v = value_.get(key);
        if (!v) {
            if (required) complain(std::string("'") + key + "' fehlt");
            return;
        }
        if (v->kind != mm::JsonVal::Num || v->num < double(low) || v->num > double(high)) {
            std::ostringstream message;
            message << "'" << key << "' muss eine Zahl von " << low << " bis " << high << " sein";
            complain(message.str());
            return;
        }
        out = v->asFloat();
    }
    void whole(const char* key, int& out, int low, int high, bool required = false) const {
        float value = float(out);
        number(key, value, float(low), float(high), required);
        out = int(std::lround(value));
    }
    void flag(const char* key, bool& out) const {
        if (const mm::JsonVal* v = value_.get(key)) out = v->asBool(out);
    }
    template <typename Range>
    void range(const char* key, Range& out, float high) const {
        const mm::JsonVal* v = value_.get(key);
        if (!v) return;
        const mm::JsonVal *a = v->at(0), *b = v->at(1);
        if (!a || !b || a->kind != mm::JsonVal::Num || b->kind != mm::JsonVal::Num || a->num < 0 || b->num < a->num || b->num > double(high)) {
            complain(std::string("'") + key + "' muss [min, max] sein");
            return;
        }
        out = {a->asFloat(), b->asFloat()};
    }
    void point(const char* key, mm::Vec2& out, bool required = false) const {
        const mm::JsonVal* v = value_.get(key);
        if (v && readPoint(*v, out)) return;
        if (v || required) complain(std::string("'") + key + "' muss [x, z] sein");
    }
    void colour(const char* key, mm::Vec3& out) const {
        const mm::JsonVal* v = value_.get(key);
        if (v && v->arr.size() == 3) out = {v->arr[0].asFloat(), v->arr[1].asFloat(), v->arr[2].asFloat()};
    }
    template <typename Enum>
    void choice(const char* key, Enum& out, const NameTable<Enum>& table, bool required = false) const {
        const std::string name = text(key, required);
        if (name.empty()) return;
        for (const auto& [known, value] : table)
            if (name == known) {
                out = value;
                return;
            }
        complain(std::string("'") + key + "': unbekannter Wert '" + name + "'");
    }
    std::vector<std::string> texts(const char* key) const {
        std::vector<std::string> out;
        const mm::JsonVal* v = value_.get(key);
        if (!v) return out;
        for (const mm::JsonVal& entry : v->arr) {
            if (entry.kind != mm::JsonVal::Str || entry.str.empty()) complain(std::string("'") + key + "' darf nur Texte enthalten");
            else out.push_back(entry.str);
        }
        return out;
    }
    std::vector<JsonReader> list(const char* key) const {
        std::vector<JsonReader> out;
        const mm::JsonVal* v = value_.get(key);
        if (!v) return out;
        for (size_t i = 0; i < v->arr.size(); ++i) {
            const mm::JsonVal* id = v->arr[i].get("id");
            const std::string name = id && !id->str.empty() ? id->str : std::to_string(i);
            out.emplace_back(v->arr[i], where_ + "/" + key + "/" + name, problems_);
        }
        return out;
    }
    JsonReader child(const char* key) const {
        static const mm::JsonVal NOTHING;
        const mm::JsonVal* v = value_.get(key);
        return JsonReader(v ? *v : NOTHING, where_ + "/" + key, problems_);
    }
    template <typename Container>
    int reference(const char* key, const Container& all, bool required = false) const {
        const std::string id = text(key, required);
        if (id.empty()) return -1;
        const int index = indexOfId(all, id);
        if (index < 0) complain(std::string("'") + key + "': '" + id + "' ist nicht definiert");
        return index;
    }

    static bool readPoint(const mm::JsonVal& v, mm::Vec2& out) {
        const mm::JsonVal *a = v.at(0), *b = v.at(1);
        if (!a || !b || a->kind != mm::JsonVal::Num || b->kind != mm::JsonVal::Num) return false;
        out = {a->asFloat(), b->asFloat()};
        return true;
    }

private:
    const mm::JsonVal& value_;
    std::string where_;
    std::vector<std::string>& problems_;
};

inline bool readJsonFile(const std::string& path, mm::JsonVal& root, std::vector<std::string>& problems) {
    std::ifstream file(path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), {});
    if (!text.empty() && mm::parseJson(text, root)) return true;
    problems.push_back(path + ": nicht lesbar");
    return false;
}

}
