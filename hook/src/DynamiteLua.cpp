#include "DynamiteLua.h"
#include "DynamiteHook.h"
#include "dynamite.h"
#include "lua/lauxlib.h"
#include "lua/lua.h"
#include "memtag.h"
#include "spdlog/spdlog.h"
#include "SteamLobby.h"
#include "HeliAction.h"

#include <chrono>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "windows.h"

namespace Dynamite {
    // TppMain.lua, called automatically on mission start
    int l_CreateHostSession(lua_State *L) {
        spdlog::info(__PRETTY_FUNCTION__);
        if (!g_hook->cfg.Host) {
            spdlog::info("{}, client, refusing to create host session", __PRETTY_FUNCTION__);

            return 0;
        }

        if (hookState.fobTargetCtor == nullptr) {
            spdlog::info("{}, fob target ctor is null", __PRETTY_FUNCTION__);

            return 0;
        }

        if (g_hook->dynamiteCore.GetHostSessionCreated()) {
            lua_getglobal(L, "TppUiCommand");
            lua_getfield(L, -1, "AnnounceLogViewLangId");
            const auto text = "dynamite_created_host_session\0";
            lua_pushstring(L, text);
            lua_pcall(L, 1, 0, 0);

            spdlog::info("{}, host session already created", __PRETTY_FUNCTION__);

            return 0;
        }

        auto res = CreateHostSession((FobTarget *)hookState.fobTargetCtor);
        spdlog::info("{}, host session res: {}", __PRETTY_FUNCTION__, res);

        g_hook->dynamiteCore.SetHostSessionCreated(res > 0);

        lua_getglobal(L, "TppUiCommand");
        lua_getfield(L, -1, "AnnounceLogViewLangId");
        const auto text = "dynamite_created_host_session\0";
        lua_pushstring(L, text);
        lua_pcall(L, 1, 0, 0);

        return 0;
    }

    // allow client to create session again
    // called manually
    int l_ResetClientSessionStateWithNotification(lua_State *L) {
        spdlog::info(__PRETTY_FUNCTION__);
        l_ResetClientSessionState(L);

        lua_getglobal(L, "TppUiCommand");
        lua_getfield(L, -1, "AnnounceLogViewLangId");
        const auto text = "dynamite_session_status_reset\0";
        lua_pushstring(L, text);
        lua_pcall(L, 1, 0, 0);

        return 0;
    }

    // allow client to create session again
    // called on mission end
    int l_ResetClientSessionState(lua_State *L) {
        spdlog::info(__PRETTY_FUNCTION__);

        g_hook->dynamiteCore.ResetState();
        g_hook->dynamiteSyncImpl.Stop();

        return 0;
    }

    // called manually by client
    int l_CreateClientSession(lua_State *L) {
        spdlog::info(__PRETTY_FUNCTION__);
        if (g_hook->cfg.Host) {
            const auto text = "dynamite_host_connect_attempt\0";
            spdlog::warn(text);
            lua_pushstring(L, text);
            TppUiUiCommandAnnounceLogViewLangId(L);

            return 1;
        }

        if (g_hook->dynamiteCore.GetSessionCreated()) {
            spdlog::info("{}, session already created", __PRETTY_FUNCTION__);

            return 0;
        }

        // fob target and session connect info can contain any data, preferably nulls
        // targetIPCString must be set to anything > 0, crash otherwise
        // 3 just works
        // real target ip is retrieved later by Steam

        // WARNING: TODO: these allocations will be made on current block
        // it works only because client clears that memory by disconnecting on mission end
        // see issue_7.md for details

        const auto ff = (FobTarget *)BlockHeapAlloc(sizeof(FobTarget), 8, MEMTAG_NULL);
        const auto connectInfo = (SessionConnectInfo *)BlockHeapAlloc(sizeof(SessionConnectInfo), 8, MEMTAG_NULL);
        // CreateClientSession refuses at once unless the first dword of the connect info is 0; the heap memory is
        // not cleared, so leftovers could make attempts fail at random. Clear both before filling them in.
        const uint32_t leftover = *(uint32_t *)connectInfo;
        std::memset(ff, 0, sizeof(FobTarget));
        std::memset(connectInfo, 0, sizeof(SessionConnectInfo));
        char test = 3;
        ff->sessionConnectInfo = connectInfo;
        ff->sessionConnectInfo->targetIPCString = &test;
        // research: the first check CreateClientSession makes; log what it says for this attempt
        int precheck = -1;
        if (const auto it = addressSet.find("CreateClientSessionCheck"); it != addressSet.end() && it->second != 0) {
            precheck = ((bool (*)(FobTarget *))it->second)(ff) ? 1 : 0;
        }
        spdlog::info("client session attempt: precheck {}, connect info first dword was {:#x} (now cleared)", precheck, leftover);
        const auto res = CreateClientSession(ff, connectInfo);
        spdlog::info("client session attempt: CreateClientSession returned {}", (int)res);
        BlockHeapFree(ff);
        BlockHeapFree(connectInfo);

        auto text = "dynamite_establishing_connection\0";
        spdlog::info(text);

        if (res == 1) {
            lua_pushstring(L, text);
            TppUiUiCommandAnnounceLogViewLangId(L);
            g_hook->dynamiteCore.SetSessionCreated(res);

            return 1;
        }

        text = "dynamite_connection_failed\0";
        spdlog::error(text);

        lua_pushstring(L, text);
        TppUiUiCommandAnnounceLogViewLangId(L);

        g_hook->dynamiteCore.SetSessionCreated(res);

        return 1;
    }

    // *_sequence.lua, called on mission start
    int l_StartNearestEnemyThread(lua_State *L) {
        spdlog::info(__PRETTY_FUNCTION__);
        g_hook->dynamiteCore.StartNearestEnemyThread();

        return 0;
    }

    // TppMain, TppMission, called on mission end
    int l_StopNearestEnemyThread(lua_State *L) {
        spdlog::info(__PRETTY_FUNCTION__);
        g_hook->dynamiteCore.StopNearestEnemyThread();

        return 0;
    }

    // not used in lua, but exposed just in case
    int l_IsNearestEnemyThreadRunning(lua_State *L) {
        lua_pushboolean(L, g_hook->dynamiteCore.IsNearestEnemyThreadRunning());

        return 1;
    }

    // not used in lua, but exposed just in case
    int l_GetOffensePlayerIndex(lua_State *L) {
        lua_pushinteger(L, g_hook->dynamiteCore.GetOffensePlayerID());

        return 1;
    }

    // not used in lua, but exposed just in case
    int l_GetDefensePlayerIndex(lua_State *L) {
        lua_pushinteger(L, g_hook->dynamiteCore.GetDefensePlayerID());

        return 1;
    }

    // not used in lua, but exposed just in case
    int l_GetSoldierLifeStatus(lua_State *L) {
        const int oid = luaL_checkinteger(L, 1);
        const auto res = g_hook->dynamiteCore.GetSoldierLifeStatus(oid);
        lua_pushinteger(L, res);

        return 1;
    }

    // called in TppMain to set IS_ONLINE flag
    int l_IsHost(lua_State *L) {
        lua_pushboolean(L, g_hook->cfg.Host);

        return 1;
    }

    int l_IsClient(lua_State *L) {
        lua_pushboolean(L, !g_hook->cfg.Host);

        return 1;
    }

    int l_AddFixedMarker(lua_State *L) {
        const auto x = luaL_checknumber(L, 1);
        const auto y = luaL_checknumber(L, 2);
        const auto z = luaL_checknumber(L, 3);
        auto vv = Vector3{
            .x = static_cast<float>(x),
            .y = static_cast<float>(y),
            .z = static_cast<float>(z),
        };

        Marker2SystemImplPlacedUserMarkerFixed(hookState.markerSystemImpl, &vv);

        return 0;
    }

    int l_AddObjectMarker(lua_State *L) {
        const auto x = luaL_checknumber(L, 1);
        const auto y = luaL_checknumber(L, 2);
        const auto z = luaL_checknumber(L, 3);
        const auto id = luaL_checknumber(L, 4);
        auto vv = Vector3{
            .x = static_cast<float>(x),
            .y = static_cast<float>(y),
            .z = static_cast<float>(z),
        };

        auto ok = Marker2SystemImplPlacedUserMarkerFollow(hookState.markerSystemImpl, &vv, id);
        return 0;
    }

    int l_RemoveMarker(lua_State *L) {
        const auto i = luaL_checkinteger(L, 1);
        Marker2SystemImplRemovedUserMarker(hookState.markerSystemImpl, i);

        return 0;
    }

    int l_RemoveAllUserMarkers(lua_State *L) {
        spdlog::info("{}, removing all user markers", __PRETTY_FUNCTION__);
        Marker2SystemImplRemovedAllUserMarker(hookState.markerSystemImpl);

        return 0;
    }

    int l_IgnoreMarkerRequests(lua_State *L) {
        spdlog::info("{}, ignoring marker requests", __PRETTY_FUNCTION__);
        hookState.ignoreMarkerRequests = true;

        return 0;
    }

    int l_AcceptMarkerRequests(lua_State *L) {
        spdlog::info("{}, accepting marker requests", __PRETTY_FUNCTION__);
        hookState.ignoreMarkerRequests = false;

        return 0;
    }

    int l_GetPlayerPosition(lua_State *L) {
        auto i = luaL_checkinteger(L, 1);
        auto res = g_hook->dynamiteCore.GetPlayerPosition(i);
        auto rr = Vector4{
            .x = res.x,
            .y = res.y,
            .z = res.z,
            .w = 0,
        };
        spdlog::info("{}, {}: {} {} {}", __PRETTY_FUNCTION__, i, res.x, res.y, res.z);
        FoxLuaPushVector3(L, &rr);

        return 1;
    }

    int l_WarpToPartner(lua_State *L) {
        spdlog::info("{}", __PRETTY_FUNCTION__);
        const auto count = g_hook->dynamiteCore.GetMemberCount();
        if (count < 2) {
            spdlog::info("{}, no player to warp to ({} players)", __PRETTY_FUNCTION__, count);

            lua_getglobal(L, "TppUiCommand");
            lua_getfield(L, -1, "AnnounceLogViewLangId");
            const auto text = "dynamite_warp_no_player\0";
            lua_pushstring(L, text);
            lua_pcall(L, 1, 0, 0);

            return 0;
        }

        uint16_t partnerID = 0;
        if (g_hook->cfg.Host) {
            partnerID = 1;
        }

        auto partnerPos = g_hook->dynamiteCore.GetPlayerPosition(partnerID);

        Quat rot = {
            .x = 0,
            .y = -0.1f,
            .z = 0,
            .w = 7.0f,
        };

        auto playerID = 1;
        if (g_hook->cfg.Host) {
            playerID = 0;
        }

        auto gameObject = FindGameObjectWithID(playerID);
        if (gameObject == nullptr) {
            spdlog::info("{}, cannot find game object to warp", __PRETTY_FUNCTION__);
            return 0;
        }

        gameObject = (char *)gameObject + 0x20;

        spdlog::info(
            "{}, player {} warping to partner {}, position {}, {}, {}", __PRETTY_FUNCTION__, playerID, partnerID, partnerPos.x, partnerPos.y, partnerPos.z);

        Player2GameObjectImplWarp(gameObject, playerID, &partnerPos, &rot, true);

        return 0;
    }

    int l_IsSynchronized(lua_State *L) {
        const auto res = g_hook->dynamiteSyncImpl.IsSynchronized();
        lua_pushboolean(L, res);
        return 1;
    }

    // --- co-op exfiltration (both players must be out before the mission ends) ---

    // number of players in the co-op session (1 when alone or not in a session)
    int l_GetMemberCount(lua_State *L) {
        lua_pushinteger(L, g_hook->dynamiteCore.GetMemberCount());
        return 1;
    }

    // tell the partner we exfiltrated (kind > 0) or went back into the hot zone (kind 0)
    int l_SendExfiltrated(lua_State *L) {
        const auto kind = static_cast<int32_t>(luaL_checkinteger(L, 1));
        spdlog::info("{}, kind {}", __PRETTY_FUNCTION__, kind);
        g_hook->dynamiteSyncImpl.SendPlayerExfiltrated(kind);
        return 0;
    }

    // partner's exfiltration state: 0 = not out yet, > 0 = out
    int l_GetPartnerExfilKind(lua_State *L) {
        lua_pushinteger(L, g_hook->dynamiteCore.GetPartnerExfilKind());
        return 1;
    }

    // forget the partner's exfiltration / objective state (new mission)
    int l_ResetExfilState(lua_State *L) {
        spdlog::info("{}", __PRETTY_FUNCTION__);
        g_hook->dynamiteCore.SetPartnerExfilKind(0);
        g_hook->dynamiteCore.SetPartnerCanClear(false);
        g_hook->dynamiteCore.SetPartnerHeliCall(0, 0);
        g_hook->dynamiteCore.SetPartnerBoarded(false);
        g_hook->dynamiteCore.SetPartnerHeliRoute(0, 0);
        return 0;
    }

    // shared support helicopter: tell the partner we called the heli (event 1, lz) or boarded it (event 2)
    int l_SendHeliEvent(lua_State *L) {
        const auto event = static_cast<int32_t>(luaL_checkinteger(L, 1));
        const auto lz = static_cast<uint32_t>(luaL_checknumber(L, 2));
        g_hook->dynamiteSyncImpl.SendHeliEvent(event, lz);
        return 0;
    }

    // partner's last heli call: returns sequence number (0 = none yet) and landing zone
    // seq, route of the host's last "warp to the start of this route" (shared Pequod flight)
    int l_GetPartnerHeliRoute(lua_State *L) {
        lua_pushnumber(L, g_hook->dynamiteCore.GetPartnerHeliRouteSeq());
        lua_pushnumber(L, g_hook->dynamiteCore.GetPartnerHeliRoute());
        return 2;
    }

    int l_GetPartnerHeliCall(lua_State *L) {
        lua_pushnumber(L, g_hook->dynamiteCore.GetPartnerHeliCallSeq());
        lua_pushnumber(L, g_hook->dynamiteCore.GetPartnerHeliCallLz());
        return 2;
    }

    // true once the partner boarded its heli (cleared at mission start)
    int l_GetPartnerBoarded(lua_State *L) {
        lua_pushboolean(L, g_hook->dynamiteCore.GetPartnerBoarded());
        return 1;
    }

    // Steam invites (SteamLobby): called every frame from TppMission.Update, also in the ACC.
    // Returns the next lobby event (SteamLobby::Event) for an on-screen message, 0 if none.
    int l_LobbyUpdate(lua_State *L) {
        lua_pushinteger(L, SteamLobby::Update());
        return 1;
    }

    // client: returns sessionCreated, sessionConnected (connected = "Co-op connection established")
    int l_GetSessionState(lua_State *L) {
        lua_pushboolean(L, g_hook->dynamiteCore.GetSessionCreated());
        lua_pushboolean(L, g_hook->dynamiteCore.GetSessionConnected());
        return 2;
    }

    // key binding: open the Steam overlay's invite dialog for our lobby
    int l_OpenInviteDialog(lua_State *L) {
        if (!SteamLobby::OpenInviteDialog()) {
            spdlog::warn("lobby: no lobby yet, cannot open the invite dialog");
        }
        return 0;
    }

    // true when we joined someone else's lobby through an invite (client role)
    int l_IsLobbyClient(lua_State *L) {
        lua_pushboolean(L, SteamLobby::IsClient());
        return 1;
    }

    // host: publish the mission it is ready in (0 = none)
    int l_SetLobbyReady(lua_State *L) {
        SteamLobby::SetHostReadyMission((int)luaL_checkinteger(L, 1));
        return 0;
    }

    // host: Dynamite.SetLobbyData(key, value), own lobby only
    int l_SetLobbyData(lua_State *L) {
        const char *key = luaL_checkstring(L, 1);
        const char *value = luaL_checkstring(L, 2);
        lua_pushboolean(L, SteamLobby::SetData(key, value));
        return 1;
    }

    // client: Dynamite.GetLobbyData(key) from the host's lobby ("" if not set)
    int l_GetLobbyData(lua_State *L) {
        const auto v = SteamLobby::GetData(luaL_checkstring(L, 1));
        lua_pushstring(L, v.c_str());
        return 1;
    }

    // Dynamite.SetLobbyMemberData(key, value): our own per-member lobby data
    int l_SetLobbyMemberData(lua_State *L) {
        lua_pushboolean(L, SteamLobby::SetMemberData(luaL_checkstring(L, 1), luaL_checkstring(L, 2)));
        return 1;
    }

    // Dynamite.GetPartnerMemberData(key): the other lobby member's per-member data ("" if none)
    int l_GetPartnerMemberData(lua_State *L) {
        const auto v = SteamLobby::GetPartnerMemberData(luaL_checkstring(L, 1));
        lua_pushstring(L, v.c_str());
        return 1;
    }

    // Dynamite.GetRealTime(): wall-clock seconds (steady clock). The game's own timers stand still while a
    // mission is loading, so waits during the loading screen use this one.
    int l_GetRealTime(lua_State *L) {
        const auto now = std::chrono::steady_clock::now().time_since_epoch();
        lua_pushnumber(L, std::chrono::duration<double>(now).count());
        return 1;
    }

    // --- research: what changes in a player object when its player boards / leaves a helicopter? ---
    // Read-only. Snapshots three memory regions of a game object (the object, *(obj+0x40), *(*(obj+0x40)+0x10), the
    // same chain the mod uses for soldiers) and logs the dwords that changed since the previous snapshot.
    namespace {
        bool Readable(const void *p, size_t n) {
            MEMORY_BASIC_INFORMATION mbi{};
            if (p == nullptr || VirtualQuery(p, &mbi, sizeof(mbi)) == 0) {
                return false;
            }
            if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
                return false;
            }
            const auto end = (const char *)mbi.BaseAddress + mbi.RegionSize;
            return (const char *)p + n <= end;
        }

        void *ReadPtr(const void *p, size_t offset) {
            const auto at = (const char *)p + offset;
            if (!Readable(at, sizeof(void *))) {
                return nullptr;
            }
            return *(void *const *)at;
        }

        std::map<std::string, std::vector<uint32_t>> g_snapshots;

        void DiffRegion(const std::string &key, const void *p, size_t size) {
            if (!Readable(p, size)) {
                spdlog::info("godiff {}: {} not readable", key, p);
                return;
            }
            std::vector<uint32_t> now(size / 4);
            std::memcpy(now.data(), p, size);
            auto &prev = g_snapshots[key];
            if (prev.size() != now.size()) {
                prev = now;
                spdlog::info("godiff {}: baseline at {}", key, p);
                return;
            }
            std::string out;
            int count = 0;
            for (size_t i = 0; i < now.size(); i++) {
                if (now[i] != prev[i]) {
                    if (count < 48) {
                        out += fmt::format(" +{:x}:{:x}>{:x}", i * 4, prev[i], now[i]);
                    }
                    count++;
                }
            }
            prev = now;
            if (count > 0) {
                spdlog::info("godiff {}: {} changed{}", key, count, out);
            }
        }
    } // namespace

    // Dynamite.DiffGameObject(gameObjectId, label)
    int l_DiffGameObject(lua_State *L) {
        const auto id = (uint16_t)luaL_checkinteger(L, 1);
        const std::string label = luaL_checkstring(L, 2);
        void *go = FindGameObjectWithID(id);
        if (go == nullptr) {
            spdlog::info("godiff {}: no object for id {}", label, id);
            return 0;
        }
        DiffRegion(label + ".obj", go, 0x200);
        void *sub = ReadPtr(go, 0x40);
        if (sub != nullptr) {
            DiffRegion(label + ".sub", sub, 0x200);
            void *impl = ReadPtr(sub, 0x10);
            if (impl != nullptr) {
                DiffRegion(label + ".impl", impl, 0x400);
            }
        }
        return 0;
    }

    // Dynamite.DiffPlayerInfo(index, label): the game's per-player info block (0xe0 bytes, the one
    // PlayerInfoService reads positions from); logs the dwords that changed since the last call for this label
    int l_DiffPlayerInfo(lua_State *L) {
        const auto index = (uint32_t)luaL_checkinteger(L, 1);
        const std::string label = luaL_checkstring(L, 2);
        const auto it = addressSet.find("PlayerInfoGetAtIndex");
        if (it == addressSet.end() || it->second == 0 || index >= 16) {
            return 0;
        }
        const auto info = ((void *(*)(uint32_t))it->second)(index);
        DiffRegion(label, info, 0xe0);
        return 0;
    }

    // --- research: one Pequod, write experiment. Per-player info table: 2 banks x 16 players x 0xe0 bytes.
    // Found 2026-12-03: +0xc4 bit 0x20 = "in helicopter", +0xb4 high word = vehicle game object id (0xffff none).
    namespace {
        constexpr size_t kPlayerInfoSize = 0xe0;
        constexpr size_t kPlayerInfoBank = 16 * kPlayerInfoSize;

        // the player's entry in the bank the game uses now, and in the other bank
        bool PlayerInfoEntries(uint32_t index, char **current, char **other) {
            const auto fn = addressSet.find("PlayerInfoGetAtIndex");
            const auto table = addressSet.find("PlayerInfoTable");
            if (fn == addressSet.end() || fn->second == 0 || table == addressSet.end() || table->second == 0 || index >= 16) {
                return false;
            }
            *current = (char *)((void *(*)(uint32_t))fn->second)(index);
            const auto base = (char *)table->second;
            const bool inBank1 = (size_t)(*current - base) >= kPlayerInfoBank;
            *other = inBank1 ? *current - kPlayerInfoBank : *current + kPlayerInfoBank;
            return Readable(*current, kPlayerInfoSize) && Readable(*other, kPlayerInfoSize);
        }
    } // namespace

    // Dynamite.GetPlayerInfoDword(index, offset) -> value (nil if not readable)
    int l_GetPlayerInfoDword(lua_State *L) {
        const auto index = (uint32_t)luaL_checkinteger(L, 1);
        const auto offset = (size_t)luaL_checkinteger(L, 2);
        char *cur = nullptr, *other = nullptr;
        if (offset + 4 > kPlayerInfoSize || !PlayerInfoEntries(index, &cur, &other)) {
            return 0;
        }
        lua_pushnumber(L, (double)*(uint32_t *)(cur + offset));
        return 1;
    }

    // Dynamite.SetPlayerInfoDword(index, offset, value): writes both banks (the game alternates between them)
    int l_SetPlayerInfoDword(lua_State *L) {
        const auto index = (uint32_t)luaL_checkinteger(L, 1);
        const auto offset = (size_t)luaL_checkinteger(L, 2);
        const auto value = (uint32_t)(uint64_t)luaL_checknumber(L, 3);
        char *cur = nullptr, *other = nullptr;
        if (offset + 4 > kPlayerInfoSize || !PlayerInfoEntries(index, &cur, &other)) {
            lua_pushboolean(L, false);
            return 1;
        }
        *(uint32_t *)(cur + offset) = value;
        *(uint32_t *)(other + offset) = value;
        lua_pushboolean(L, true);
        return 1;
    }

    // Dynamite.HeliActionInfo(index) -> state, requested, heli id, flags, local player index, seat ready, has seat
    // (nil if unknown)
    int l_HeliActionInfo(lua_State *L) {
        const auto index = (uint32_t)luaL_checkinteger(L, 1);
        HeliAction::Info info{};
        if (!HeliAction::GetInfo(index, &info)) {
            return 0;
        }
        lua_pushinteger(L, info.state);
        lua_pushinteger(L, info.requested);
        lua_pushinteger(L, info.vehicle);
        lua_pushnumber(L, (double)info.flags);
        lua_pushinteger(L, HeliAction::LocalIndex());
        lua_pushinteger(L, info.seatReady);
        lua_pushboolean(L, info.hasSeat);
        return 7;
    }

    // Dynamite.HeliActionRequest(index, state, heliId) -> ok
    int l_HeliActionRequest(lua_State *L) {
        const auto index = (uint32_t)luaL_checkinteger(L, 1);
        const auto state = (uint8_t)luaL_checkinteger(L, 2);
        const auto heli = (uint16_t)luaL_checkinteger(L, 3);
        lua_pushboolean(L, HeliAction::Request(index, state, heli));
        return 1;
    }

    // Dynamite.HeliActionSetAssist(index, mode): see HeliAction::SetAssist
    int l_HeliActionSetAssist(lua_State *L) {
        HeliAction::SetAssist((int)luaL_checkinteger(L, 1), (int)luaL_checkinteger(L, 2));
        return 0;
    }

    // Dynamite.HasLobbyPartner(): is someone else in our lobby (or are we in someone's)?
    int l_HasLobbyPartner(lua_State *L) {
        lua_pushboolean(L, SteamLobby::GetPartnerSteamID() != 0);
        return 1;
    }

    // client: the mission the host is ready in (0 = none)
    int l_GetHostReadyMission(lua_State *L) {
        lua_pushinteger(L, SteamLobby::GetHostReadyMission());
        return 1;
    }

    // tell the partner that our mission's objectives are done (mission can be cleared)
    int l_SendMissionCanClear(lua_State *L) {
        g_hook->dynamiteSyncImpl.SendMissionCanClear();
        return 0;
    }

    // true when the partner reported that its mission's objectives are done
    int l_GetPartnerCanClear(lua_State *L) {
        lua_pushboolean(L, g_hook->dynamiteCore.GetPartnerCanClear());
        return 1;
    }

    int l_RequestVar(lua_State *L) {
        size_t len;
        const auto name = luaL_checklstring(L, 2, &len);
        if (len < 1) {
            spdlog::error("{}, name is empty", __PRETTY_FUNCTION__);
            return 0;
        }

        const auto category = luaL_checklstring(L, 1, &len);
        if (len < 1) {
            spdlog::error("{}, category is empty", __PRETTY_FUNCTION__);
            return 0;
        }

        g_hook->dynamiteSyncImpl.RequestVar(category, name);
        return 0;
    }

    int l_Ping(lua_State *L) {
        g_hook->dynamiteSyncImpl.Ping();
        return 0;
    }

    int l_Log(lua_State *L) {
        size_t len;
        const auto str = luaL_checklstring(L, 1, &len);
        if (len < 1) {
            spdlog::error("{}, str is empty", __PRETTY_FUNCTION__);
            return 0;
        }

        spdlog::info("[lua] {}", str);

        return 0;
    }

    int l_Donated(lua_State *L) {
        lua_pushboolean(L, g_hook->cfg.donated);

        return 1;
    }

    int l_MissionComplete(lua_State *L) {
        g_hook->dynamiteCore.MissionComplete();

        return 0;
    }

    int l_GetMissionsCompleted(lua_State *L) {
        lua_pushinteger(L, g_hook->dynamiteCore.GetMissionsCompleted());

        return 1;
    }

    int l_GetActiveEquipmentID(lua_State *L) {
        g_hook->dynamiteCore.GetActiveEquipmentID(0);

        return 0;
    }

    int l_GetEquipIDInSlot(lua_State *L) {
        const int playerID = luaL_checkinteger(L, 1);
        const int slot = luaL_checkinteger(L, 2);
        const int index = luaL_checkinteger(L, 3);

        const auto res = g_hook->dynamiteCore.GetEquipIDInSlot(playerID, slot, index);

        spdlog::info("{}, playerID={}, slot={}, index={}, equipID={}", __PRETTY_FUNCTION__, playerID, slot, index, res);

        lua_pushinteger(L, res);

        return 1;
    }

    // int l_GetCamoRate(lua_State *L) {
    //     // wrong!
    //     // auto lvar8 = *(uint32_t *)((char *)camouflageControllerImpl + 0x38);
    //     // auto res = *(float *)lvar8;
    //     // lua_pushnumber(L, res);
    //     return 0;
    // }

    void CreateLibs(lua_State *L) {
        luaL_Reg libFuncs[] = {
            {"CreateHostSession", l_CreateHostSession},
            {"CreateClientSession", l_CreateClientSession},
            {"ResetClientSessionState", l_ResetClientSessionState},
            {"ResetClientSessionStateWithNotification", l_ResetClientSessionStateWithNotification},
            {"StartNearestEnemyThread", l_StartNearestEnemyThread},
            {"StopNearestEnemyThread", l_StopNearestEnemyThread},
            {"IsNearestEnemyThreadRunning", l_IsNearestEnemyThreadRunning},
            {"GetOffensePlayerIndex", l_GetOffensePlayerIndex},
            {"GetDefensePlayerIndex", l_GetDefensePlayerIndex},
            {"GetSoldierLifeStatus", l_GetSoldierLifeStatus},
            {"AddFixedMarker", l_AddFixedMarker},
            {"AddObjectMarker", l_AddObjectMarker},
            {"RemoveMarker", l_RemoveMarker},
            {"RemoveAllUserMarkers", l_RemoveAllUserMarkers},
            {"IgnoreMarkerRequests", l_IgnoreMarkerRequests},
            {"AcceptMarkerRequests", l_AcceptMarkerRequests},
            {"IsClient", l_IsClient},
            {"IsHost", l_IsHost},
            {"GetPlayerPosition", l_GetPlayerPosition},
            {"WarpToPartner", l_WarpToPartner},
            {"IsSynchronized", l_IsSynchronized},
            {"RequestVar", l_RequestVar},
            {"Ping", l_Ping},
            {"Log", l_Log},
            {"Donated", l_Donated},
            {"MissionComplete", l_MissionComplete},
            {"GetMissionsCompleted", l_GetMissionsCompleted},
            {"GetEquipment", l_GetActiveEquipmentID},
            {"GetEquipIDInSlot", l_GetEquipIDInSlot},
            {"GetMemberCount", l_GetMemberCount},
            {"SendExfiltrated", l_SendExfiltrated},
            {"GetPartnerExfilKind", l_GetPartnerExfilKind},
            {"ResetExfilState", l_ResetExfilState},
            {"SendMissionCanClear", l_SendMissionCanClear},
            {"GetPartnerCanClear", l_GetPartnerCanClear},
            {"SendHeliEvent", l_SendHeliEvent},
            {"GetPartnerHeliCall", l_GetPartnerHeliCall},
            {"GetPartnerHeliRoute", l_GetPartnerHeliRoute},
            {"GetPartnerBoarded", l_GetPartnerBoarded},
            {"LobbyUpdate", l_LobbyUpdate},
            {"GetSessionState", l_GetSessionState},
            {"SetLobbyData", l_SetLobbyData},
            {"GetLobbyData", l_GetLobbyData},
            {"SetLobbyMemberData", l_SetLobbyMemberData},
            {"GetPartnerMemberData", l_GetPartnerMemberData},
            {"HasLobbyPartner", l_HasLobbyPartner},
            {"GetRealTime", l_GetRealTime},
            {"HeliActionInfo", l_HeliActionInfo},
            {"HeliActionRequest", l_HeliActionRequest},
            {"HeliActionSetAssist", l_HeliActionSetAssist},
            {"DiffGameObject", l_DiffGameObject},
            {"DiffPlayerInfo", l_DiffPlayerInfo},
            {"GetPlayerInfoDword", l_GetPlayerInfoDword},
            {"SetPlayerInfoDword", l_SetPlayerInfoDword},
            {"OpenInviteDialog", l_OpenInviteDialog},
            {"IsLobbyClient", l_IsLobbyClient},
            {"SetLobbyReady", l_SetLobbyReady},
            {"GetHostReadyMission", l_GetHostReadyMission},
            {nullptr, nullptr},
        };
        luaI_openlib(L, "Dynamite", libFuncs, 0);
    }
}