#include "xCommon.h"
#include "zPlayerBase.h"

#include "containers.h"
#include "xCam.h"
#include "xCutscene.h"
#include "xDebugTweak.h"
#include "xGlobals.h"
#include "xPtankPool.h"
#include "xSndMgr.h"
#include "xstransvc.h"
#include "xutil.h"
#include "zConfiguration.h"
#include "zCutsceneMgr.h"
#include "zGlobals.h"
#include "zPlayer.h"
#include "zScene.h"

#include "decomp.h"

static S32 sMemDepthJustHIPStartPlayer = -1;

void zPlayerUpdate(xEnt* ent, xScene* sc, F32 dt)
{
    static xTWEAKABLE F32 time_scale = 1.0f;
#if DEBUG || RELEASE
    xTEMPTWEAKS_BEGIN(prefix)
        {
            const char* prefix = "Player|";
            xAUTOTWEAK_VAR(prefix, time_scale, 0.00001f, 100.0f, NULL, NULL, 0, true);
        }
    xTEMPTWEAKS_END
#endif
    if (time_scale != 1.0f) {
        dt *= time_scale;
    }

    zPlayer* player = (zPlayer*)ent;
    if (globals.cmgr && globals.cmgr->csn->Ready) {
        if (player->Get_cutsceneReady()) {
            return;
        }
        player->Set_cutsceneReady();
    } else {
        player->Clear_cutsceneReady();
    }
    player->sc = sc;
    player->BeginUpdate(dt);
    player->Update(dt);
    player->EndUpdate(dt);
}

void zPlayerRender(zEnt* ent)
{
    zPlayer* player = (zPlayer*)ent;
    if (!player->Get_cutsceneReady())
        player->Render();
}

void zPlayerReset(zEnt* ent)
{
    zPlayer* player = (zPlayer*)ent;
    player->Reset();
}

void zPlayerMove(xEnt* ent, xScene* s, F32 dt, xEntFrame* frame)
{
    zPlayer* player = (zPlayer*)ent;
    player->Move(s, dt, frame);
}

#if RAT
void zPlayerLoadHIP(U32 gameSceneID)
#else
void zPlayerLoadHIP()
#endif
{
#if RAT
    S32 playerCount;
    U32 playersToLoad, tagPlayer;
    playerCount = zConfig_getPlayers(gameSceneID, &playersToLoad);
#endif

    globals.checkPoint.jsp_active = NULL;
#if RAT
    globals.firstPlayerBrainID = eBrainType_Unknown;
#else
    globals.firstPlayerBrainID = NPC_TYPE_UNKNOWN;
#endif
    sMemDepthJustHIPStartPlayer = xMemPushBase();

#if RAT
    bool playerHipLoaded[PLAYER_COUNT];
    for (S32 j = 0; j < PLAYER_COUNT; j++)
        playerHipLoaded[j] = false;

    for (S32 i = 0; i < zConfig_getPlayerCount(gameSceneID); i++) {
        tagPlayer = zConfig_getPlayerTag(gameSceneID, i);

        globals.playerTag[i] = tagPlayer;

        if (!playerHipLoaded[zConfig_getPlayerEnumIdx(tagPlayer)]) {
            bool result = false;
            result = zSceneLoadPackFile(tagPlayer, XST_OPTS_HIP, false);
            if (result) {
                playerHipLoaded[zConfig_getPlayerEnumIdx(tagPlayer)] = true;
            }
        }
    }
#else
    zSceneLoadPackFile(IDTAG('P','L','Y','R'), XST_OPTS_HIP, false);
#endif
    globals.playerLoaded = true;
}

#if RAT
void zPlayerUnloadHIP()
{
    for (S32 i = 0; i < CURPLAYERS.size(); i++)
        CURPLAYERS[i]->Exit();

    for (S32 i = 0; i < PLAYER_COUNT; i++) {
        if (globals.playerTag[i]) {
            iprintf("Unloading Player File %s...\n", xUtil_idtag2string(globals.playerTag[i]));
            xSTUnLoadSceneMany(globals.playerTag[i], 0x1 | 0x4);
        }
    }

    xMemPopBase(sMemDepthJustHIPStartPlayer);
    sMemDepthJustHIPStartPlayer = -1;

    CURPLAYERS.empty();
    globals.playerLoaded = false;
}
#endif

void zPlayer_StoreCheckPoint(const zPlayerCheckPoint* checkPoints, U32 initialCameraID)
{
    globals.checkPoint.initCamID = initialCameraID;
    if (!globals.checkPoint.jsp_active) {
        globals.checkPoint.jsp_active = (U8*)xMEMALLOC_L(globals.sceneCur->env->geom->jsp_count, 0, eMemMgrTag_Player, 0, 195);
    }

    globals.checkPoint.currentEffect = xSndMgrGetEffect();

    for (S32 i = 0; i < CURPLAYERS.size(); i++) {
        CURPLAYERS[i]->StoreCheckPoint(checkPoints[i]);
    }
}

#if DEBUG || RELEASE
DECOMP_FORCEACTIVE(
    "xEnt.h",
    "ent->model",
    "xModel.h",
    "model",
    "model->Mat"
)
#endif

void zPlayerSceneInit(U32 sceneID)
{
#if RAT
    if (zConfig_getPlayerEnum(sceneID, 0) == REMY) {
        globals.firstPlayerBrainID = eBrainType_Player_Remy;
    }
    else if (zConfig_getPlayerEnum(sceneID, 0) == HUMAN_VEHICLE) {
        globals.firstPlayerBrainID = eBrainType_Player_HumanVehicle;
    }
    for (S32 i = 0; i < CURPLAYERS.size(); i++) {
        globals.playerTag[i] = zConfig_getPlayerTag(sceneID, i);
    }
#else
    if (zConfig_getPlayerEnum(sceneID, 0) == MR_INCREDIBLE_OLD_FIT) {
        globals.firstPlayerBrainID = PLAYER_TYPE_MR_INCREDIBLE_OLD_FIT;
    } else {
        globals.firstPlayerBrainID = PLAYER_TYPE_FROZONE;
    }

    globals.playerTag[0] = zConfig_getPlayerTagFromEnum(MR_INCREDIBLE_OLD_FIT);
    globals.playerTag[1] = zConfig_getPlayerTagFromEnum(FROZONE);
#endif
}

void zPlayerSceneExit()
{
    for (S32 i = 0; i < CURPLAYERS.size(); i++)
        CURPLAYERS[i]->Exit();
}
