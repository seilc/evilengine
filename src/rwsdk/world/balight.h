#ifndef BALIGHT_H
#define BALIGHT_H

#include "rpworld.h"

#ifdef __cplusplus
extern "C" {
#endif

void* _rpLightClose(void* instance, RwInt32 offset, RwInt32 size);
void* _rpLightOpen(void* instance, RwInt32 offset, RwInt32 size);

#ifdef __cplusplus
}
#endif

#endif
