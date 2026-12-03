#ifndef HOOK_HELIACTION_H
#define HOOK_HELIACTION_H

#include <cstdint>

namespace Dynamite {
    // Research, one Pequod: the player's helicopter action. One object handles every player; each player index has
    // a 0x1d0-byte work slot with a small state machine (17 states: 1 = go to the heli, 2 = RideHelicopter,
    // 3 = ride / get off, 9 and 12 = hatch open, 13 = LandingFromHeli ...). For a remote player the game starts it
    // from a synced record (type 0xa, with the heli's game object id); that works for our partner, but state 1
    // only moves on for the local player, so the partner's puppet stays next to the heli. These hooks log every state change and let Lua request a state for a player index.
    namespace HeliAction {
        struct Info {
            uint8_t state;     // current state (slot +0x10)
            uint8_t requested; // requested next state (slot +0x11), 0 = none
            uint8_t counter;   // ride counter (slot +0x12)
            uint8_t seatReady; // state 1 got a seat from the heli (slot +0x13)
            bool hasSeat;      // seat object (slot +0x68) set
            uint16_t vehicle;  // heli game object id (slot +0x60)
            uint32_t flags;    // slot +0x1c8
        };

        void CreateHooks();
        bool HasObject();
        int LocalIndex(); // -1 if unknown
        bool GetInfo(uint32_t index, Info *out);
        bool Request(uint32_t index, uint8_t state, uint16_t vehicle);
        // experiment: drive this (remote) player's state 1 like the local player's, every update:
        // mode 0 off, 1 = seat (event 0) + the local update (event 5, picks the next state), 2 = seat + request state 3
        void SetAssist(int index, int mode);
    }
}

#endif
