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
#if !RAT && !ROTU
#include "iSnd.h"
#include "zMain.h"
#endif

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
#if IN_JUL19
    if (globals.cmgr) {
        return;
    }
    player->sc = sc;
    player->TranslateMovement();
#else
    if (globals.cmgr && globals.cmgr->csn->Ready) {
        if (player->Get_cutsceneReady()) {
            return;
        }
        player->Set_cutsceneReady();
    } else {
        player->Clear_cutsceneReady();
    }
    player->sc = sc;
#endif
    player->BeginUpdate(dt);
    player->Update(dt);
    player->EndUpdate(dt);
}

void zPlayerRender(zEnt* ent)
{
    zPlayer* player = (zPlayer*)ent;
#if IN_JUL19
    player->Render();
#else
    if (!player->Get_cutsceneReady())
        player->Render();
#endif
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

#if ROTU
void zPlayerLoadHIP()
#else
void zPlayerLoadHIP(U32 gameSceneID)
#endif
{
#if RAT
    S32 playerCount;
    U32 playersToLoad, tagPlayer;
    playerCount = zConfig_getPlayers(gameSceneID, &playersToLoad);

    globals.checkPoint.jsp_active = NULL;
    globals.firstPlayerBrainID = eBrainType_Unknown;
#elif ROTU
    globals.checkPoint.jsp_active = NULL;
    globals.firstPlayerBrainID = NPC_TYPE_UNKNOWN;
#else
    U32 tagPlayer = zConfig_getPlayerTag(gameSceneID, 0);

    if (tagPlayer == globals.playerTag) {
        if (globals.playerLoaded) {
            return;
        }
    } else if (globals.playerLoaded) {
        zPlayerUnloadHIP();
    }

    zConfig_getPlayerEnumIdx(tagPlayer);

    globals.playerTag = tagPlayer;
    globals.player.checkpoint.jsp_active = NULL;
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
#elif ROTU
    zSceneLoadPackFile(IDTAG('P','L','Y','R'), XST_OPTS_HIP, false);
#else
    zSceneLoadPackFile(tagPlayer, XST_OPTS_HIP, false);
#endif
    globals.playerLoaded = true;
}

#if !ROTU
void zPlayerUnloadHIP()
{
#if RAT
    for (S32 i = 0; i < CURPLAYERS.size(); i++)
        CURPLAYERS[i]->Exit();

    for (S32 i = 0; i < PLAYER_COUNT; i++) {
        if (globals.playerTag[i]) {
            iprintf("Unloading Player File %s...\n", xUtil_idtag2string(globals.playerTag[i]));
            xSTUnLoadSceneMany(globals.playerTag[i], 0x1 | 0x4);
        }
    }
#else
    ZPLAYER->Exit();

    xSTUnLoadSceneMany(globals.playerTag, 0x1 | 0x4);
    iSndSceneExit();
    xUtil_idtag2string(globals.playerTag);
#endif

    xMemPopBase(sMemDepthJustHIPStartPlayer);
    sMemDepthJustHIPStartPlayer = -1;

#if RAT
    CURPLAYERS.empty();
#else
    ZPLAYER = NULL;
#endif
    globals.playerLoaded = false;
}
#endif

#if RAT || ROTU
void zPlayer_StoreCheckPoint(const zPlayerCheckPoint* checkPoints, U32 initialCameraID)
{
    globals.checkPoint.initCamID = initialCameraID;
    if (!globals.checkPoint.jsp_active) {
        globals.checkPoint.jsp_active = (bool*)xMEMALLOC_L(globals.sceneCur->env->geom->jsp_count, 0, eMemMgrTag_Player, 0, 195);
    }

    globals.checkPoint.currentEffect = xSndMgrGetEffect();

    for (S32 i = 0; i < CURPLAYERS.size(); i++) {
        CURPLAYERS[i]->StoreCheckPoint(checkPoints[i]);
    }
}
#else
void zPlayer_StoreCheckPoint(const xVec3& pos, F32 rot, U32 initialCameraID)
{
    globals.player.checkpoint.pos = pos;
    globals.player.checkpoint.rot = rot;
    globals.player.checkpoint.initCamID = initialCameraID;

    if (!globals.player.checkpoint.jsp_active) {
        globals.player.checkpoint.jsp_active = (bool*)xMEMALLOC_L(globals.sceneCur->env->geom->jsp_count, 0, eMemMgrTag_Player, 0, 195);
    }

    globals.player.checkpoint.currentEffect = xSndMgrGetEffect();
    ZPLAYER->StoreCheckPoint();
}
#endif

#if RAT || ROTU
// UNUSED (reconstruction)
void zPlayer_LoadCheckPoint()
{
    const zCheckPoint& checkpoint = globals.checkPoint;

    if (globals.checkPoint.currentEffect != xSndMgrGetEffect()) {
        xSndMgrSetEffect(globals.checkPoint.currentEffect);
    }

    for (S32 i = 0; i < CURPLAYERS.size(); i++) {
        CURPLAYERS[i]->LoadCheckPoint();
        CURPLAYERS[i]->BoundUpdate(&xEntGetFrame(CURPLAYERS[i])->pos);
    }
}
#else
void zPlayer_LoadCheckPoint()
{
    xEnt& p = *ZPLAYER;
    xModelInstance& m = *p.model;
    xEntFrame& f = *p.frame;
    zCheckPoint& checkpoint = globals.player.checkpoint;

    f.mat.pos = checkpoint.pos;
    f.rot.angle = checkpoint.rot;
    f.rot.axis = xVec3::m_UnitAxisY;

    xMat3x3Euler(&f.mat, f.rot.angle, 0.0f, 0.0f);

    *((xMat4x3*)m.Mat) = f.mat;

    xMat4x3Copy(&f.oldmat, &f.mat);

    if (globals.player.checkpoint.currentEffect != xSndMgrGetEffect()) {
        xSndMgrSetEffect(globals.player.checkpoint.currentEffect);
    }

    ZPLAYER->LoadCheckPoint();
#if IN_JUL19
    ZPLAYER->SetCamera();
#else
    ZPLAYER->BoundUpdate(&xEntGetFrame(ZPLAYER)->pos);
#endif
}
#endif

#if RAT || ROTU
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
#endif
