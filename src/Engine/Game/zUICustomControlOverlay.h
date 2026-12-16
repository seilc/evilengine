#ifndef ZUICUSTOMCONTROLOVERLAY_H
#define ZUICUSTOMCONTROLOVERLAY_H

#include "zUICustom.h"
#if IN_JUL19
#include "xFont.h"
#endif

class zUICustomControlOverlay : public zUICustom
{
public:
    zUICustomControlOverlay(zUI* ui);

    virtual void Init();
    virtual bool HandleEvent(xBase* from, U32 toEvent, const F32* toParam, xBase* toParamWidget, U32 toParamWidgetID);
    virtual void PreUpdate(F32 dt);
    virtual bool PreRender();

    void UpdatePlayerText();
    void RenderLines();
#if IN_JUL19
    void RenderText();
#endif

private:
    U32 controlCount;
    bool currPlayer;
#if IN_JUL19
    xtextbox tbs[10];
#endif
};

#endif
