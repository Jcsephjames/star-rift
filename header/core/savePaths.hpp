#pragma once
#include <cerrno>
#include <cstdio>
#include <string>
#include <sys/stat.h>

namespace savePaths {
#if defined(STAR_RIFT_VITA) || defined(__vita__)
// Keep the original Vita release's arcade profile across VPK upgrades.
inline constexpr const char* directory = "ux0:data/StarRift/";
inline constexpr const char* arcade = "ux0:data/StarRift/starrift_save.txt";
inline void prepare() {
    mkdir("ux0:data", 0777);
    mkdir("ux0:data/StarRift", 0777);
}

// Vita's newlib removes a rename destination before moving the source. Keep the
// last complete save until the replacement is in place, even across shutdowns.
inline bool recover(const char* path) {
    struct stat info{};
    if (stat(path, &info) == 0) return S_ISREG(info.st_mode);
    if (errno != ENOENT) return false;
    const auto backup = std::string(path) + ".bak";
    if (stat(backup.c_str(), &info) != 0) return errno == ENOENT;
    return S_ISREG(info.st_mode) && std::rename(backup.c_str(), path) == 0;
}
inline bool replace(const char* pending, const char* path) {
    if (!recover(path)) return false;
    const auto backup = std::string(path) + ".bak";
    const bool saved = std::rename(path, backup.c_str()) == 0;
    if (!saved && errno != ENOENT) return false;
    if (std::rename(pending, path) != 0) {
        if (saved) std::rename(backup.c_str(), path);
        return false;
    }
    if (saved) std::remove(backup.c_str());
    return true;
}
#else
#ifdef STAR_RIFT_KODI_BUILD
inline constexpr const char* directory = "/storage/star-rift/";
#else
inline constexpr const char* directory = "";
#endif
inline constexpr const char* arcade = "starrift_save.txt";
inline void prepare() {}
inline bool recover(const char*) { return true; }
inline bool replace(const char* pending, const char* path) {
    return std::rename(pending, path) == 0;
}
#endif

inline std::string slot(int index) {
    return std::string(directory) + "campaign_" + std::to_string(index + 1) + ".txt";
}
inline const std::string legacy = std::string(directory) + "relay_save.txt";
// Deleting slot one must not re-import the original campaign on the next load.
inline const std::string legacyDismissed = legacy + ".dismissed";
}
