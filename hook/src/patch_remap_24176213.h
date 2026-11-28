#ifndef HOOK_PATCH_REMAP_24176213_H
#define HOOK_PATCH_REMAP_24176213_H

#include <cstdint>
#include <map>
#include <vector>

// Runtime patch addresses for Steam build 24176213, keyed by the 1.0.15.3 address used in dynamitePatches.cpp.
// Generated from work/patch_remap.tsv (tools/remap_patches.py): every entry was checked to have the
// expected bytes at the new address in the new exe. Entries with overrides use the new build's instruction
// encoding (the old addresses were inside code the protection had re-encoded). Patch::Apply re-checks bytes.

namespace Dynamite {
    struct PatchRemap {
        uintptr_t address;
        std::vector<signed short> expected; // empty = keep original
        std::vector<signed short> patch;    // empty = keep original
    };

    inline const std::map<uintptr_t, PatchRemap> patchRemap_24176213{
        {0x140ffa9ff, {0x140ffa25f, {}, {}}}, // verified (score 1.00)
        {0x141378209, {0x141376ff9, {}, {}}}, // verified (score 1.00)
        {0x149f57ac7, {0x141373827, {}, {}}}, // verified (score 0.83)
        {0x1417a200e, {0x1417a16be, {}, {}}}, // verified (score 1.00)
        {0x14133d9cb, {0x14133c9ab, {}, {}}}, // verified (score 1.00)
        {0x140ebcfc4, {0x140ebcd44, {}, {}}}, // verified (score 1.00)
        {0x140887905, {0x140888155, {}, {}}}, // verified (score 1.00)
        {0x1416026ce, {0x14160154e, {}, {}}}, // verified (score 1.00)
        {0x144e42a62, {0x140587ec3, {0x0f, 0x94, 0xc0}, {0x40, 0xb0, 0x01}}}, // SETZ AL is 0f 94 c0 here (old copy: 0f 94 d0)
        {0x144e42a8e, {0x140587eef, {0x32, 0xc0}, {0xb0, 0x01}}}, // XOR AL,AL is 32 c0 here (old copy: 30 c0)
        {0x144e46f45, {0x1405888c6, {0x32, 0xc0}, {0xb0, 0x01}}}, // XOR AL,AL is 32 c0 here (old copy: 30 c0)
        {0x14625fd1a, {0x1409c176a, {}, {}}}, // verified (score 0.98)
        {0x1459b60b5, {0x1407debf6, {0x48, 0x83, 0x79, 0x58, 0x00, 0x48, 0x8b, 0xd9, 0x75, 0x09}, {0xf2, 0x48, 0x90, 0x48, 0x90, 0x48, 0x8b, 0xd9, 0x48, 0x90}}}, // MOV RBX,RCX is 48 8b d9 here (old copy: 48 89 cb)
        {0x140da58e5, {0x140da5795, {}, {}}}, // verified (score 1.00)
        {0x146457b68, {0x140a1a759, {}, {}}}, // verified (score 0.98)
        {0x14163fcda, {0x14163ea0a, {}, {}}}, // verified (score 1.00)
        {0x1409cc6c0, {0x1409cd370, {}, {}}}, // verified (score 1.00)
        {0x149cfba54, {0x1412cc76e, {}, {}}}, // verified (score 0.91)
        {0x149f4f17b, {0x14136bd2b, {}, {}}}, // verified (score 0.93)
        {0x1409c9a13, {0x1409ca6b3, {}, {}}}, // verified (score 1.00)
        {0x149c1758d, {0x1412631c7, {}, {}}}, // verified (score 0.93)
        {0x14a62cf4e, {0x141714f2e, {}, {}}}, // verified (score 0.88)
        {0x1417cce2a, {0x1417cc24a, {}, {}}}, // verified (score 1.00)
        {0x1417ccd72, {0x1417cc192, {}, {}}}, // verified (score 1.00)
        {0x1417d54f7, {0x1417d4a17, {}, {}}}, // verified (score 1.00)
    };

    inline constexpr uintptr_t masterServerUrl_24176213 = 0x142218708;
}

#endif
