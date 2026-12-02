#ifndef HOOK_DYNAMITECORE_H
#define HOOK_DYNAMITECORE_H
#include "BossQuietNextActionTaskActionCondition.h"
#include "Config.h"
#include "EmblemInfo.h"
#include "ScriptVarResult.h"
#include "Tpp/BossQuietActionTask.h"
#include "Tpp/TppNPCLifeState.h"
#include "Tpp/TppTypes.h"

#include <atomic>
#include <thread>

namespace Dynamite {
    class DynamiteCore {
      public:
        DynamiteCore();
        void WithConfig(Config *);

        int GetMemberCount() const;
        int GetNearestPlayer() const;
        static Vector3 GetPlayerPosition(int index);
        static ENPCLifeState GetSoldierLifeStatus(int objectID);
        static Vector3 GetSoldierPosition(int objectID);
        static EmblemInfo GetEmblemInfo();
        static ScriptVarResult GetSVar(const std::string &catName, const std::string &varName);
        static void *GetEmblemEditorSystemImpl();
        void CreateEmblem(EmblemInfo info);
        void RemoveOpponentEmblemTexture();
        void StartNearestEnemyThread();
        void StopNearestEnemyThread();
        bool IsNearestEnemyThreadRunning() const;
        unsigned int GetOffensePlayerID() const;
        unsigned int GetDefensePlayerID() const;
        void ResetState();
        void SetSessionCreated(bool v);
        bool GetSessionCreated() const;
        void SetHostSessionCreated(bool v);
        bool GetHostSessionCreated() const;
        void SetSessionConnected(bool v);
        bool GetSessionConnected() const;
        void SetEmblemCreated(bool v);
        bool GetEmblemCreated() const;
        void MissionComplete();
        uint32_t GetMissionsCompleted() const;
        static unsigned short GetActiveEquipmentID(uint32_t playerID);
        static unsigned short GetEquipIDInSlot(uint32_t playerID, uint32_t slotID, uint32_t index);
        void BossQuietSetNextActionTask(uint32_t param_1, BossQuietActionTask *actionTask, BossQuietNextActionTaskActionCondition actionType) const;

        // co-op exfiltration state of the partner: 0 = not out, >0 = out (see PlayerExfiltrated.kind)
        void SetPartnerExfilKind(int32_t kind);
        int32_t GetPartnerExfilKind() const;
        // partner reported that its mission objectives are done (svars.mis_canMissionClear)
        void SetPartnerCanClear(bool v);
        bool GetPartnerCanClear() const;
        // shared support helicopter: partner's last heli call (sequence number + landing zone) and boarding
        void SetPartnerHeliCall(uint32_t seq, uint32_t lz);
        uint32_t GetPartnerHeliCallSeq() const;
        uint32_t GetPartnerHeliCallLz() const;
        void SetPartnerBoarded(bool v);
        bool GetPartnerBoarded() const;
        // shared support helicopter: host's "warp to the start of this route now" (sequence number + route)
        void SetPartnerHeliRoute(uint32_t seq, uint32_t route);
        uint32_t GetPartnerHeliRouteSeq() const;
        uint32_t GetPartnerHeliRoute() const;

      private:
        std::atomic<uint32_t> partnerHeliCallSeq{0};
        std::atomic<uint32_t> partnerHeliCallLz{0};
        std::atomic<bool> partnerBoarded{false};
        std::atomic<uint32_t> partnerHeliRouteSeq{0};
        std::atomic<uint32_t> partnerHeliRoute{0};
        std::atomic<int32_t> partnerExfilKind{0};
        std::atomic<bool> partnerCanClear{false};
        bool sessionCreated = false;
        bool sessionConnected = false;
        bool emblemCreated = false;
        bool hostSessionCreated = false;
        unsigned int offensePlayerID = 0;
        unsigned int defensePlayerID = 15;
        Config *cfg = nullptr;
        std::jthread nearestPlayerThread;
        uint32_t missionsCompleted = 0;
        std::filesystem::path missionsFilename = std::filesystem::path("dynamite") / std::filesystem::path("missions.txt");
    };
}

#endif // HOOK_DYNAMITECORE_H
