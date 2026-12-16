#ifndef ZDASHPLAYER_H
#define ZDASHPLAYER_H

#include "xBase.h"
#include "xSnd.h"

struct xDynAsset;
struct zTimedSplashAsset;

#if !IN_JUL19
class zTimedSplash : private xBase
{
public:
    S32 splash;
    xSndGroupHandle soundgroup;
    zTimedSplashAsset* asset;

    static void Init(xBase& data, xDynAsset& asset, size_t);
    void Init(zTimedSplashAsset* asset);
    static void EventCB(xBase* from, xBase* to, U32 toEvent, const F32* toParam, xBase* toParamWidget,
                        U32 toParamWidgetID);
};
#endif

#endif
