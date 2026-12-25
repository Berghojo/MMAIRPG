#pragma once
#include <charconv>
#include <cstring>
#include <deque>
#include <memory_resource>
#include <string>
#include <string_view>
#include <vector>

namespace mm {

struct JsonMember;

template <typename T>
struct JsonSpan {
    const T* first = nullptr;
    size_t count = 0;
    const T* begin() const { return first; }
    const T* end() const { return first + count; }
    size_t size() const { return count; }
    bool empty() const { return count == 0; }
    const T& operator[](size_t i) const { return first[i]; }
};

struct JsonValue {
    enum Type : uint8_t { Null, Bool, Number, String, Array, Object };
    Type type = Null;
    bool b = false;
    double n = 0.0;
    std::string_view s;
    JsonSpan<JsonValue> arr;
    JsonSpan<JsonMember> obj;

    const JsonValue* get(std::string_view key) const;
};

struct JsonMember {
    std::string_view key;
    JsonValue value;
};

inline const JsonValue* JsonValue::get(std::string_view key) const {
    for (const JsonMember& member : obj)
        if (member.key == key) return &member.value;
    return nullptr;
}

/** Read-only JSON tree for large files: strings point into the text, all nodes live in one arena. */
class JsonDocument {
public:
    explicit JsonDocument(std::string text) : text_(std::move(text)), at_(text_.data()), end_(at_ + text_.size()) {}
    JsonDocument(const JsonDocument&) = delete;
    JsonDocument& operator=(const JsonDocument&) = delete;

    bool parse() { return value(root_); }
    const JsonValue& root() const { return root_; }

private:
    void skipSpace() {
        while (at_ < end_ && (*at_ == ' ' || (*at_ >= '\t' && *at_ <= '\r'))) ++at_;
    }
    bool consume(char c) {
        skipSpace();
        if (at_ >= end_ || *at_ != c) return false;
        ++at_;
        return true;
    }
    bool word(std::string_view expected) {
        if (std::string_view(at_, size_t(end_ - at_)).substr(0, expected.size()) != expected) return false;
        at_ += expected.size();
        return true;
    }
    bool escapedString(const char* first, std::string_view& out) {
        std::string& decoded = decoded_.emplace_back(first, at_);
        while (at_ < end_) {
            const char c = *at_++;
            if (c == '"') return out = decoded, true;
            if (c != '\\' || at_ >= end_) {
                decoded.push_back(c);
                continue;
            }
            const char e = *at_++;
            decoded.push_back(e == 'n' ? '\n' : e == 't' ? '\t' : e == 'r' ? '\r' : e);
        }
        return false;
    }
    bool string(std::string_view& out) {
        if (!consume('"')) return false;
        const char* first = at_;
        for (; at_ < end_ && *at_ != '\\'; ++at_)
            if (*at_ == '"') return out = {first, size_t(at_++ - first)}, true;
        return escapedString(first, out);
    }
    template <typename T>
    JsonSpan<T> settle(std::vector<T>& open, size_t from) {
        const size_t count = open.size() - from;
        T* kept = std::pmr::polymorphic_allocator<T>(&arena_).allocate(count);
        std::uninitialized_copy(open.begin() + std::ptrdiff_t(from), open.end(), kept);
        open.resize(from);
        return {kept, count};
    }
    bool object(JsonValue& out) {
        out.type = JsonValue::Object;
        if (consume('}')) return true;
        const size_t from = openMembers_.size();
        do {
            JsonMember member;
            if (!string(member.key) || !consume(':') || !value(member.value)) return false;
            openMembers_.push_back(member);
        } while (consume(','));
        if (!consume('}')) return false;
        out.obj = settle(openMembers_, from);
        return true;
    }
    bool array(JsonValue& out) {
        out.type = JsonValue::Array;
        if (consume(']')) return true;
        const size_t from = openValues_.size();
        do {
            JsonValue entry;
            if (!value(entry)) return false;
            openValues_.push_back(entry);
        } while (consume(','));
        if (!consume(']')) return false;
        out.arr = settle(openValues_, from);
        return true;
    }
    bool number(JsonValue& out) {
        const auto [next, error] = std::from_chars(at_, end_, out.n);
        if (error != std::errc{}) return false;
        at_ = next;
        out.type = JsonValue::Number;
        return true;
    }
    bool value(JsonValue& out) {
        skipSpace();
        if (at_ >= end_) return false;
        switch (*at_) {
            case '"': out.type = JsonValue::String; return string(out.s);
            case '{': ++at_; return object(out);
            case '[': ++at_; return array(out);
            case 't': out.type = JsonValue::Bool; out.b = true; return word("true");
            case 'f': out.type = JsonValue::Bool; return word("false");
            case 'n': return word("null");
            default: return number(out);
        }
    }

    std::string text_;
    const char* at_;
    const char* end_;
    JsonValue root_;
    std::pmr::monotonic_buffer_resource arena_;
    std::deque<std::string> decoded_;
    std::vector<JsonValue> openValues_;
    std::vector<JsonMember> openMembers_;
};

}
