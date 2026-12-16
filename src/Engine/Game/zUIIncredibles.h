#ifndef ZUIINCREDIBLES_H
#define ZUIINCREDIBLES_H

#include "types.h"

struct xIniFile;
struct xSerial;
typedef struct _xCounter xCounter;

enum ePauseType
{
    PAUSE_NORMAL,
    PAUSE_STATS,
    PAUSE_JOIN,
    PAUSE_UPGRADE,
    PAUSE_MAINMENU
};

enum UnlockFeature
{
    Unlock_Scenes
};

#if !RAT && !ROTU
namespace stats
{
    void reset();
    void add(const char* name, F32 value);
}
#endif

bool zUIIncrediblesIsSceneCompleted(S32 idx);
bool zUIIncrediblesIsSceneUnlocked(S32 idx);
bool zUIIncrediblesAdvanceStage();
bool zUIIncrediblesAllGoalsCompleted(U32 i);
bool zUIIncrediblesAllGoalsCompleted();
S32 zUIIncrediblesGoalsCompletedInPercent();
S32 zUIIncrediblesScenesCompletedInPercent();
bool zUIIncrediblesAllScenesCompleted();
bool zUIIncrediblesAllCompleted();
void zUIIncrediblesUnlockStage(U32 sceneID);
void zUIIncrediblesUnlock(UnlockFeature feature);
void zUIIncrediblesInitINI(xIniFile* ini);
void zUIIncrediblesStartup();
void zUIIncrediblesInit();
void zUIIncrediblesResetGame();
void zUIIncrediblesSceneSetup();
U32 zUIIncrediblesGetTotalCheckpoints();
U32 zUIIncrediblesGetHitCheckpoints();
void zUIIncrediblesWarp(xCounter* counter);
void zUIIncrediblesWarpDirect(U32 sceneIndex);
void zUIIncrediblesWarp(U32 sceneCode);
void zUIIncrediblesHitCheckPoint();
void zUIIncrediblesPlayedMovie(S32 index);
void zUIIncrediblesOpenBonus(S32 index);
#if !RAT && !ROTU
void zUIIncrediblesFlagLevel();
#endif
void zUIIncrediblesSave(xSerial* serial);
#if IN_JUL19
S32 zUIIncrediblesGetPauseType();
void zUIIncrediblesSetPauseType(S32 type);
#else
ePauseType zUIIncrediblesGetPauseType();
void zUIIncrediblesSetPauseType(ePauseType type);
#endif
void zUIIncrediblesUnlockUpToLatest(); // UNUSED
void zUIIncrediblesLoad(xSerial* serial);
U32 zUIIncrediblesGetGameProgress();
U32 zUIIncrediblesGetAutoSaveStage();

#endif
