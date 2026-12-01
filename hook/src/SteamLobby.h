#ifndef HOOK_STEAMLOBBY_H
#define HOOK_STEAMLOBBY_H

#include <atomic>
#include <cstdint>
#include <string>

namespace Dynamite {
    // Steam invite support through a Steam lobby (Steamworks matchmaking), using the steam_api64.dll the game
    // already loads. Every player opens a friends-only lobby; inviting a friend (Steam overlay, or the invite
    // dialog) and accepting it puts both in the host's lobby. The lobby decides the roles and the host's Steam ID,
    // and it is also a small channel before any game session exists: the host writes the mission it is ready in,
    // so the client can connect by itself.
    namespace SteamLobby {
        // events returned by Update(), for on-screen messages from Lua
        enum Event : int {
            EventNone = 0,
            EventLobbyReady = 1,     // our own lobby is open, we can invite
            EventJoinedHost = 2,     // we joined someone else's lobby: we are the client now
            EventPartnerJoined = 3,  // someone joined our lobby: we are the host now
            EventPartnerLeft = 4,    // the other member left
            EventJoinFailed = 5,     // joining an invited lobby failed
            EventInviteSent = 6,     // game invite sent to the last partner
            EventPickFriend = 7,     // no remembered partner: Steam friends list opened
        };

        // Called every frame from Lua (also in the ACC). Resolves the Steam API on first use, creates our lobby,
        // processes invites, and returns at most one pending Event.
        int Update();
        // invite key: sends a Steam game invite to the last partner, or opens the friends list
        bool OpenInviteDialog();
        // true when we are in someone else's lobby (client role from an invite)
        bool IsClient();
        // host: publish the mission code we are ready in (0 = not ready). Client: read it.
        void SetHostReadyMission(int missionCode);
        int GetHostReadyMission();
        // free-form lobby data: the host writes (own lobby only), the client reads (the host's lobby)
        bool SetData(const std::string &key, const std::string &value);
        std::string GetData(const std::string &key);
        // per-member lobby data: each member writes its own, reads the other member's ("" if none)
        bool SetMemberData(const std::string &key, const std::string &value);
        std::string GetPartnerMemberData(const std::string &key);
        // Steam ID of the other lobby member (0 if none)
        uint64_t GetPartnerSteamID();
        // remembers a "+connect_lobby <id>" from the command line (Steam starts the game that way when an
        // invite is accepted while the game is closed)
        void ParseCommandLine();
        std::string Status();
    } // namespace SteamLobby
} // namespace Dynamite

#endif // HOOK_STEAMLOBBY_H
