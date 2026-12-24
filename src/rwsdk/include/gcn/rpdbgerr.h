#ifndef RPDBGERR_H
#define RPDBGERR_H

#include "rpplugin.h"

#define RWRETURN(_result) \
    MACRO_START           \
    {                     \
        return (_result); \
    }                     \
    MACRO_STOP

#define RWRETURNVOID() \
    MACRO_START        \
    {                  \
        return;        \
    }                  \
    MACRO_STOP

#ifdef RWDEBUG

#define RWFUNCTION(_name)                           \
    static const RwChar __dbFunctionName[] = _name; \
    MACRO_START                                     \
    {                                               \
    }                                               \
    while (__dbFunctionName != __dbFunctionName)

#define RWASSERT(_condition)                                                  \
    MACRO_START                                                               \
    {                                                                         \
        if (!(_condition))                                                    \
        {                                                                     \
            RwDebugSendMessage(rwDEBUGASSERT, __dbFunctionName, #_condition); \
        }                                                                     \
    }                                                                         \
    MACRO_STOP

#define RWMESSAGE(_args)                                                           \
    MACRO_START                                                                    \
    {                                                                              \
        RwDebugSendMessage(rwDEBUGMESSAGE, __dbFunctionName, _rwdbsprintf _args);  \
    }                                                                              \
    MACRO_STOP

#define RWASSERTM(_condition, _args)                                                   \
    MACRO_START                                                                        \
    {                                                                                  \
        if (!(_condition))                                                             \
        {                                                                              \
            RwDebugSendMessage(rwDEBUGASSERT, __dbFunctionName, #_condition);          \
            RwDebugSendMessage(rwDEBUGMESSAGE, __dbFunctionName, _rwdbsprintf _args);  \
        }                                                                              \
    }                                                                                  \
    MACRO_STOP

#define RWERROR(_ecode)                                                                      \
    MACRO_START                                                                              \
    {                                                                                        \
        RwError _rwErrorCode;                                                                \
                                                                                             \
        _rwErrorCode.pluginID = rwPLUGIN_ID;                                                 \
        _rwErrorCode.errorCode = _rwerror _ecode;                                            \
        RwErrorSet(&_rwErrorCode);                                                           \
        if (_rwErrorCode.errorCode & 0x80000000)                                             \
        {                                                                                    \
            RwDebugSendMessage(rwDEBUGERROR, __dbFunctionName, _rwdberrcommon _ecode);       \
        }                                                                                    \
        else                                                                                 \
        {                                                                                    \
            RwDebugSendMessage(rwDEBUGERROR, __dbFunctionName, rwPLUGIN_ERRFUNC _ecode);     \
        }                                                                                    \
    }                                                                                        \
    MACRO_STOP

#else

#define RWFUNCTION(_name)
#define RWASSERT(_condition)
#define RWMESSAGE(_args)
#define RWASSERTM(_condition, _args)

#define RWERROR(_ecode)                           \
    MACRO_START                                   \
    {                                             \
        RwError _rwErrorCode;                     \
                                                  \
        _rwErrorCode.pluginID = rwPLUGIN_ID;      \
        _rwErrorCode.errorCode = _rwerror _ecode; \
        RwErrorSet(&_rwErrorCode);                \
    }                                             \
    MACRO_STOP

#endif

#endif
