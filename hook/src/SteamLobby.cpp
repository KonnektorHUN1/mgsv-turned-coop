#include "SteamLobby.h"

#include "DynamiteHook.h"
#include "dynamite.h"
#include "spdlog/spdlog.h"
#include "windows.h"

#include <chrono>
#include <cstring>
#include <deque>
#include <string>

// Uses the flat C API of the game's own steam_api64.dll (an older Steamworks SDK: SteamFriends015,
// SteamMatchMaking009, SteamUser018). Nothing is linked: every function is looked up with GetProcAddress, and if
// anything is missing the feature stays off and the game runs as before.
//
// Callbacks are registered with SteamAPI_RegisterCallback. The DLL calls them through a C++ object with the
// MSVC vtable of CCallbackBase; MSVC puts the two overloads of Run in reverse order, so the table is
// { Run(param, ioFailure, apiCall), Run(param), GetCallbackSizeBytes }. The table is built by hand here
// because this DLL is compiled with GCC. The game calls SteamAPI_RunCallbacks on its main thread, the same
// thread that runs Lua, so the state below is only touched from that thread.

namespace Dynamite {
    namespace SteamLobby {
        namespace {
            using AccessorFn = void *(*)();
            using CreateLobbyFn = uint64_t (*)(void *, int, int);
            using JoinLobbyFn = uint64_t (*)(void *, uint64_t);
            using LeaveLobbyFn = void (*)(void *, uint64_t);
            using SetLobbyDataFn = bool (*)(void *, uint64_t, const char *, const char *);
            using GetLobbyDataFn = const char *(*)(void *, uint64_t, const char *);
            using GetLobbyOwnerFn = uint64_t (*)(void *, uint64_t);
            using InviteDialogFn = void (*)(void *, uint64_t);
            using GetSteamIDFn = uint64_t (*)(void *);
            using RegisterCallbackFn = void (*)(void *, int);

            constexpr int k_iLobbyCreated = 513;          // LobbyCreated_t
            constexpr int k_iLobbyEnter = 504;            // LobbyEnter_t
            constexpr int k_iLobbyChatUpdate = 506;       // LobbyChatUpdate_t
            constexpr int k_iGameLobbyJoinRequested = 333; // GameLobbyJoinRequested_t
            constexpr int k_ELobbyTypeFriendsOnly = 1;
            constexpr int k_EResultOK = 1;
            constexpr uint32_t k_EChatRoomEnterResponseSuccess = 1;
            constexpr uint32_t k_EChatMemberStateChangeEntered = 1;

            struct Api {
                bool resolved = false;
                void *matchmaking = nullptr;
                void *friends = nullptr;
                void *user = nullptr;
                CreateLobbyFn createLobby = nullptr;
                JoinLobbyFn joinLobby = nullptr;
                LeaveLobbyFn leaveLobby = nullptr;
                SetLobbyDataFn setLobbyData = nullptr;
                GetLobbyDataFn getLobbyData = nullptr;
                GetLobbyOwnerFn getLobbyOwner = nullptr;
                InviteDialogFn inviteDialog = nullptr;
                GetSteamIDFn getSteamID = nullptr;
                RegisterCallbackFn registerCallback = nullptr;
            } api;

            struct State {
                uint64_t me = 0;
                uint64_t lobby = 0;
                bool own = false;          // lobby is ours (we created it)
                bool creating = false;
                std::chrono::steady_clock::time_point creatingSince{};
                uint64_t pendingJoin = 0;  // invite accepted, not joined yet
                uint64_t inviter = 0;      // who invited us (fallback for the host id)
                uint64_t joining = 0;      // JoinLobby sent for this lobby
                uint64_t partner = 0;
                bool announcedReady = false;
                std::deque<int> events;
            } st;

            // ---- hand-made CCallbackBase compatible objects ----
            struct CallbackObj;
            using HandlerFn = void (*)(void *param);
            struct CallbackObj {
                void **vtbl;
                uint8_t flags; // set by steam_api (registered / game server)
                int32_t id;
                HandlerFn handler;
                int32_t size;
            };
            void RunWithResult(CallbackObj *self, void *param, bool /*ioFailure*/, uint64_t /*apiCall*/) { self->handler(param); }
            void Run(CallbackObj *self, void *param) { self->handler(param); }
            int GetSize(CallbackObj *self) { return self->size; }
            void *g_vtbl[3] = {(void *)&RunWithResult, (void *)&Run, (void *)&GetSize};

            bool ValidSteamID(uint64_t id) { return id >= 0x0110000100000000ULL && id <= 0x01100001FFFFFFFFULL; }

            void Push(int e) { st.events.push_back(e); }

            void BecomeClientOf(uint64_t host) {
                if (!ValidSteamID(host)) {
                    spdlog::warn("lobby: host id {} is not a valid Steam ID, keeping config", host);
                    return;
                }
                g_hook->cfg.Host = false;
                g_hook->cfg.HostSteamID = host;
                spdlog::info("lobby: role set to client, host Steam ID {}", host);
            }

            // LobbyCreated_t { EResult m_eResult; uint64 m_ulSteamIDLobby; }
            void OnLobbyCreated(void *param) {
                const auto result = *(int32_t *)param;
                const auto id = *(uint64_t *)((char *)param + 8);
                st.creating = false;
                if (result != k_EResultOK || id == 0) {
                    spdlog::warn("lobby: creating our lobby failed, result {}", result);
                    return;
                }
                if (st.joining != 0 || st.lobby != 0) {
                    // an invite was accepted in the meantime: don't keep this one
                    api.leaveLobby(api.matchmaking, id);
                    spdlog::info("lobby: created lobby {} not needed any more, left it", id);
                    return;
                }
                st.lobby = id;
                st.own = true;
                api.setLobbyData(api.matchmaking, id, "dyn", "1");
                api.setLobbyData(api.matchmaking, id, "dyn_mission", "0");
                spdlog::info("lobby: our friends-only lobby {} is open", id);
                if (!st.announcedReady) {
                    st.announcedReady = true;
                    Push(EventLobbyReady);
                }
            }

            // LobbyEnter_t { uint64 m_ulSteamIDLobby; uint32 m_rgfChatPermissions; bool m_bLocked; uint32 m_EChatRoomEnterResponse; }
            void OnLobbyEnter(void *param) {
                const auto id = *(uint64_t *)param;
                const auto response = *(uint32_t *)((char *)param + 16);
                if (st.joining == 0 || id != st.joining) {
                    return; // entering our own new lobby, handled by OnLobbyCreated
                }
                st.joining = 0;
                if (response != k_EChatRoomEnterResponseSuccess) {
                    spdlog::warn("lobby: joining lobby {} failed, response {}", id, response);
                    Push(EventJoinFailed);
                    return;
                }
                st.lobby = id;
                st.own = false;
                uint64_t host = api.getLobbyOwner(api.matchmaking, id);
                if (!ValidSteamID(host) || host == st.me) {
                    host = st.inviter;
                }
                st.partner = host;
                spdlog::info("lobby: joined lobby {} of host {}", id, host);
                BecomeClientOf(host);
                Push(EventJoinedHost);
            }

            // LobbyChatUpdate_t { uint64 lobby; uint64 userChanged; uint64 makingChange; uint32 stateChange; }
            void OnLobbyChatUpdate(void *param) {
                const auto id = *(uint64_t *)param;
                const auto changed = *(uint64_t *)((char *)param + 8);
                const auto state = *(uint32_t *)((char *)param + 24);
                if (id != st.lobby || changed == st.me) {
                    return;
                }
                if (state & k_EChatMemberStateChangeEntered) {
                    st.partner = changed;
                    spdlog::info("lobby: {} joined our lobby", changed);
                    if (st.own) {
                        g_hook->cfg.Host = true;
                        spdlog::info("lobby: role set to host");
                    }
                    Push(EventPartnerJoined);
                    return;
                }
                spdlog::info("lobby: {} left the lobby (state {})", changed, state);
                if (changed == st.partner) {
                    st.partner = 0;
                }
                Push(EventPartnerLeft);
                if (!st.own) {
                    // the host left: leave too, Update() opens our own lobby again so we can be invited anew
                    api.leaveLobby(api.matchmaking, st.lobby);
                    st.lobby = 0;
                }
            }

            // GameLobbyJoinRequested_t { CSteamID m_steamIDLobby; CSteamID m_steamIDFriend; }
            void OnJoinRequested(void *param) {
                const auto id = *(uint64_t *)param;
                const auto friendId = *(uint64_t *)((char *)param + 8);
                spdlog::info("lobby: invite accepted, lobby {} from {}", id, friendId);
                st.pendingJoin = id;
                st.inviter = friendId;
            }

            CallbackObj cbCreated{g_vtbl, 0, k_iLobbyCreated, &OnLobbyCreated, 16};
            CallbackObj cbEnter{g_vtbl, 0, k_iLobbyEnter, &OnLobbyEnter, 24};
            CallbackObj cbChat{g_vtbl, 0, k_iLobbyChatUpdate, &OnLobbyChatUpdate, 32};
            CallbackObj cbJoinReq{g_vtbl, 0, k_iGameLobbyJoinRequested, &OnJoinRequested, 16};

            template <typename T> bool Get(HMODULE m, const char *name, T &out) {
                out = (T)GetProcAddress(m, name);
                if (out == nullptr) {
                    spdlog::error("lobby: steam_api64.dll has no {}, Steam invites are off", name);
                    return false;
                }
                return true;
            }

            bool Resolve() {
                if (api.resolved) {
                    return true;
                }
                static bool failed = false;
                if (failed) {
                    return false;
                }
                const HMODULE m = GetModuleHandleW(L"steam_api64.dll");
                if (m == nullptr) {
                    return false; // not loaded yet, try again next frame
                }
                AccessorFn mm = nullptr, fr = nullptr, us = nullptr;
                bool ok = Get(m, "SteamMatchmaking", mm) && Get(m, "SteamFriends", fr) && Get(m, "SteamUser", us) &&
                          Get(m, "SteamAPI_ISteamMatchmaking_CreateLobby", api.createLobby) &&
                          Get(m, "SteamAPI_ISteamMatchmaking_JoinLobby", api.joinLobby) &&
                          Get(m, "SteamAPI_ISteamMatchmaking_LeaveLobby", api.leaveLobby) &&
                          Get(m, "SteamAPI_ISteamMatchmaking_SetLobbyData", api.setLobbyData) &&
                          Get(m, "SteamAPI_ISteamMatchmaking_GetLobbyData", api.getLobbyData) &&
                          Get(m, "SteamAPI_ISteamMatchmaking_GetLobbyOwner", api.getLobbyOwner) &&
                          Get(m, "SteamAPI_ISteamFriends_ActivateGameOverlayInviteDialog", api.inviteDialog) &&
                          Get(m, "SteamAPI_ISteamUser_GetSteamID", api.getSteamID) &&
                          Get(m, "SteamAPI_RegisterCallback", api.registerCallback);
                if (!ok) {
                    failed = true;
                    return false;
                }
                api.matchmaking = mm();
                api.friends = fr();
                api.user = us();
                if (api.matchmaking == nullptr || api.friends == nullptr || api.user == nullptr) {
                    return false; // Steam not initialised yet, try again next frame
                }
                st.me = api.getSteamID(api.user);
                api.registerCallback(&cbCreated, k_iLobbyCreated);
                api.registerCallback(&cbEnter, k_iLobbyEnter);
                api.registerCallback(&cbChat, k_iLobbyChatUpdate);
                api.registerCallback(&cbJoinReq, k_iGameLobbyJoinRequested);
                api.resolved = true;
                spdlog::info("lobby: Steam API ready, my Steam ID {}", st.me);
                return true;
            }
        } // namespace

        int Update() {
            if (!Resolve()) {
                return EventNone;
            }
            if (st.pendingJoin != 0 && st.joining == 0) {
                const auto target = st.pendingJoin;
                st.pendingJoin = 0;
                if (target == st.lobby) {
                    spdlog::info("lobby: already in lobby {}", target);
                } else {
                    if (st.lobby != 0) {
                        api.leaveLobby(api.matchmaking, st.lobby);
                        spdlog::info("lobby: left lobby {} to join {}", st.lobby, target);
                    }
                    st.lobby = 0;
                    st.own = false;
                    st.partner = 0;
                    st.joining = target;
                    api.joinLobby(api.matchmaking, target);
                    spdlog::info("lobby: joining lobby {}", target);
                }
            }
            const auto now = std::chrono::steady_clock::now();
            if (st.creating && now - st.creatingSince > std::chrono::seconds(20)) {
                st.creating = false; // no answer, try again
            }
            if (st.lobby == 0 && !st.creating && st.joining == 0 && st.pendingJoin == 0) {
                st.creating = true;
                st.creatingSince = now;
                api.createLobby(api.matchmaking, k_ELobbyTypeFriendsOnly, 2);
                spdlog::info("lobby: creating our friends-only lobby");
            }
            if (st.events.empty()) {
                return EventNone;
            }
            const int e = st.events.front();
            st.events.pop_front();
            return e;
        }

        bool OpenInviteDialog() {
            if (!api.resolved || st.lobby == 0) {
                return false;
            }
            // the key binding repeats about once a second while held: open the dialog only once per press
            static auto lastOpen = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (now - lastOpen < std::chrono::seconds(3)) {
                lastOpen = now;
                return true;
            }
            lastOpen = now;
            api.inviteDialog(api.friends, st.lobby);
            spdlog::info("lobby: opened the invite dialog for lobby {}", st.lobby);
            return true;
        }

        bool IsClient() { return api.resolved && st.lobby != 0 && !st.own; }

        void SetHostReadyMission(int missionCode) {
            if (!api.resolved || st.lobby == 0 || !st.own) {
                return;
            }
            const auto v = std::to_string(missionCode);
            api.setLobbyData(api.matchmaking, st.lobby, "dyn_mission", v.c_str());
            spdlog::info("lobby: host ready mission set to {}", missionCode);
        }

        int GetHostReadyMission() {
            if (!IsClient()) {
                return 0;
            }
            const char *v = api.getLobbyData(api.matchmaking, st.lobby, "dyn_mission");
            if (v == nullptr || *v == 0) {
                return 0;
            }
            return std::atoi(v);
        }

        uint64_t GetPartnerSteamID() { return st.partner; }

        void ParseCommandLine() {
            const std::wstring cmd = GetCommandLineW();
            const std::wstring key = L"+connect_lobby";
            const auto pos = cmd.find(key);
            if (pos == std::wstring::npos) {
                return;
            }
            const auto id = wcstoull(cmd.c_str() + pos + key.size(), nullptr, 10);
            if (id != 0) {
                st.pendingJoin = id;
                spdlog::info("lobby: started from an invite, will join lobby {}", id);
            }
        }

        std::string Status() {
            if (!api.resolved) {
                return "steam api not ready";
            }
            return "lobby " + std::to_string(st.lobby) + (st.own ? " (ours)" : " (host's)") + ", partner " +
                   std::to_string(st.partner);
        }
    } // namespace SteamLobby
} // namespace Dynamite
