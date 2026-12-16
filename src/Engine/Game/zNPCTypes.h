#ifndef ZNPCTYPES_H
#define ZNPCTYPES_H

#include "types.h"
#include "zBrainTypes.h"

enum en_npctyp
{
    NPC_TYPE_UNKNOWN,
#if RAT
    NPC_TYPE_THIEF,
    NPC_TYPE_CHEF,
#else
    NPC_TYPE_HUMANOID,
    NPC_TYPE_RAT,
    NPC_TYPE_CHICKEN,
    NPC_TYPE_DRILLER,
    NPC_TYPE_SHOOTER,
    NPC_TYPE_BOMBER,
    NPC_TYPE_ROBOTTANK,
    NPC_TYPE_ENFORCER,
    NPC_TYPE_SCIENTIST,
    NPC_TYPE_BOSSUNDERMINERDRILL,
    NPC_TYPE_BOSSUNDERMINERUM,
#endif
    NPC_TYPE_COUNT,
#if !RAT
    PLAYER_TYPE_MR_INCREDIBLE_OLD_FIT,
    PLAYER_TYPE_FROZONE,
#endif
    NPC_TYPE_FORCE_INT = FORCEENUMSIZEINT
};

enum eNPCType
{
    eNPCType_None = -1,
    eNPCType_Unknown = -1,
    eNPCType_First = 0,
#if RAT
    eNPCType_SwarmMember = 0,
    eNPCType_Swarm_Owl,
    eNPCType_Swarm_Bug,
    eNPCType_Thief,
    eNPCType_Simpleton,
    eNPCType_Alarmer,
    eNPCType_Waiter,
    eNPCType_CMG_StirringPlayer,
    eNPCType_CMG_StirringRemy,
    eNPCType_CMG_LeftArm,
    eNPCType_CMG_RightArm,
    eNPCType_CMG_PourNSwirl,
    eNPCType_SpringBoard,
    eNPCType_ContextSensitive,
    eNPCType_AnimViewer,
    eNPCType_InstaKill,
#else
    // GUESSED NAMES
    eNPCType_Common = 0,
    eNPCType_Humanoid,
    eNPCType_Rat,
    eNPCType_Chicken,
    eNPCType_Driller,
    eNPCType_Shooter,
    eNPCType_Bomber,
    eNPCType_RobotTank,
    eNPCType_Enforcer,
    eNPCType_Scientist,
    eNPCType_BossUnderminerDrill,
    eNPCType_BossUnderminerUM,
#endif
    eNPCTypeCount,
    eNPCTypeForceInt = FORCEENUMSIZEINT
};

#if RAT
class zNPCBase;
struct xAnimTable;
struct xDynAsset;

struct zNPCTypesTable
{
    eNPCType npcType;
    eBrainType brainType;
    const char* dynAssetTypeName;
    eNPCType childrenType;
    bool isChildNPC;
    zNPCBase* (*allocateNPCFunction)(S32);
    bool (*validateAssetFunction)(const xDynAsset*, U32, const char*);
#if DEBUG || RELEASE
    const char* name;
#endif
    void (*addDebugTweaksFunction)(const char*);
    void (*createAnimTableFunction)(xAnimTable*);
    void (*combatDamageInitFunction)();
    void (*compParametersInitFunction)();
    S32 (*countChildrenInAsset)(const xDynAsset*, U32, const char*);
    void (*sceneInitFunction)();
    void (*scenePrepareFunction)();
    void (*sceneSetupFunction)();
    void (*sceneResetFunction)();
    void (*sceneExitFunction)();
    U32 hashDynAssetTypeName;
};

zNPCTypesTable* zNPCTypes_GetTable();
zNPCTypesTable* zNPCTypes_GetTableEntry(eNPCType npcType);
eBrainType zNPCTypes_GetNPCBrainType(eNPCType npcType); // UNUSED
eNPCType zNPCTypes_GetNPCType(eBrainType brainType);
void zNPCTypes_Prepare();
#else
struct zNPCTypeInfo
{
    U32 id;
    void(*scene_init)();
    void(*scene_enter)();
    void(*setup)();
    void(*reset)();
    void(*scene_exit)(); // GUESSED NAME
};

const zNPCTypeInfo* zNPCTypesGetInfo();
#endif

#endif
