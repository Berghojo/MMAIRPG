#pragma once
// Little binary (de)serialisation helpers shared by the asset loaders and the character model cache.
// Native byte order (every target is little-endian); readers never throw: a short read clears good().
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace mm {

/** Whole file as bytes, empty when it is missing or unreadable. */
inline std::vector<uint8_t> readFileBytes(const std::string& path) {
    std::vector<uint8_t> out;
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return out;
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (n > 0) {
        out.resize(size_t(n));
        if (std::fread(out.data(), 1, out.size(), f) != out.size()) out.clear();
    }
    std::fclose(f);
    return out;
}

class ByteReader {
public:
    explicit ByteReader(std::vector<uint8_t> d) : d_(std::move(d)) {}
    bool good() const { return good_; }
    size_t left() const { return d_.size() - p_; }
    template <class T>
    T get() {
        T v{};
        if (!take(sizeof(T))) return v;
        std::memcpy(&v, d_.data() + p_ - sizeof(T), sizeof(T));
        return v;
    }
    /** n raw bytes as a string. */
    std::string str(size_t n) {
        if (!take(n)) return {};
        return std::string(reinterpret_cast<const char*>(d_.data() + p_ - n), n);
    }
    /** String with a one-byte length prefix. */
    std::string str() { return str(get<uint8_t>()); }
    /** Consumes 4 bytes and compares them with `m` (e.g. "MMHB"). */
    bool magic(const char* m) { return take(4) && std::memcmp(d_.data() + p_ - 4, m, 4) == 0; }
    /** uint32 count + raw elements; fails (and clears good()) above `max` elements. */
    template <class T>
    bool array(std::vector<T>& v, uint32_t max) {
        const uint32_t n = get<uint32_t>();
        if (!good_ || n > max || !take(size_t(n) * sizeof(T))) return good_ = false;
        v.resize(n);
        if (n) std::memcpy(v.data(), d_.data() + p_ - size_t(n) * sizeof(T), size_t(n) * sizeof(T));
        return true;
    }

private:
    bool take(size_t n) {
        if (!good_ || n > d_.size() - p_) return good_ = false;
        p_ += n;
        return true;
    }
    std::vector<uint8_t> d_;
    size_t p_ = 0;
    bool good_ = true;
};

struct ByteWriter {
    std::vector<uint8_t> b;
    template <class T>
    void put(const T& v) {
        const auto* p = reinterpret_cast<const uint8_t*>(&v);
        b.insert(b.end(), p, p + sizeof(T));
    }
    void bytes(const void* p, size_t n) { b.insert(b.end(), static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + n); }
    template <class T>
    void array(const std::vector<T>& v) {
        put(uint32_t(v.size()));
        bytes(v.data(), v.size() * sizeof(T));
    }
};

}  // namespace mm
