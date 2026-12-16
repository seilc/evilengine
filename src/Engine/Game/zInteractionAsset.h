#ifndef ZINTERACTIONASSET_H
#define ZINTERACTIONASSET_H

#include "xDynAsset.h"
#include "xVec3.h"

struct zInteractionAsset : xDynAsset
{
#if !RAT
    U32 triggerID;
#endif
    bool initiallyActive;
#if RAT
    bool initiallyAvailable;
#endif
};

#if RAT
struct zTriggerInteractionAsset : zInteractionAsset
{
    U32 triggerID;
};

struct zSwitchLeverAsset : zTriggerInteractionAsset
{
    enum { VERSION = 3 };

#else
// zLiftAsset::liftFlags
#define k_ZLIFT_TILT 0x1 // GUESSED NAME

struct zLiftAsset : zInteractionAsset
{
    U32 forwardScript;
    U32 liftObject;
    U32 standPointer;
    F32 progressSpeed;
    F32 finalPos;
    F32 tossSpeed;
    F32 dropGravity;
    U32 liftFlags;
};

struct zIceBridgeAsset : zInteractionAsset
{
    // GUESSED NAMES
    U32 pathID;
    U32 bridgeObject;
    U32 standPointer;
    F32 buildTime;
    F32 pathWidth;
};

struct zSwitchLeverAsset : zInteractionAsset
{
#endif
    xVec3 location;
    F32 yaw;
    U32 modelID;
    U32 offIdleAnimID;
    U32 onIdleAnimID;
    U32 switchOffAnimID;
    U32 switchOnAnimID;
    U32 lightID;
    U32 sparkOffID;
    U32 sparkOnID;
    bool initiallyOn;
};

#if RAT
struct zLaunchAsset : zInteractionAsset
{
    enum { VERSION = 3 };

    U32 launchType;
    U32 launchObject;
    U32 targetAsset;
    F32 gravity;
    F32 height;
};
#endif

#endif
