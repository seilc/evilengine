#ifndef ZPICKUP_H
#define ZPICKUP_H

#include "xBase.h"
#include "xDynAsset.h"
#include "xTableAsset.h"
#include "xVec3.h"
#include "xModel.h"
#include "xSnd.h"
#include "xFX.h"

struct zPlayer;
struct xEnt;
struct xShadowSimpleCache;
struct zSparkEmitterAsset;

enum eType
{
    eHealth,
    eExperience,
    eNuke
};

enum FlyToHUD
{
    eNoFlyToHUD,
    eFlyToHUD
};

enum SplitXP
{
    eNoSplitXP,
    eSplitXP
};

class zPickup : public xBase
{
public:
    enum eState
    {
        eOff,
        eResting,
        eFlyingToPlayer,
        eFlyingToInterface
    };

    struct TableEntry
    {
        U32 typeHash;
        U32 modelID;
        U32 pulseModelID;
        F32 pulseTime;
        F32 pulseAddScale;
        F32 pulseMoveDown;
        F32 red;
        F32 green;
        F32 blue;
        U32 color;
        union
        {
            U32 flyingSoundGroupID;
            xSndGroupHandle flyingSoundGroupHandle;
        };
        union
        {
            U32 usedSoundGroupID;
            xSndGroupHandle usedSoundGroupHandle;
        };
        union
        {
            U32 cantUseSoundGroupID;
            xSndGroupHandle cantUseSoundGroupHandle;
        };
        U8 healthGain;
        U8 powerGain;
        U8 saveFlag;
        S8 bInitialized;
    };

    struct Table : xTableAsset
    {
        enum { VERSION = 3 };

        TableEntry entries[];
    };

    struct InstanceAsset : xDynAsset
    {
        enum { VERSION = 1 };

        static const char* type_name() { return "game_object:IN_Pickup"; }

        U32 typeHash;
        xVec3 pos;
    };

    static void SceneSetup();
    static void SceneExit();
    static void ResetAll();
    static void InitDynamic(xBase& obj, xDynAsset& asset, size_t asset_size);
#if RAT || ROTU
    static void TryBeGrabbedAll(zPlayer* currentPlayer);
#else
    static void TryBeGrabbedAll();
#endif
    static void RenderAll();
    static void UpdateFlyToInterfaceAll(F32 dt);
    static void UpdateAll(F32 dt);
    static TableEntry* FindTableEntry(U32 typeHash);
    static bool GenerateExtra(U32 typeHash, eType etype, const xVec3& loc, U32 points, zPlayer* toPlayer);
    static bool SpawnExtra(U32 type, eType etype, const xVec3& loc, xEnt* killer, FlyToHUD flyToHUD, U32 points, SplitXP splitXP);
    static void SetupExtras();
    static void ResetExtras();
    static void UpdateExtras(F32);
    static bool DistanceCull(xVec3& pos, F32& distanceFadeAlpha);
    static zPickup* PickupsBegin();
    static zPickup* PickupsEnd();

    bool Init(InstanceAsset& asset_);
    void Reset();
#if RAT
    void EventCB(xBase*, xBase* to, U32 toEvent, const F32*, xBase*, U32);
#else
    void EventCB(xBase*, U32 toEvent, const F32*, xBase*, U32);
#endif
    bool IsNearPlayer(zPlayer* player, F32 range) const;
    bool CanBeUsed(zPlayer* player) const;
    bool CanNukeBeUsed(zPlayer* player) const; // UNUSED
    bool CanGalleryPickupBeUsed(zPlayer* player) const;
    inline void GetExtra(S32, U8&, U8&);
    void BeUsed();
    void BeGrabbed(zPlayer*);
    void BeGrabbedNoFly(zPlayer*);
    void Update(F32 dt);
    void UpdateFX(F32);
    void RenderPostPickedupFX(F32 dist);
    void Render();
    void FlyToInterface(F32 dt);
    void DestroyExtra();
    static void CheckIntegrity() {}

    const xVec3& Pos() const
    {
        return !model ? xVec3::m_Null : (const xVec3&)model->Mat->pos;
    }

    xVec3& Pos()
    {
        static xVec3 null_xvec3 = { 0.0f, 0.0f, 0.0f };
        return !model ? null_xvec3 : (xVec3&)model->Mat->pos;
    }

private:
    static xFXRibbon ribbon[4];
    static F32 spiralDecay;
    static F32 lastdt;
    static Table* table;
    static zPickup* extras;
    static zSparkEmitterAsset* sparkEmitterAsset;
    static InstanceAsset* extra_assets;
    static S32 extras_used;
    static S32 extras_max;

    TableEntry* tableEntry;
    InstanceAsset* asset;
#if !IN_JUL19
    F32 glow_time;
#endif
#if RAT || ROTU
    bool available;
#endif
    eState state;
#if RAT || ROTU
    eType etype;
#endif
    xModelInstance* model;
#if !IN_JUL19
    xModelInstance* effect_model;
#endif
    void* fx;
    xVec3 grabPos;
    F32 timer;
#if RAT || ROTU
    F32 delay;
    F32 flyToInterfaceX;
    bool flyToRight;
#endif
    xShadowSimpleCache* simpShadow;
#if RAT || ROTU
    S32 pointsMultiplier;
    zPlayer* player;
#endif
};

void zPickupEventCB(xBase* from, xBase* to, U32 toEvent, const F32* toParam, xBase* toParamWidget, U32 toParamWidgetID);

#endif
