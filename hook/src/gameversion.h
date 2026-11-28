#ifndef HOOK_GAMEVERSION_H
#define HOOK_GAMEVERSION_H

// Which mgsvtpp.exe build is running. Detected from the PE header's link timestamp, which is cheap to read
// from memory at startup and differs between builds. The SHA-256 of each exe is noted for reference.

#include "windows.h"
#include <cstdint>

namespace Dynamite {
    enum class GameVersion {
        Unknown,
        // Steam build 6239679, "1.0.15.3", md5 7cc5f282b068f741adda2bb1076fb721 (what dynamite was written for)
        V1_0_15_3,
        // Steam build 24176213 (2026-06-09 update onward),
        // sha256 085c2f82d1c963c40b3d2d55786661dfee2b18cbbf388a710c00fa76c5e9bb45
        Steam24176213,
    };

    inline constexpr uint32_t TimeStamp_1_0_15_3 = 1613108497;
    inline constexpr uint32_t TimeStamp_24176213 = 1783412888;

    inline uint32_t ReadPeTimeStamp(HMODULE module) {
        auto base = reinterpret_cast<const uint8_t *>(module);
        auto dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
        auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64 *>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;
        return nt->FileHeader.TimeDateStamp;
    }

    inline GameVersion DetectGameVersion(HMODULE module) {
        switch (ReadPeTimeStamp(module)) {
        case TimeStamp_1_0_15_3: return GameVersion::V1_0_15_3;
        case TimeStamp_24176213: return GameVersion::Steam24176213;
        default: return GameVersion::Unknown;
        }
    }

    inline const char *GameVersionName(GameVersion v) {
        switch (v) {
        case GameVersion::V1_0_15_3: return "1.0.15.3 (Steam build 6239679)";
        case GameVersion::Steam24176213: return "Steam build 24176213";
        default: return "unknown";
        }
    }

    inline GameVersion gameVersion = GameVersion::Unknown;
}

#endif // HOOK_GAMEVERSION_H
