#include "HeliAction.h"
#include "HookMacros.h"

#include <atomic>
#include <spdlog/spdlog.h>
#include "windows.h"

// Research, one Pequod. Found in mgsvtpp.exe 24176213 (2026-12-03):
// - the action object: +0x8 owner (owner +0x138 = player context: +0x204 flags, +0x218 local player index,
//   +0x60 per-player record source), +0x38 index info (+0x24 first player index), +0x78 the work slots (0x1d0 each)
// - 0x14121d740 SetState(slot, object, index, state): old state's handler gets event 3, the new one event 2
// - 0x14121ea30 CheckRide(object, index): the idle check. Local player: from the game's own heli logic. Remote
//   player in a network game: record = context+0x60 ->vfunc 0x38(index); type 0xa means "rides heli": the slot
//   gets the record's counter (+0x11) and heli id (+0x12) and requests state 1.
namespace Dynamite {
    namespace HeliAction {
        namespace {
            constexpr size_t kSlotSize = 0x1d0;
            constexpr uint32_t kMaxIndex = 16;

            using SetStateFunc = uint64_t(char *slot, char *object, uint32_t index, uint32_t state);
            using CheckRideFunc = uint64_t(char *object, uint32_t index);
            using RecordFunc = char *(void *source, uint32_t index);
            using UpdateFunc = uint64_t(char *object, uint32_t index);
            using StateFunc = uint64_t(char *object, uint32_t index, uint32_t event, uint32_t param);

            UpdateFunc *UpdateOrig = nullptr;
            std::atomic<int> g_assistIndex{-1};
            std::atomic<int> g_assistMode{0};
            uint32_t g_assistSeatTries = 0;
            uint8_t g_assistLastState = 0xff;

            SetStateFunc *SetStateOrig = nullptr;
            CheckRideFunc *CheckRideOrig = nullptr;

            std::atomic<char *> g_object{nullptr};
            // there is more than one action object (each owns a range of player indices); remember which one
            // handles each index, reading another object's slots gives garbage
            std::atomic<char *> g_objectFor[kMaxIndex];

            void Remember(char *object, uint32_t index) {
                g_object = object;
                if (index < kMaxIndex && g_objectFor[index].exchange(object) != object) {
                    spdlog::info("heliaction: player {} handled by object {}", index, (void *)object);
                }
            }

            char *ObjectFor(uint32_t index) {
                return index < kMaxIndex ? g_objectFor[index].load() : nullptr;
            }
            uint32_t g_blockedLogCount = 0;
            uint8_t g_lastCheck[kMaxIndex];
            uint8_t g_lastRequested[kMaxIndex];
            int g_lastRecordType[kMaxIndex];
            uint32_t g_lastContextFlags = 0xffffffff;

            bool Readable(const void *p, size_t n) {
                MEMORY_BASIC_INFORMATION mbi{};
                if (p == nullptr || VirtualQuery(p, &mbi, sizeof(mbi)) == 0) {
                    return false;
                }
                if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
                    return false;
                }
                return (const char *)p + n <= (const char *)mbi.BaseAddress + mbi.RegionSize;
            }

            template <typename T> bool Read(const char *p, size_t offset, T *out) {
                if (!Readable(p + offset, sizeof(T))) {
                    return false;
                }
                *out = *(const T *)(p + offset);
                return true;
            }

            char *Context(char *object) {
                char *owner = nullptr, *context = nullptr;
                if (!Read(object, 0x8, &owner) || owner == nullptr || !Read(owner, 0x138, &context)) {
                    return nullptr;
                }
                return context;
            }

            char *Slot(char *object, uint32_t index) {
                char *info = nullptr, *slots = nullptr;
                uint32_t first = 0;
                if (object == nullptr || !Read(object, 0x38, &info) || info == nullptr || !Read(info, 0x24, &first) ||
                    !Read(object, 0x78, &slots) || slots == nullptr || index < first || index - first >= kMaxIndex) {
                    return nullptr;
                }
                char *slot = slots + (size_t)(index - first) * kSlotSize;
                return Readable(slot, kSlotSize) ? slot : nullptr;
            }

            // The boarding states lock the controls with a named switch ("RideHeli", 0xd6c2691a) on the player
            // context's +0xb0 object: on = vfuncs 0xb0/0xc0/0xd0, off = 0xb8/0xc8/0xd8 (state 2 enter turns it on,
            // state 3 enter off again, so it is a switch, not a counter). That object belongs to OUR controls, so
            // when the partner's character boards in our game, we can't move until it sits. Switch it off again
            // after the partner's steps, as long as we aren't boarding or riding ourselves.
            constexpr uint32_t kRideHeliLock = 0xd6c2691a;
            uint8_t g_unlockLoggedState = 0xff;

            bool LocalInHeliAction() {
                const int local = LocalIndex();
                if (local < 0) {
                    return true; // unknown: don't touch the controls
                }
                char *slot = Slot(ObjectFor((uint32_t)local), (uint32_t)local);
                if (slot == nullptr) {
                    return true;
                }
                const uint8_t state = *(uint8_t *)(slot + 0x10);
                return state != 0 && state != 16;
            }

            void UnlockOurControls(char *object, uint32_t partnerIndex, uint8_t partnerState) {
                if (LocalInHeliAction()) {
                    return;
                }
                char *context = Context(object);
                char *lock = nullptr;
                void **vtable = nullptr;
                if (context == nullptr || !Read(context, 0xb0, &lock) || lock == nullptr || !Read(lock, 0, &vtable) ||
                    vtable == nullptr || !Readable(vtable + 0xb8 / 8, 3 * 2 * sizeof(void *))) {
                    return;
                }
                using UnlockFunc = uint64_t(void *self, uint32_t name);
                ((UnlockFunc *)vtable[0xb8 / 8])(lock, kRideHeliLock);
                ((UnlockFunc *)vtable[0xc8 / 8])(lock, kRideHeliLock);
                ((UnlockFunc *)vtable[0xd8 / 8])(lock, kRideHeliLock);
                if (partnerState != g_unlockLoggedState) {
                    g_unlockLoggedState = partnerState;
                    spdlog::info("heliaction: partner {} in state {}, our controls unlocked", partnerIndex, partnerState);
                }
            }

            uint64_t SetStateHook(char *slot, char *object, uint32_t index, uint32_t state) {
                Remember(object, index);
                // state 5 (move to the heli's other side) comes from OUR controller, also for the partner's seat:
                // the partner's own game moves it, so never do it here
                if (state == 5 && g_assistMode.load() != 0 && (int)index == g_assistIndex.load() &&
                    (int)index != LocalIndex()) {
                    *(uint8_t *)(slot + 0x11) = 0;
                    if (g_blockedLogCount++ % 300 == 0) {
                        spdlog::info("heliaction: blocked seat move (state 5) for player {} (x{})", index,
                            g_blockedLogCount);
                    }
                    return 0;
                }
                uint8_t old = 0xff;
                Read(slot, 0x10, &old);
                uint16_t vehicle = 0xffff;
                Read(slot, 0x60, &vehicle);
                spdlog::info("heliaction: player {} state {} -> {} (heli {:#x}, local {})", index, old, state, vehicle,
                    LocalIndex());
                const auto result = SetStateOrig(slot, object, index, state);
                if (g_assistMode.load() != 0 && (int)index == g_assistIndex.load() && (int)index != LocalIndex() &&
                    state != 0 && state != 16) {
                    UnlockOurControls(object, index, (uint8_t)state);
                }
                return result;
            }

            uint64_t CheckRideHook(char *object, uint32_t index) {
                Remember(object, index);
                const auto result = CheckRideOrig(object, index);
                if (index >= kMaxIndex) {
                    return result;
                }
                const auto ok = (uint8_t)(result & 0xff);
                char *slot = Slot(object, index);
                uint8_t requested = 0;
                if (slot != nullptr) {
                    Read(slot, 0x11, &requested);
                }
                if (ok != g_lastCheck[index] || requested != g_lastRequested[index]) {
                    g_lastCheck[index] = ok;
                    g_lastRequested[index] = requested;
                    spdlog::info("heliaction: check player {} -> {} (requested {})", index, ok, requested);
                }
                char *context = Context(object);
                uint32_t flags = 0, local = 0xffffffff;
                if (context == nullptr || !Read(context, 0x204, &flags) || !Read(context, 0x218, &local)) {
                    return result;
                }
                if (flags != g_lastContextFlags) {
                    g_lastContextFlags = flags;
                    spdlog::info("heliaction: context flags {:#x} (network bit {}), local player {}", flags,
                        (flags >> 8) & 1, local);
                }
                // the remote player's synced record, the same call the game makes
                if (index != local && ((flags >> 8) & 1) != 0) {
                    char *source = nullptr;
                    void **vtable = nullptr;
                    if (Read(context, 0x60, &source) && source != nullptr && Read(source, 0, &vtable) &&
                        vtable != nullptr && Readable(vtable + 7, sizeof(void *))) {
                        char *record = ((RecordFunc *)vtable[7])(source, index);
                        uint8_t type = 0xff;
                        uint16_t heli = 0xffff;
                        if (record != nullptr) {
                            Read(record, 0x8, &type);
                            Read(record, 0x12, &heli);
                        }
                        if ((int)type != g_lastRecordType[index]) {
                            g_lastRecordType[index] = type;
                            spdlog::info("heliaction: player {} synced record type {:#x} (heli {:#x})", index, type, heli);
                        }
                    }
                }
                return result;
            }
            // call the player's current state handler with an event, the way SetState / the update do
            void CallState(char *object, char *slot, uint32_t index, uint32_t event) {
                void *fn = *(void **)slot;
                const int32_t adjust = *(int32_t *)(slot + 8);
                if (fn == nullptr) {
                    return;
                }
                ((StateFunc *)fn)(object + adjust, index, event, 0);
            }

            uint64_t UpdateHook(char *object, uint32_t index) {
                const auto result = UpdateOrig(object, index);
                Remember(object, index);
                if (g_assistMode.load() != 0 && (int)index == g_assistIndex.load() && (int)index != LocalIndex()) {
                    char *partnerSlot = Slot(object, index);
                    const uint8_t partnerState = partnerSlot != nullptr ? *(uint8_t *)(partnerSlot + 0x10) : 0;
                    if (partnerState != 0 && partnerState != 16) {
                        UnlockOurControls(object, index, partnerState);
                    }
                }
                static bool seen[kMaxIndex];
                if (index < kMaxIndex && !seen[index]) {
                    seen[index] = true;
                    spdlog::info("heliaction: update runs for player {}", index);
                }
                const int mode = g_assistMode.load();
                if (mode == 0 || (int)index != g_assistIndex.load() || (int)index == LocalIndex()) {
                    return result;
                }
                char *slot = Slot(object, index);
                if (slot == nullptr) {
                    return result;
                }
                const uint8_t state = *(uint8_t *)(slot + 0x10);
                if (state != g_assistLastState) {
                    g_assistLastState = state;
                    g_assistSeatTries = 0;
                }
                if (state != 1 || *(uint8_t *)(slot + 0x11) != 0) {
                    return result;
                }
                if (*(uint8_t *)(slot + 0x13) == 0) {
                    // state 1's event 0 asks the heli for a seat; the game only sends it for the local player
                    if (g_assistSeatTries < 600) {
                        g_assistSeatTries++;
                        CallState(object, slot, index, 0);
                        const uint8_t ready = *(uint8_t *)(slot + 0x13);
                        if (ready != 0 || g_assistSeatTries == 1 || g_assistSeatTries % 60 == 0) {
                            spdlog::info("heliaction: assist player {} seat request #{} -> ready {}, seat {}, state {}",
                                index, g_assistSeatTries, ready, *(void **)(slot + 0x68),
                                *(uint8_t *)(slot + 0x10));
                        }
                    }
                    return result;
                }
                if (mode == 1) {
                    CallState(object, slot, index, 5); // the local update: picks 2 (climb in), 3 or 11
                } else {
                    *(uint32_t *)(slot + 0x1c8) &= ~1u;
                    *(uint8_t *)(slot + 0x11) = 3;
                }
                spdlog::info("heliaction: assist player {} has a seat, mode {} -> requested {}", index, mode,
                    *(uint8_t *)(slot + 0x11));
                return result;
            }
        } // namespace

        void SetAssist(int index, int mode) {
            g_assistIndex = index;
            g_assistMode = mode;
            g_assistSeatTries = 0;
            g_assistLastState = 0xff;
            spdlog::info("heliaction: assist player {} mode {}", index, mode);
        }

        void CreateHooks() {
            const auto setState = addressSet.find("HeliActionSetState");
            const auto checkRide = addressSet.find("HeliActionCheckRide");
            if (setState == addressSet.end() || setState->second == 0 || checkRide == addressSet.end() ||
                checkRide->second == 0) {
                spdlog::info("heliaction: no addresses for this game version");
                return;
            }
            for (uint32_t i = 0; i < kMaxIndex; i++) {
                g_lastCheck[i] = 0xff;
                g_lastRequested[i] = 0xff;
                g_lastRecordType[i] = -1;
            }
            auto s1 = MH_CreateHook((LPVOID)setState->second, (LPVOID)&SetStateHook, (LPVOID *)&SetStateOrig);
            auto s2 = MH_CreateHook((LPVOID)checkRide->second, (LPVOID)&CheckRideHook, (LPVOID *)&CheckRideOrig);
            const auto update = addressSet.find("HeliActionUpdate");
            if (update != addressSet.end() && update->second != 0 &&
                MH_CreateHook((LPVOID)update->second, (LPVOID)&UpdateHook, (LPVOID *)&UpdateOrig) == MH_OK) {
                MH_EnableHook((LPVOID)update->second);
                spdlog::info("heliaction: update hook on");
            }
            if (s1 == MH_OK) {
                MH_EnableHook((LPVOID)setState->second);
            }
            if (s2 == MH_OK) {
                MH_EnableHook((LPVOID)checkRide->second);
            }
            spdlog::info("heliaction: hooks {} {}", (int)s1, (int)s2);
        }

        bool HasObject() {
            return g_object.load() != nullptr;
        }

        int LocalIndex() {
            char *object = g_object.load();
            char *context = object != nullptr ? Context(object) : nullptr;
            uint32_t local = 0;
            if (context == nullptr || !Read(context, 0x218, &local)) {
                return -1;
            }
            return (int)local;
        }

        bool GetInfo(uint32_t index, Info *out) {
            char *slot = Slot(ObjectFor(index), index);
            if (slot == nullptr) {
                return false;
            }
            out->state = *(uint8_t *)(slot + 0x10);
            out->requested = *(uint8_t *)(slot + 0x11);
            out->counter = *(uint8_t *)(slot + 0x12);
            out->seatReady = *(uint8_t *)(slot + 0x13);
            out->hasSeat = *(void **)(slot + 0x68) != nullptr;
            out->vehicle = *(uint16_t *)(slot + 0x60);
            out->flags = *(uint32_t *)(slot + 0x1c8);
            return true;
        }

        // what the game does for a remote player whose synced record says "rides heli"
        bool Request(uint32_t index, uint8_t state, uint16_t vehicle) {
            char *slot = Slot(ObjectFor(index), index);
            if (slot == nullptr) {
                return false;
            }
            auto &counter = *(uint8_t *)(slot + 0x12);
            if (state == 1) { // a new ride, like the synced record; later states keep the ride as it is
                counter = (uint8_t)(counter >= 250 ? 1 : counter + 1);
                *(uint16_t *)(slot + 0x60) = vehicle;
            }
            *(uint32_t *)(slot + 0x1c8) &= ~1u;
            *(uint8_t *)(slot + 0x11) = state;
            spdlog::info("heliaction: requested state {} for player {} (heli {:#x}, counter {})", state, index, vehicle,
                counter);
            return true;
        }
    }
}
