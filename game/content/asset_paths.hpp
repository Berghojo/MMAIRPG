#pragma once
#include <cstdlib>
#include <filesystem>
#include <string>

namespace game {

inline std::string resolveAssetPath(const std::string& relative) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (const char* env = std::getenv("MM_ASSETS"); env && *env) {
        const fs::path p = fs::path(env) / relative;
        if (fs::is_regular_file(p, ec)) return p.string();
    }
    for (const fs::path& base : {fs::path("assets"), fs::path("..") / "assets"}) {
        const fs::path p = base / relative;
        if (fs::is_regular_file(p, ec)) return p.string();
    }
#ifdef MM_SOURCE_ASSET_DIR
    {
        const fs::path p = fs::path(MM_SOURCE_ASSET_DIR) / relative;
        if (fs::is_regular_file(p, ec)) return p.string();
    }
#endif
    return {};
}

inline std::string resolveAssetDir(const std::string& relative) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (const char* env = std::getenv("MM_ASSETS"); env && *env) {
        const fs::path p = fs::path(env) / relative;
        if (fs::is_directory(p, ec)) return p.string();
    }
    for (const fs::path& base : {fs::path("assets"), fs::path("..") / "assets"}) {
        const fs::path p = base / relative;
        if (fs::is_directory(p, ec)) return p.string();
    }
#ifdef MM_SOURCE_ASSET_DIR
    {
        const fs::path p = fs::path(MM_SOURCE_ASSET_DIR) / relative;
        if (fs::is_directory(p, ec)) return p.string();
    }
#endif
    return {};
}

}
