#include <string.h>
#include <dolphin/gx.h>

#include "baclump.h"
#include "rpdbgerr.h"
#include "decomp.h"

#define RWCLUMPGLOBAL(_var) (RWPLUGINOFFSET(rpClumpGlobals, RwEngineInstance, clumpModule.globalsOffset)->_var)

// GUESSED NAMES
#define RPCLUMPCAMERAEXTFROMCAMERA(_camera) RWPLUGINOFFSET(RpClumpCameraExt, _camera, _rpClumpCameraExtOffset)
#define RPCLUMPCAMERAEXTFROMCONSTCAMERA(_camera) RWPLUGINOFFSET(const RpClumpCameraExt, _camera, _rpClumpCameraExtOffset)
#define RPCLUMPLIGHTEXTFROMLIGHT(_light) RWPLUGINOFFSET(RpClumpLightExt, _light, _rpClumpLightExtOffset)
#define RPCLUMPLIGHTEXTFROMCONSTLIGHT(_light) RWPLUGINOFFSET(const RpClumpLightExt, _light, _rpClumpLightExtOffset)

// GUESSED NAMES
#define RPCAMERAFROMCLUMPLINK(_link) \
    ((RwCamera *)(((RwUInt8 *)rwLLLinkGetData(_link, RpClumpCameraExt, inClumpLink)) - _rpClumpCameraExtOffset))
#define RPLIGHTFROMCLUMPLINK(_link) \
    ((RpLight *)(((RwUInt8 *)rwLLLinkGetData(_link, RpClumpLightExt, inClumpLink)) - _rpClumpLightExtOffset))

typedef struct RpClumpCameraExt RpClumpCameraExt;
typedef struct RpClumpLightExt RpClumpLightExt;
typedef struct rpAtomicBinary rpAtomicBinary;
typedef struct rpGeometryList rpGeometryList;
typedef struct RpClumpStreamWriteStatus RpClumpStreamWriteStatus;

struct RpClumpCameraExt
{
    RpClump* clump;
    RwLLLink inClumpLink;
};

struct RpClumpLightExt
{
    RpClump* clump;
    RwLLLink inClumpLink;
};

struct rpAtomicBinary
{
    RwInt32 frameIndex;
    RwInt32 geomIndex;
    RwInt32 flags;
    RwInt32 unused;
};

struct rpGeometryList
{
    RpGeometry** geometries;
    RwInt32 numGeoms;
};

struct RpClumpStreamWriteStatus
{
    RwStream* stream;
    rwFrameList fl;
    rpGeometryList gl;
    RwBool success;
};

static RwPluginRegistry atomicTKList = { sizeof(RpAtomic), sizeof(RpAtomic), 0, 0, (RwPluginRegEntry *)NULL, (RwPluginRegEntry *)NULL };
static RwPluginRegistry clumpTKList = { sizeof(RpClump), sizeof(RpClump), 0, 0, (RwPluginRegEntry *)NULL, (RwPluginRegEntry *)NULL };

static RwModuleInfo clumpModule;

static RwUInt32 lastSeenRightsPluginId;
static RwUInt32 lastSeenExtraData;

static RwInt32 _rpClumpLightExtOffset;
static RwInt32 _rpClumpCameraExtOffset;

static void ClumpTidyDestroyClump(void* object, void* data)
{
    RWFUNCTION("ClumpTidyDestroyClump");
    RWASSERT(object);

    RpClumpDestroy((RpClump*)object);

    RWRETURNVOID();
}

static void ClumpTidyDestroyAtomic(void* object, void* data)
{
    RWFUNCTION("ClumpTidyDestroyAtomic");
    RWASSERT(object);

    RpAtomicDestroy((RpAtomic*)object);

    RWRETURNVOID();
}

RwStream* _rpReadAtomicRights(RwStream* s, RwInt32 len, void* obj, RwInt32 offset, RwInt32 size)
{
    RWFUNCTION("_rpReadAtomicRights");

    RWASSERT((len == 4) || (len == 8));

    if (!RwStreamReadInt32(s, (RwInt32*)&lastSeenRightsPluginId, sizeof(RwInt32)))
    {
        RWRETURN(NULL);
    }

    if (len == 8)
    {
        if (!RwStreamReadInt32(s, (RwInt32*)&lastSeenExtraData, sizeof(RwInt32)))
        {
            RWRETURN(NULL);
        }
    }

    RWRETURN(s);
}

RwStream* _rpWriteAtomicRights(RwStream* s, RwInt32 len, const void* obj, RwInt32 offset, RwInt32 size)
{
    const RpAtomic* at;

    RWFUNCTION("_rpWriteAtomicRights");
    RWASSERT(obj);

    at = (const RpAtomic*)obj;
    RWASSERT(at->pipeline);
    RWASSERT(at->pipeline->pluginId);

    if (!RwStreamWriteInt32(s, (const RwInt32*)&at->pipeline->pluginId, sizeof(RwInt32)))
    {
        RWRETURN(NULL);
    }

    if (!RwStreamWriteInt32(s, (const RwInt32*)&at->pipeline->pluginData, sizeof(RwInt32)))
    {
        RWRETURN(NULL);
    }

    RWRETURN(s);
}

RwInt32 _rpSizeAtomicRights(const void* obj, RwInt32 offset, RwInt32 size)
{
    const RpAtomic* at;

    RWFUNCTION("_rpSizeAtomicRights");
    RWASSERT(obj);

    at = (const RpAtomic*)obj;
    if (at->pipeline && at->pipeline->pluginId)
    {
        RWRETURN(sizeof(RwInt32) * 2);
    }
    else
    {
        RWRETURN(0);
    }
}

static RpAtomic* CountAtomic(RpAtomic* atomic, void* pData)
{
    RWFUNCTION("CountAtomic");
    RWASSERT(atomic);
    RWASSERT(pData);
    RWASSERTISTYPE(atomic, rpATOMIC);

    (*(RwInt32*)pData)++;

    RWRETURN(atomic);
}

static RpLight* CountLight(RpLight* light, void* pData)
{
    RWFUNCTION("CountLight");
    RWASSERT(light);
    RWASSERT(pData);
    RWASSERTISTYPE(light, rpLIGHT);

    (*(RwInt32*)pData)++;

    RWRETURN(light);
}

static RwCamera* CountCamera(RwCamera* camera, void* pData)
{
    RWFUNCTION("CountCamera");
    RWASSERT(camera);
    RWASSERT(pData);
    RWASSERTISTYPE(camera, rwCAMERA);

    (*(RwInt32*)pData)++;

    RWRETURN(camera);
}

static RwObjectHasFrame* AtomicSync(RwObjectHasFrame* object)
{
    RpAtomic* atomic = (RpAtomic*)object;
    RpInterpolator* interpolator;

    RWFUNCTION("AtomicSync");
    RWASSERT(object);
    RWASSERTISTYPE(object, rpATOMIC);

    interpolator = &atomic->interpolator;
    if (interpolator->flags & rpINTERPOLATORDIRTYSPHERE)
    {
        _rpAtomicResyncInterpolatedSphere(atomic);
    }

    rwObjectSetPrivateFlags(object, rwObjectGetPrivateFlags(object) | rpATOMICPRIVATEWORLDBOUNDDIRTY);

    RWRETURN(object);
}

RpAtomic* AtomicDefaultRenderCallBack(RpAtomic* atomic)
{
    RxPipeline* pipeline = atomic->pipeline;

    RWFUNCTION("AtomicDefaultRenderCallBack");
    RWASSERT(atomic);

    if (pipeline == NULL)
    {
        pipeline = RXPIPELINEGLOBAL(currentAtomicPipeline);
    }

    if (RxPipelineExecute(pipeline, (void*)atomic, TRUE))
    {
        RWRETURN(atomic);
    }

    RWRETURN(NULL);
}

static rpGeometryList* GeometryListDeinitialize(rpGeometryList* geomList)
{
    RwInt32 i;

    RWFUNCTION("GeometryListDeinitialize");
    RWASSERT(geomList);

    for (i = 0; i < geomList->numGeoms; i++)
    {
        RpGeometryDestroy(geomList->geometries[i]);
    }

    if (geomList->geometries)
    {
        RwFree(geomList->geometries);
        geomList->geometries = (RpGeometry**)NULL;
    }

    RWRETURN(geomList);
}

static RwBool GeometryListFindGeometry(const rpGeometryList* geomList, const RpGeometry* geom, RwInt32* npIndex)
{
    RwInt32 i;

    RWFUNCTION("GeometryListFindGeometry");
    RWASSERT(geomList);
    RWASSERT(geom);

    for (i = 0; i < geomList->numGeoms; i++)
    {
        if (geomList->geometries[i] == geom)
        {
            if (npIndex)
                *npIndex = i;
            RWRETURN(TRUE);
        }
    }

    RWRETURN(FALSE);
}

static RwUInt32 GeometryListStreamGetSize(const rpGeometryList* geomList)
{
    RwUInt32 size;
    RwInt32 i;
    RpGeometry* geom;

    RWFUNCTION("GeometryListStreamGetSize");
    RWASSERT(geomList);

    size = sizeof(RwInt32) + rwCHUNKHEADERSIZE;

    for (i = 0; i < geomList->numGeoms; i++)
    {
        geom = geomList->geometries[i];

        size += RpGeometryStreamGetSize(geom) + rwCHUNKHEADERSIZE;
    }

    RWRETURN(size);
}

static rpGeometryList* GeometryListInitialize(rpGeometryList* geomList, RpClump* clump)
{
    RwInt32 numGeoms;
    RpGeometry** fppCur;
    RwLLLink* cur;
    RwLLLink* end;

    RWFUNCTION("GeometryListInitialize");
    RWASSERT(geomList);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);

    numGeoms = RpClumpGetNumAtomics(clump);
    if (numGeoms > 0)
    {
        geomList->geometries = (RpGeometry**)RwMalloc(sizeof(RpGeometry*) * numGeoms, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
        if (geomList->geometries == NULL)
        {
            RWERROR((E_RW_NOMEM, sizeof(RpGeometry*) * numGeoms));
            RWRETURN(NULL);
        }
    }
    else
    {
        geomList->geometries = (RpGeometry**)NULL;
    }
    geomList->numGeoms = 0;

    fppCur = geomList->geometries;
    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);
    while (cur != end)
    {
        RpAtomic* apAtom = rwLLLinkGetData(cur, RpAtomic, inClumpLink);
        RpGeometry* geom;

        geom = RpAtomicGetGeometry(apAtom);

        if (!GeometryListFindGeometry(geomList, geom, NULL))
        {
            RpGeometryAddRef(geom);
            *fppCur++ = geom;
            geomList->numGeoms++;
        }

        cur = rwLLLinkGetNext(cur);
    }

    RWRETURN(geomList);
}

static const rpGeometryList* GeometryListStreamWrite(const rpGeometryList* geomList, RwStream* stream)
{
    RwInt32 gl;
    RwInt32 i;

    RWFUNCTION("GeometryListStreamWrite");
    RWASSERT(geomList);
    RWASSERT(stream);

    if (!RwStreamWriteChunkHeader(stream, rwID_GEOMETRYLIST, GeometryListStreamGetSize(geomList)))
    {
        RWRETURN(NULL);
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(RwInt32)))
    {
        RWRETURN(NULL);
    }

    gl = geomList->numGeoms;

    RwMemLittleEndian32(&gl, sizeof(gl));

    if (!RwStreamWrite(stream, &gl, sizeof(gl)))
    {
        RWRETURN(NULL);
    }

    for (i = 0; i < geomList->numGeoms; i++)
    {
        RpGeometry* geom = geomList->geometries[i];

        if (!RpGeometryStreamWrite(geom, stream))
        {
            RWRETURN(NULL);
        }
    }

    RWRETURN(geomList);
}

static rpGeometryList* GeometryListStreamRead(RwStream* stream, rpGeometryList* geomList)
{
    RwInt32 gl;
    RwInt32 i;
    RwUInt32 size;
    RwUInt32 version;

    RWFUNCTION("GeometryListStreamRead");
    RWASSERT(stream);

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        RWRETURN(NULL);
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        if (RwStreamRead(stream, &gl, sizeof(gl)) != sizeof(gl))
        {
            RWRETURN(NULL);
        }

        RwMemNative32(&gl, sizeof(gl));

        geomList->numGeoms = 0;

        if (gl > 0)
        {
            geomList->geometries = (RpGeometry**)RwMalloc(sizeof(RpGeometry*) * gl, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
            if (geomList->geometries == NULL)
            {
                RWERROR((E_RW_NOMEM, sizeof(RpGeometry*) * gl));
                RWRETURN(NULL);
            }
        }
        else
        {
            geomList->geometries = (RpGeometry**)NULL;
        }

        for (i = 0; i < gl; i++)
        {
            if (!RwStreamFindChunk(stream, rwID_GEOMETRY, (RwUInt32*)NULL, &version))
            {
                GeometryListDeinitialize(geomList);
                RWRETURN(NULL);
            }

            if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
            {
                if (!(geomList->geometries[i] = RpGeometryStreamRead(stream)))
                {
                    GeometryListDeinitialize(geomList);
                    RWRETURN(NULL);
                }

                geomList->numGeoms++;
            }
            else
            {
                GeometryListDeinitialize(geomList);
                RWRETURN(NULL);
            }
        }

        RWASSERT(geomList->numGeoms == gl);
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        RWRETURN(NULL);
    }

    RWRETURN(geomList);
}

static void* ClumpInitCameraExt(void* object, RwInt32 offset, RwInt32 size)
{
    RpClumpCameraExt* cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(object);

    RWFUNCTION("ClumpInitCameraExt");
    RWASSERT(object);

    rwLLLinkInitialize(&cameraExt->inClumpLink);
    cameraExt->clump = (RpClump*)NULL;

    RWRETURN(object);
}

static void* ClumpDeInitCameraExt(void* object, RwInt32 offset, RwInt32 size)
{
#ifdef RWDEBUG
    RpClumpCameraExt* cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(object);
#endif

    RWFUNCTION("ClumpDeInitCameraExt");
    RWASSERT(object);

    RWASSERT(!rwLLLinkAttached(&cameraExt->inClumpLink));
    RWASSERT(!(cameraExt->clump));

    RWRETURN(object);
}

static void* ClumpInitLightExt(void* object, RwInt32 offset, RwInt32 size)
{
    RpClumpLightExt* lightExt = RPCLUMPLIGHTEXTFROMLIGHT(object);

    RWFUNCTION("ClumpInitLightExt");
    RWASSERT(object);

    rwLLLinkInitialize(&lightExt->inClumpLink);
    lightExt->clump = (RpClump*)NULL;

    RWRETURN(object);
}

static void* ClumpDeInitLightExt(void* object, RwInt32 offset, RwInt32 size)
{
#ifdef RWDEBUG
    RpClumpLightExt* lightExt = RPCLUMPLIGHTEXTFROMLIGHT(object);
#endif

    RWFUNCTION("ClumpDeInitLightExt");
    RWASSERT(object);

    RWASSERT(!rwLLLinkAttached(&(lightExt)->inClumpLink));
    RWASSERT(!(lightExt->clump));

    RWRETURN(object);
}

static RpLight* DestroyClumpLight(RpLight* light, void* data)
{
    const RpClumpLightExt* lightExt = RPCLUMPLIGHTEXTFROMCONSTLIGHT(light);

    RWFUNCTION("DestroyClumpLight");
    RWASSERT(light);
    RWASSERTISTYPE(light, rpLIGHT);

    RpClumpRemoveLight(lightExt->clump, light);
    RpLightDestroy(light);

    RWRETURN(light);
}

static RwCamera* DestroyClumpCamera(RwCamera* camera, void* data)
{
    const RpClumpCameraExt* cameraExt = RPCLUMPCAMERAEXTFROMCONSTCAMERA(camera);

    RWFUNCTION("DestroyClumpCamera");
    RWASSERT(camera);
    RWASSERTISTYPE(camera, rwCAMERA);

    RpClumpRemoveCamera(cameraExt->clump, camera);
    RwCameraDestroy(camera);

    RWRETURN(camera);
}

static RpLight* ClumpLightStreamWrite(RpLight* light, void* pData)
{
    RpClumpStreamWriteStatus* status = (RpClumpStreamWriteStatus*)pData;
    RwInt32 frameIndex;

    RWFUNCTION("ClumpLightStreamWrite");
    RWASSERT(light);
    RWASSERTISTYPE(light, rpLIGHT);
    RWASSERT(status);
    RWASSERT(status->fl.numFrames);
    RWASSERT(RpLightGetFrame(light));

    if (!_rwFrameListFindFrame(&status->fl, RpLightGetFrame(light), &frameIndex) ||
        !RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(frameIndex)) ||
        !RwStreamWriteInt32(status->stream, &frameIndex, sizeof(frameIndex)) ||
        !RpLightStreamWrite(light, status->stream))
    {
        status->success = FALSE;
        RWRETURN(NULL);
    }

    RWRETURN(light);
}

static RwCamera* ClumpCameraStreamWrite(RwCamera* camera, void* pData)
{
    RpClumpStreamWriteStatus* status = (RpClumpStreamWriteStatus*)pData;
    RwInt32 frameIndex;

    RWFUNCTION("ClumpCameraStreamWrite");
    RWASSERT(camera);
    RWASSERTISTYPE(camera, rwCAMERA);
    RWASSERT(status);
    RWASSERT(status->stream);
    RWASSERT(status->fl.numFrames);
    RWASSERT(RwCameraGetFrame(camera));

    if (!_rwFrameListFindFrame(&status->fl, RwCameraGetFrame(camera), &frameIndex) ||
        !RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(frameIndex)) ||
        !RwStreamWriteInt32(status->stream, &frameIndex, sizeof(frameIndex)) ||
        !RwCameraStreamWrite(camera, status->stream))
    {
        status->success = FALSE;
        RWRETURN(NULL);
    }

    RWRETURN(camera);
}

static RpLight* ClumpLightAddSize(RpLight* light, void* pData)
{
    RwUInt32* size = (RwUInt32*)pData;

    RWFUNCTION("ClumpLightAddSize");
    RWASSERT(light);
    RWASSERTISTYPE(light, rpLIGHT);
    RWASSERT(size);

    *size += sizeof(RwInt32) + rwCHUNKHEADERSIZE;

    *size += RpLightStreamGetSize(light) + rwCHUNKHEADERSIZE;

    RWRETURN(light);
}

static RwCamera* ClumpCameraAddSize(RwCamera* camera, void* pData)
{
    RwUInt32* size = (RwUInt32*)pData;

    RWFUNCTION("ClumpCameraAddSize");
    RWASSERT(camera);
    RWASSERTISTYPE(camera, rwCAMERA);
    RWASSERT(size);

    *size += sizeof(RwInt32) + rwCHUNKHEADERSIZE;

    *size += RwCameraStreamGetSize(camera) + rwCHUNKHEADERSIZE;

    RWRETURN(camera);
}

static RpClump* ClumpCallBack(RpClump* clump, void* data)
{
    RWFUNCTION("ClumpCallBack");
    RWASSERT(clump);

    RWRETURN(clump);
}

static RpAtomic* DestroyClumpAtomic(RpAtomic* atomic, void* data)
{
    RWFUNCTION("DestroyClumpAtomic");
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    RpAtomicDestroy(atomic);

    RWRETURN(atomic);
}

static RwUInt32 AtomicStreamGetSizeActual(RpAtomic* atomic)
{
    RwUInt32 size;

    RWFUNCTION("AtomicStreamGetSizeActual");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    size = sizeof(rpAtomicBinary);

    RWRETURN(size);
}

static RpAtomic* ClumpAtomicAddSize(RpAtomic* atomic, void* pData)
{
    RwUInt32* size = (RwUInt32*)pData;

    RWFUNCTION("ClumpAtomicAddSize");
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);
    RWASSERT(size);

    *size += rwCHUNKHEADERSIZE;

    *size += AtomicStreamGetSizeActual(atomic) + rwCHUNKHEADERSIZE;

    *size += _rwPluginRegistryGetSize(&atomicTKList, atomic) + rwCHUNKHEADERSIZE;

    RWRETURN(atomic);
}

static RwUInt32 ClumpAtomicStreamGetSize(RpAtomic* atomic)
{
    RwUInt32 size = 0;

    RWFUNCTION("ClumpAtomicStreamGetSize");
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    size += AtomicStreamGetSizeActual(atomic) + rwCHUNKHEADERSIZE;

    size += _rwPluginRegistryGetSize(&atomicTKList, atomic) + rwCHUNKHEADERSIZE;

    RWRETURN(size);
}

static RpAtomic* ClumpAtomicStreamWrite(RpAtomic* atomic, void* pData)
{
    RpClumpStreamWriteStatus* status = (RpClumpStreamWriteStatus*)pData;
    rpAtomicBinary a;

    RWFUNCTION("ClumpAtomicStreamWrite");
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);
    RWASSERT(status);

    if (status->gl.numGeoms == 0)
    {
        if (!RwStreamWriteChunkHeader(status->stream, rwID_ATOMIC, RpAtomicStreamGetSize(atomic)))
        {
            status->success = FALSE;
            RWRETURN(NULL);
        }
    }
    else
    {
        if (!RwStreamWriteChunkHeader(status->stream, rwID_ATOMIC, ClumpAtomicStreamGetSize(atomic)))
        {
            status->success = FALSE;
            RWRETURN(NULL);
        }
    }

    if (!RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(a)))
    {
        RWRETURN(NULL);
    }

    a.flags = RpAtomicGetFlags(atomic);
    a.unused = 0;

    if (status->fl.numFrames)
    {
        if (!_rwFrameListFindFrame(&status->fl, RpAtomicGetFrameMacro(atomic), &a.frameIndex))
        {
            status->success = FALSE;
            RWRETURN(NULL);
        }
    }

    if (status->gl.numGeoms)
    {
        if (!GeometryListFindGeometry(&status->gl, atomic->geometry, &a.geomIndex))
        {
            status->success = FALSE;
            RWRETURN(NULL);
        }
    }

    RwMemLittleEndian32(&a, sizeof(a));

    if (!RwStreamWrite(status->stream, &a, sizeof(a)))
    {
        status->success = FALSE;
        RWRETURN(NULL);
    }

    if (status->gl.numGeoms == 0)
    {
        if (!RpGeometryStreamWrite(atomic->geometry, status->stream))
        {
            status->success = FALSE;
            RWRETURN(NULL);
        }
    }

    if (!_rwPluginRegistryWriteDataChunks(&atomicTKList, status->stream, atomic))
    {
        status->success = FALSE;
        RWRETURN(NULL);
    }

    RWRETURN(atomic);
}

static RpAtomic* ClumpAtomicStreamRead(RwStream* stream, rwFrameList* fl, rpGeometryList* gl)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    RWFUNCTION("ClumpAtomicStreamRead");
    RWASSERT(stream);
    RWASSERT(fl);
    RWASSERT(gl);

    status = RwStreamFindChunk(stream, rwID_STRUCT, &size, &version);
    if (!status)
    {
        RWERROR((E_RW_READ));
        RWRETURN(NULL);
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RpAtomic* atom;
        rpAtomicBinary a;
        RpGeometry* geom;

        RWASSERT(size <= sizeof(a));
        memset(&a, 0, sizeof(a));

        status = (RwStreamRead(stream, &a, size) == size);
        if (!status)
        {
            RWERROR((E_RW_READ));
            RWRETURN(NULL);
        }
        RwMemNative32(&a, sizeof(a));

        atom = RpAtomicCreate();
        if (!atom)
        {
            RWRETURN(NULL);
        }

        RpAtomicSetFlags(atom, a.flags);
        if (fl->numFrames)
        {
            RpAtomicSetFrame(atom, fl->frames[a.frameIndex]);
        }

        if (gl->numGeoms)
        {
            RpAtomicSetGeometry(atom, gl->geometries[a.geomIndex], 0);
        }
        else
        {
            status = RwStreamFindChunk(stream, rwID_GEOMETRY, (RwUInt32*)NULL, &version);
            if (!status)
            {
                RpAtomicDestroy(atom);
                RWERROR((E_RW_READ));
                RWRETURN(NULL);
            }

            if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
            {
                geom = RpGeometryStreamRead(stream);
                status = (NULL != geom);
                if (!status)
                {
                    RpAtomicDestroy(atom);
                    RWERROR((E_RW_READ));
                    RWRETURN(NULL);
                }
            }
            else
            {
                RpAtomicDestroy(atom);
                RWERROR((E_RW_BADVERSION));
                RWRETURN(NULL);
            }
            RpAtomicSetGeometry(atom, geom, 0);

            RpGeometryDestroy(geom);
        }

        lastSeenRightsPluginId = 0;
        lastSeenExtraData = 0;

        status = (NULL != _rwPluginRegistryReadDataChunks(&atomicTKList, stream, atom));
        if (!status)
        {
            RWERROR((E_RW_READ));
            RWRETURN(NULL);
        }

        if (lastSeenRightsPluginId)
        {
            _rwPluginRegistryInvokeRights(&atomicTKList, lastSeenRightsPluginId, atom, lastSeenExtraData);
        }

        RWRETURN(atom);
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        RWRETURN(NULL);
    }
}

void _rpAtomicResyncInterpolatedSphere(RpAtomic* atomic)
{
    RpGeometry* geom;

    RWFUNCTION("_rpAtomicResyncInterpolatedSphere");
    RWASSERT(atomic);

    geom = atomic->geometry;
    if (geom)
    {
        RpInterpolator* interpolator = &atomic->interpolator;

        if ((interpolator->startMorphTarget == interpolator->endMorphTarget) ||
            (interpolator->startMorphTarget >= geom->numMorphTargets) ||
            (interpolator->endMorphTarget >= geom->numMorphTargets))
        {
            if ((interpolator->startMorphTarget >= geom->numMorphTargets) ||
                (interpolator->endMorphTarget >= geom->numMorphTargets))
            {
                RwSphereAssign(&atomic->boundingSphere, &geom->morphTarget[0].boundingSphere);
            }
            else
            {
                RwSphereAssign(&atomic->boundingSphere, &geom->morphTarget[interpolator->startMorphTarget].boundingSphere);
            }
        }
        else
        {
            RpMorphTarget* startMorphTarget = &geom->morphTarget[interpolator->startMorphTarget];
            RpMorphTarget* endMorphTarget = &geom->morphTarget[interpolator->endMorphTarget];
            RwReal scale = interpolator->recipTime * interpolator->position;

            atomic->boundingSphere.radius =
                (scale * (endMorphTarget->boundingSphere.radius - startMorphTarget->boundingSphere.radius)) + startMorphTarget->boundingSphere.radius;

            RwV3dSub(&atomic->boundingSphere.center, &endMorphTarget->boundingSphere.center, &startMorphTarget->boundingSphere.center);
            RwV3dScale(&atomic->boundingSphere.center, &atomic->boundingSphere.center, scale);
            RwV3dAdd(&atomic->boundingSphere.center, &atomic->boundingSphere.center, &startMorphTarget->boundingSphere.center);
        }

        interpolator->flags &= ~rpINTERPOLATORDIRTYSPHERE;

        rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);
    }

    RWRETURNVOID();
}

const RwSphere* RpAtomicGetWorldBoundingSphere(RpAtomic* atomic)
{
    RwMatrix* matrix;
    RwFrame* frame = RpAtomicGetFrameMacro(atomic);

    RWFUNCTION("RpAtomicGetWorldBoundingSphere");
    RWASSERT(atomic);

    if (atomic->interpolator.flags & rpINTERPOLATORDIRTYSPHERE)
    {
        _rpAtomicResyncInterpolatedSphere(atomic);
    }

    if (RwFrameDirty(frame) || rwObjectTestPrivateFlags(atomic, rpATOMICPRIVATEWORLDBOUNDDIRTY))
    {
        matrix = RwFrameGetLTM(frame);
        RwV3dTransformPoint(&atomic->worldBoundingSphere.center, &atomic->boundingSphere.center, matrix);

        if ((rwMatrixGetFlags(matrix) & rwMATRIXTYPEMASK) != rwMATRIXTYPEORTHONORMAL)
        {
            RwReal atomicXScale2;
            RwReal atomicYScale2;
            RwReal atomicZScale2;
            RwReal atomicScale;
            RwReal atomicScale2;
            RwV3d* right = RwMatrixGetRight(matrix);
            RwV3d* up = RwMatrixGetUp(matrix);
            RwV3d* at = RwMatrixGetAt(matrix);

            atomicXScale2 = RwV3dDotProduct(right, right);
            atomicYScale2 = RwV3dDotProduct(up, up);
            atomicZScale2 = RwV3dDotProduct(at, at);

            atomicScale2 = RwRealMax2(atomicXScale2, RwRealMax2(atomicYScale2, atomicZScale2));

            rwSqrt(&atomicScale, atomicScale2);

            atomic->worldBoundingSphere.radius = atomic->boundingSphere.radius * atomicScale;
        }
        else
        {
            atomic->worldBoundingSphere.radius = atomic->boundingSphere.radius;
        }

        rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) & ~rpATOMICPRIVATEWORLDBOUNDDIRTY);
    }

    RWRETURN(&atomic->worldBoundingSphere);
}

void* _rpClumpClose(void* instance, RwInt32 offset, RwInt32 size)
{
    RWFUNCTION("_rpClumpClose");

    RwFreeListForAllUsed(RWCLUMPGLOBAL(clumpFreeList), ClumpTidyDestroyClump, NULL);
    RwFreeListForAllUsed(RWCLUMPGLOBAL(atomicFreeList), ClumpTidyDestroyAtomic, NULL);

    RwFreeListDestroy(RWCLUMPGLOBAL(atomicFreeList));
    RwFreeListDestroy(RWCLUMPGLOBAL(clumpFreeList));
    RWCLUMPGLOBAL(atomicFreeList) = (RwFreeList*)NULL;
    RWCLUMPGLOBAL(clumpFreeList) = (RwFreeList*)NULL;

    clumpModule.numInstances--;

    RWRETURN(instance);
}

static RwInt32 _rpAtomicFreeListBlockSize = 128;
static RwInt32 _rpAtomicFreeListPreallocBlocks = 1;
static RwFreeList _rpAtomicFreeList;

static RwInt32 _rpClumpFreeListBlockSize = 128;
static RwInt32 _rpClumpFreeListPreallocBlocks = 1;
static RwFreeList _rpClumpFreeList;

void* _rpClumpOpen(void* instance, RwInt32 offset, RwInt32 size)
{
    RWFUNCTION("_rpClumpOpen");

    clumpModule.globalsOffset = offset;

    // BUG: the two memory hints are swapped
    RWCLUMPGLOBAL(atomicFreeList) = RwFreeListCreateAndPreallocateSpace(atomicTKList.sizeOfStruct, _rpAtomicFreeListBlockSize, sizeof(RwUInt32),
        _rpAtomicFreeListPreallocBlocks, &_rpAtomicFreeList, rwMEMHINTDUR_GLOBAL | rwID_CLUMP);
    if (RWCLUMPGLOBAL(atomicFreeList))
    {
        RWCLUMPGLOBAL(clumpFreeList) = RwFreeListCreateAndPreallocateSpace(clumpTKList.sizeOfStruct, _rpClumpFreeListBlockSize, sizeof(RwUInt32),
            _rpClumpFreeListPreallocBlocks, &_rpClumpFreeList, rwMEMHINTDUR_GLOBAL | rwID_ATOMIC);
        if (RWCLUMPGLOBAL(clumpFreeList))
        {
            clumpModule.numInstances++;

            RWRETURN(instance);
        }

        RwFreeListDestroy(RWCLUMPGLOBAL(atomicFreeList));
        RWCLUMPGLOBAL(atomicFreeList) = (RwFreeList*)NULL;
    }

    RWRETURN(NULL);
}

RwBool _rpClumpRegisterExtensions(void)
{
    RWFUNCTION("_rpClumpRegisterExtensions");

    _rpClumpCameraExtOffset = RwCameraRegisterPlugin(sizeof(RpClumpCameraExt), rwID_CLUMP, ClumpInitCameraExt, ClumpDeInitCameraExt, NULL);
    if (_rpClumpCameraExtOffset < 0)
    {
        RWRETURN(FALSE);
    }

    _rpClumpLightExtOffset = RpLightRegisterPlugin(sizeof(RpClumpLightExt), rwID_CLUMP, ClumpInitLightExt, ClumpDeInitLightExt, NULL);
    if (_rpClumpLightExtOffset < 0)
    {
        RWRETURN(FALSE);
    }

    RWRETURN(TRUE);
}

RwInt32 RpClumpGetNumAtomics(RpClump* clump)
{
    RwInt32 nNumAtomics = 0;

    RWFUNCTION("RpClumpGetNumAtomics");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);

    RpClumpForAllAtomics(clump, CountAtomic, (void*)&nNumAtomics);
    RWRETURN(nNumAtomics);
}

RwInt32 RpClumpGetNumLights(RpClump* clump)
{
    RwInt32 nNumLights = 0;

    RWFUNCTION("RpClumpGetNumLights");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);

    RpClumpForAllLights(clump, CountLight, (void*)&nNumLights);
    RWRETURN(nNumLights);
}

RwInt32 RpClumpGetNumCameras(RpClump* clump)
{
    RwInt32 nNumCameras = 0;

    RWFUNCTION("RpClumpGetNumCameras");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);

    RpClumpForAllCameras(clump, CountCamera, (void*)&nNumCameras);
    RWRETURN(nNumCameras);
}

#ifdef RWDEBUG
DECOMP_FORCEACTIVE("position", "radius >= 0.0f")
#endif

#if (defined(RWDEBUG) || defined(RWSUPPRESSINLINE))
RpAtomic* RpAtomicRender(RpAtomic* atomic)
{
    RWFUNCTION("RpAtomicRender");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    if (RpAtomicRenderMacro(atomic))
    {
        RWRETURN(atomic);
    }

    RWRETURN(NULL);
}
#endif

RpClump* RpClumpForAllAtomics(RpClump* clump, RpAtomicCallBack callback, void* pData)
{
    RwLLLink* cur;
    RwLLLink* end;

    RWFUNCTION("RpClumpForAllAtomics");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERT(callback);
    RWASSERTISTYPE(clump, rpCLUMP);

    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);
    while (cur != end)
    {
        RwLLLink* next;
        RpAtomic* atomic = rwLLLinkGetData(cur, RpAtomic, inClumpLink);

        RWASSERTISTYPE(atomic, rpATOMIC);

        next = rwLLLinkGetNext(cur);

        if (!callback(atomic, pData))
        {
            RWRETURN(clump);
        }

        cur = next;
    }

    RWRETURN(clump);
}

RpClump* RpClumpForAllCameras(RpClump* clump, RwCameraCallBack callback, void* pData)
{
    RwLLLink* cur;
    RwLLLink* end;

    RWFUNCTION("RpClumpForAllCameras");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERT(callback);
    RWASSERTISTYPE(clump, rpCLUMP);

    cur = rwLinkListGetFirstLLLink(&clump->cameraList);
    end = rwLinkListGetTerminator(&clump->cameraList);
    while (cur != end)
    {
        RwLLLink* next;
        RwCamera* camera = RPCAMERAFROMCLUMPLINK(cur);

        RWASSERTISTYPE(camera, rwCAMERA);

        next = rwLLLinkGetNext(cur);

        if (!callback(camera, pData))
        {
            RWRETURN(clump);
        }

        cur = next;
    }

    RWRETURN(clump);
}

RpClump* RpClumpForAllLights(RpClump* clump, RpLightCallBack callback, void* pData)
{
    RwLLLink* cur;
    RwLLLink* end;

    RWFUNCTION("RpClumpForAllLights");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERT(callback);
    RWASSERTISTYPE(clump, rpCLUMP);

    cur = rwLinkListGetFirstLLLink(&clump->lightList);
    end = rwLinkListGetTerminator(&clump->lightList);
    while (cur != end)
    {
        RwLLLink* next;
        RpLight* light = RPLIGHTFROMCLUMPLINK(cur);

        RWASSERTISTYPE(light, rpLIGHT);

        next = rwLLLinkGetNext(cur);

        if (!callback(light, pData))
        {
            RWRETURN(clump);
        }

        cur = next;
    }

    RWRETURN(clump);
}

RpAtomic* RpAtomicCreate(void)
{
    RpAtomic* atomic;

    RWFUNCTION("RpAtomicCreate");
    RWASSERT(clumpModule.numInstances);

    RWASSERT(RWCLUMPGLOBAL(atomicFreeList));
    atomic = (RpAtomic*)RwFreeListAlloc(RWCLUMPGLOBAL(atomicFreeList), rwMEMHINTDUR_EVENT | rwID_ATOMIC);
    if (!atomic)
    {
        RWRETURN(NULL);
    }

    rwObjectHasFrameInitialize(atomic, rpATOMIC, 0, AtomicSync);

    atomic->repEntry = (RwResEntry*)NULL;

    RpAtomicSetFlags(atomic, rpATOMICCOLLISIONTEST | rpATOMICRENDER);
    rwObjectSetPrivateFlags(atomic, rpATOMICPRIVATEWORLDBOUNDDIRTY);

    RpAtomicSetFrame(atomic, (RwFrame*)NULL);

    atomic->geometry = (RpGeometry*)NULL;

    atomic->boundingSphere.radius = 0.0f;
    atomic->boundingSphere.center.x = 0.0f;
    atomic->boundingSphere.center.y = 0.0f;
    atomic->boundingSphere.center.z = 0.0f;

    atomic->worldBoundingSphere.radius = 0.0f;
    atomic->worldBoundingSphere.center.x = 0.0f;
    atomic->worldBoundingSphere.center.y = 0.0f;
    atomic->worldBoundingSphere.center.z = 0.0f;

    RpAtomicSetRenderCallBack(atomic, AtomicDefaultRenderCallBack);

    atomic->interpolator.startMorphTarget = 0;
    atomic->interpolator.endMorphTarget = 0;
    atomic->interpolator.time = 1.0f;
    atomic->interpolator.recipTime = 1.0f;
    atomic->interpolator.position = 0.0f;
    atomic->interpolator.flags = rpINTERPOLATORDIRTYINSTANCE | rpINTERPOLATORDIRTYSPHERE;

    rwLLLinkInitialize(&atomic->inClumpLink);
    atomic->clump = (RpClump*)NULL;

    atomic->pipeline = (RxPipeline*)NULL;

    rwLinkListInitialize(&atomic->llWorldSectorsInAtomic);

    _rwPluginRegistryInitObject(&atomicTKList, atomic);

    RWRETURN(atomic);
}

#ifdef RWDEBUG
DECOMP_FORCEACTIVE("interpolator", "morphTarget >= 0")
#endif

RpAtomic* RpAtomicSetGeometry(RpAtomic* atomic, RpGeometry* geometry, RwUInt32 flags)
{
    RWFUNCTION("RpAtomicSetGeometry");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    if (geometry != atomic->geometry)
    {
        if (geometry)
        {
            RpGeometryAddRef(geometry);
        }

        if (atomic->geometry)
        {
            RpGeometryDestroy(atomic->geometry);
        }

        atomic->geometry = geometry;

        if (!(flags & rpATOMICSAMEBOUNDINGSPHERE))
        {
            RwFrame* frame;

            if (geometry)
            {
                RwSphereAssign(&atomic->boundingSphere, &geometry->morphTarget[0].boundingSphere);
            }

            frame = RpAtomicGetFrameMacro(atomic);
            if (frame && RpAtomicGetWorld(atomic))
            {
                RwFrameUpdateObjects(frame);
            }
        }
    }

    RWRETURN(atomic);
}

#if (defined(RWDEBUG) || defined(RWSUPPRESSINLINE))
RpGeometry* RpAtomicGetGeometry(const RpAtomic* atomic)
{
    RWFUNCTION("RpAtomicGetGeometry");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    RWRETURN(RpAtomicGetGeometryMacro(atomic));
}
#endif

RwBool RpAtomicDestroy(RpAtomic* atomic)
{
    RWFUNCTION("RpAtomicDestroy");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    _rwPluginRegistryDeInitObject(&atomicTKList, atomic);

    if (atomic->repEntry)
    {
        RwResourcesFreeResEntry(atomic->repEntry);
    }

    RpAtomicSetGeometry(atomic, (RpGeometry*)NULL, 0);

    rwObjectHasFrameReleaseFrame(atomic);

    RwFreeListFree(RWCLUMPGLOBAL(atomicFreeList), atomic);

    RWRETURN(TRUE);
}

#if (defined(RWDEBUG) || defined(RWSUPPRESSINLINE))
void RpAtomicSetRenderCallBack(RpAtomic* atomic, RpAtomicCallBackRender callback)
{
    RWFUNCTION("RpAtomicSetRenderCallBack");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    RpAtomicSetRenderCallBackMacro(atomic, callback);

    RWRETURNVOID();
}

RpAtomicCallBackRender RpAtomicGetRenderCallBack(const RpAtomic* atomic)
{
    RWFUNCTION("RpAtomicGetRenderCallBack");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    RWRETURN(RpAtomicGetRenderCallBackMacro(atomic));
}

RpClump* RpAtomicGetClump(const RpAtomic* atomic)
{
    RWFUNCTION("RpAtomicGetClump");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    RWRETURN(RpAtomicGetClumpMacro(atomic));
}

RwSphere* RpAtomicGetBoundingSphere(RpAtomic* atomic)
{
    RWFUNCTION("RpAtomicGetBoundingSphere");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    if (atomic->interpolator.flags & rpINTERPOLATORDIRTYSPHERE)
    {
        _rpAtomicResyncInterpolatedSphere(atomic);
    }

    RWRETURN(&atomic->boundingSphere);
}
#endif

RpClump* RpClumpSetCallBack(RpClump* clump, RpClumpCallBack callback)
{
    RWFUNCTION("RpClumpSetCallBack");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);

    if (callback)
    {
        clump->callback = callback;
    }
    else
    {
        clump->callback = ClumpCallBack;
    }

    RWRETURN(clump);
}

RpClump* RpClumpCreate(void)
{
    RpClump* clump;

    RWFUNCTION("RpClumpCreate");
    RWASSERT(clumpModule.numInstances);

    RWASSERT(RWCLUMPGLOBAL(clumpFreeList));
    clump = (RpClump*)RwFreeListAlloc(RWCLUMPGLOBAL(clumpFreeList), rwMEMHINTDUR_EVENT | rwID_CLUMP);
    if (!clump)
    {
        RWRETURN(clump);
    }

    rwObjectInitialize(clump, rpCLUMP, 0);
    RpClumpSetFrame(clump, (RwFrame*)NULL);

    rwLinkListInitialize(&clump->atomicList);
    rwLinkListInitialize(&clump->lightList);
    rwLinkListInitialize(&clump->cameraList);

    rwLLLinkInitialize(&clump->inWorldLink);

    RpClumpSetCallBack(clump, (RpClumpCallBack)NULL);

    _rwPluginRegistryInitObject(&clumpTKList, clump);

    RWRETURN(clump);
}

RwBool RpClumpDestroy(RpClump* clump)
{
    RwFrame* frame;

    RWFUNCTION("RpClumpDestroy");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);

    _rwPluginRegistryDeInitObject(&clumpTKList, clump);

    RpClumpForAllAtomics(clump, DestroyClumpAtomic, NULL);
    RpClumpForAllLights(clump, DestroyClumpLight, NULL);
    RpClumpForAllCameras(clump, DestroyClumpCamera, NULL);

    frame = RpClumpGetFrame(clump);
    if (frame)
    {
        RwFrameDestroyHierarchy(frame);
    }

    RwFreeListFree(RWCLUMPGLOBAL(clumpFreeList), clump);

    RWRETURN(TRUE);
}

RpClump* RpClumpAddAtomic(RpClump* clump, RpAtomic* atomic)
{
    RWFUNCTION("RpClumpAddAtomic");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    rwLinkListAddLLLink(&clump->atomicList, &atomic->inClumpLink);
    atomic->clump = clump;

    RWRETURN(clump);
}

RpClump* RpClumpRemoveAtomic(RpClump* clump, RpAtomic* atomic)
{
    RWFUNCTION("RpClumpRemoveAtomic");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    rwLinkListRemoveLLLink(&atomic->inClumpLink);
    atomic->clump = (RpClump*)NULL;

    RWRETURN(clump);
}

RpClump* RpClumpAddLight(RpClump* clump, RpLight* light)
{
    RpClumpLightExt* lightExt = RPCLUMPLIGHTEXTFROMLIGHT(light);

    RWFUNCTION("RpClumpAddLight");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);
    RWASSERT(light);
    RWASSERTISTYPE(light, rpLIGHT);

    rwLinkListAddLLLink(&clump->lightList, &lightExt->inClumpLink);
    lightExt->clump = clump;

    RWRETURN(clump);
}

RpClump* RpClumpRemoveLight(RpClump* clump, RpLight* light)
{
    RpClumpLightExt* lightExt = RPCLUMPLIGHTEXTFROMLIGHT(light);

    RWFUNCTION("RpClumpRemoveLight");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);
    RWASSERT(light);
    RWASSERTISTYPE(light, rpLIGHT);

    rwLinkListRemoveLLLink(&lightExt->inClumpLink);
    rwLLLinkInitialize(&lightExt->inClumpLink);
    lightExt->clump = (RpClump*)NULL;

    RWRETURN(clump);
}

RpClump* RpClumpAddCamera(RpClump* clump, RwCamera* camera)
{
    RpClumpCameraExt* cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(camera);

    RWFUNCTION("RpClumpAddCamera");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);
    RWASSERT(camera);
    RWASSERTISTYPE(camera, rwCAMERA);

    rwLinkListAddLLLink(&clump->cameraList, &cameraExt->inClumpLink);
    cameraExt->clump = clump;

    RWRETURN(clump);
}

RpClump* RpClumpRemoveCamera(RpClump* clump, RwCamera* camera)
{
    RpClumpCameraExt* cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(camera);

    RWFUNCTION("RpClumpRemoveCamera");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);
    RWASSERT(camera);
    RWASSERTISTYPE(camera, rwCAMERA);

    rwLinkListRemoveLLLink(&cameraExt->inClumpLink);
    rwLLLinkInitialize(&cameraExt->inClumpLink);
    cameraExt->clump = (RpClump*)NULL;

    RWRETURN(clump);
}

RwUInt32 RpAtomicStreamGetSize(RpAtomic* atomic)
{
    RwUInt32 size;

    RWFUNCTION("RpAtomicStreamGetSize");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    size = AtomicStreamGetSizeActual(atomic) + rwCHUNKHEADERSIZE;

    size += RpGeometryStreamGetSize(atomic->geometry) + rwCHUNKHEADERSIZE;

    size += _rwPluginRegistryGetSize(&atomicTKList, atomic) + rwCHUNKHEADERSIZE;

    RWRETURN(size);
}

RwUInt32 RpClumpStreamGetSize(RpClump* clump)
{
    RwUInt32 size;
    rwFrameList fl;
    rpGeometryList gl;

    RWFUNCTION("RpClumpStreamGetSize");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);

    size = sizeof(RpClumpChunkInfo) + rwCHUNKHEADERSIZE;

    if (!_rwFrameListInitialize(&fl, RpClumpGetFrame(clump)))
    {
        RWRETURN(0);
    }
    size += _rwFrameListStreamGetSize(&fl) + rwCHUNKHEADERSIZE;
    _rwFrameListDeinitialize(&fl);

    gl.numGeoms = 0;

    if (!GeometryListInitialize(&gl, clump))
    {
        RWRETURN(0);
    }
    size += GeometryListStreamGetSize(&gl) + rwCHUNKHEADERSIZE;
    GeometryListDeinitialize(&gl);

    RpClumpForAllAtomics(clump, ClumpAtomicAddSize, (void*)&size);
    RpClumpForAllLights(clump, ClumpLightAddSize, (void*)&size);
    RpClumpForAllCameras(clump, ClumpCameraAddSize, (void*)&size);

    size += _rwPluginRegistryGetSize(&clumpTKList, clump) + rwCHUNKHEADERSIZE;

    RWRETURN(size);
}

RpAtomic* RpAtomicStreamWrite(RpAtomic* atomic, RwStream* stream)
{
    RpClumpStreamWriteStatus status;

    RWFUNCTION("RpAtomicStreamWrite");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);
    RWASSERT(stream);

    status.success = TRUE;
    status.stream = stream;
    status.fl.numFrames = 0;
    status.gl.numGeoms = 0;

    RWRETURN(ClumpAtomicStreamWrite(atomic, &status));
}

RpClump* RpClumpStreamWrite(RpClump* clump, RwStream* stream)
{
    RpClumpChunkInfo cl;
    RpClumpStreamWriteStatus streamStatus;

    RWFUNCTION("RpClumpStreamWrite");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);
    RWASSERT(stream);

    if (!RwStreamWriteChunkHeader(stream, rwID_CLUMP, RpClumpStreamGetSize(clump)))
    {
        RWRETURN(NULL);
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(cl)))
    {
        RWRETURN(NULL);
    }

    cl.numAtomics = RpClumpGetNumAtomics(clump);
    cl.numLights = RpClumpGetNumLights(clump);
    cl.numCameras = RpClumpGetNumCameras(clump);

    RwMemLittleEndian32(&cl, sizeof(cl));

    if (!RwStreamWrite(stream, &cl, sizeof(cl)))
    {
        RWRETURN(NULL);
    }

    if (!_rwFrameListInitialize(&streamStatus.fl, RpClumpGetFrame(clump)))
    {
        RWRETURN(NULL);
    }

    if (!_rwFrameListStreamWrite(&streamStatus.fl, stream))
    {
        _rwFrameListDeinitialize(&streamStatus.fl);
        RWRETURN(NULL);
    }

    streamStatus.gl.numGeoms = 0;

    if (!GeometryListInitialize(&streamStatus.gl, clump))
    {
        RWRETURN(NULL);
    }

    if (!GeometryListStreamWrite(&streamStatus.gl, stream))
    {
        GeometryListDeinitialize(&streamStatus.gl);
        RWRETURN(NULL);
    }

    streamStatus.success = TRUE;
    streamStatus.stream = stream;

    RpClumpForAllAtomics(clump, ClumpAtomicStreamWrite, (void*)&streamStatus);

    if ((cl.numLights > 0) && streamStatus.success)
    {
        RpClumpForAllLights(clump, ClumpLightStreamWrite, (void*)&streamStatus);
    }

    if ((cl.numCameras > 0) && streamStatus.success)
    {
        RpClumpForAllCameras(clump, ClumpCameraStreamWrite, (void*)&streamStatus);
    }

    GeometryListDeinitialize(&streamStatus.gl);

    _rwFrameListDeinitialize(&streamStatus.fl);

    if (!streamStatus.success)
    {
        RWRETURN(NULL);
    }

    if (!_rwPluginRegistryWriteDataChunks(&clumpTKList, stream, clump))
    {
        RWRETURN(NULL);
    }

    RWRETURN(clump);
}

RpAtomic* RpAtomicStreamRead(RwStream* stream)
{
    rwFrameList fl;
    rpGeometryList gl;

    RWFUNCTION("RpAtomicStreamRead");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(stream);

    fl.numFrames = 0;
    gl.numGeoms = 0;

    RWRETURN(ClumpAtomicStreamRead(stream, &fl, &gl));
}

RpClump* RpClumpStreamRead(RwStream* stream)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    RWFUNCTION("RpClumpStreamRead");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(stream);

    status = RwStreamFindChunk(stream, rwID_STRUCT, &size, &version);
    if (!status)
    {
        RWERROR((E_RW_READ));
        RWRETURN(NULL);
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RpClump* clump;
        RpAtomic* atom;
        RpClumpChunkInfo cl;
        rwFrameList fl;
        rpGeometryList gl;
        RwInt32 i;
        RwUInt32 chunkversion;

        status = (sizeof(cl) == RwStreamRead(stream, &cl, sizeof(cl)));
        if (!status)
        {
            RWERROR((E_RW_READ));
            RWRETURN(NULL);
        }
        RwMemNative32(&cl, sizeof(cl));

        clump = RpClumpCreate();
        if (!clump)
        {
            RWRETURN(NULL);
        }

        status = RwStreamFindChunk(stream, rwID_FRAMELIST, (RwUInt32*)NULL, &chunkversion);
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            RWRETURN(NULL);
        }

        status = (NULL != _rwFrameListStreamRead(stream, &fl));
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            RWRETURN(NULL);
        }

        RpClumpSetFrame(clump, fl.frames[0]);

        status = RwStreamFindChunk(stream, rwID_GEOMETRYLIST, (RwUInt32*)NULL, &chunkversion);
        if (!status)
        {
            _rwFrameListDeinitialize(&fl);
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            RWRETURN(NULL);
        }

        status = (NULL != GeometryListStreamRead(stream, &gl));
        if (!status)
        {
            _rwFrameListDeinitialize(&fl);
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            RWRETURN(NULL);
        }

        for (i = 0; i < cl.numAtomics; i++)
        {
            status = RwStreamFindChunk(stream, rwID_ATOMIC, (RwUInt32*)NULL, &version);
            if (status)
            {
                atom = ClumpAtomicStreamRead(stream, &fl, &gl);
                status = (NULL != atom);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                RWRETURN(NULL);
            }

            RpClumpAddAtomic(clump, atom);
        }

        for (i = 0; i < cl.numLights; i++)
        {
            RpLight* light;
            RwInt32 frameIndex;

            status = RwStreamFindChunk(stream, rwID_STRUCT, (RwUInt32*)NULL, (RwUInt32*)NULL) &&
                RwStreamReadInt32(stream, &frameIndex, sizeof(frameIndex));

            if (status)
            {
                status = RwStreamFindChunk(stream, rwID_LIGHT, (RwUInt32*)NULL, (RwUInt32*)NULL);
            }

            if (status)
            {
                light = RpLightStreamRead(stream);
                status = (light != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                RWRETURN(NULL);
            }

            RpLightSetFrame(light, fl.frames[frameIndex]);
            RpClumpAddLight(clump, light);
        }

        for (i = 0; i < cl.numCameras; i++)
        {
            RwCamera* camera;
            RwInt32 frameIndex;

            status = RwStreamFindChunk(stream, rwID_STRUCT, (RwUInt32*)NULL, (RwUInt32*)NULL) &&
                RwStreamReadInt32(stream, &frameIndex, sizeof(frameIndex));

            if (status)
            {
                status = RwStreamFindChunk(stream, rwID_CAMERA, (RwUInt32*)NULL, (RwUInt32*)NULL);
            }

            if (status)
            {
                camera = RwCameraStreamRead(stream);
                status = (camera != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                RWRETURN(NULL);
            }

            RwCameraSetFrame(camera, fl.frames[frameIndex]);
            RpClumpAddCamera(clump, camera);
        }

        GeometryListDeinitialize(&gl);

        _rwFrameListDeinitialize(&fl);

        status = (NULL != _rwPluginRegistryReadDataChunks(&clumpTKList, stream, clump));
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            RWRETURN(NULL);
        }

        RWRETURN(clump);
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        RWRETURN(NULL);
    }
}

#ifdef RWDEBUG
DECOMP_FORCEACTIVE("clumpChunkInfo", "size == readSize")
#endif

RwInt32 RpAtomicRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    RWFUNCTION("RpAtomicRegisterPlugin");
    RWASSERT(!clumpModule.numInstances);
    RWASSERT(size >= 0);

    plug = _rwPluginRegistryAddPlugin(&atomicTKList, size, pluginID, constructCB, destructCB, copyCB);
    RWRETURN(plug);
}

RwInt32 RpClumpRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    RWFUNCTION("RpClumpRegisterPlugin");
    RWASSERT(!clumpModule.numInstances);
    RWASSERT(size >= 0);

    plug = _rwPluginRegistryAddPlugin(&clumpTKList, size, pluginID, constructCB, destructCB, copyCB);
    RWRETURN(plug);
}

RwInt32 RpAtomicRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    RWFUNCTION("RpAtomicRegisterPluginStream");
    RWASSERT(readCB);
    RWASSERT(writeCB);
    RWASSERT(getSizeCB);

    plug = _rwPluginRegistryAddPluginStream(&atomicTKList, pluginID, readCB, writeCB, getSizeCB);
    RWRETURN(plug);
}

RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    RWFUNCTION("RpAtomicSetStreamAlwaysCallBack");
    RWASSERT(alwaysCB);

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&atomicTKList, pluginID, alwaysCB);
    RWRETURN(plug);
}

RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB)
{
    RwInt32 plug;

    RWFUNCTION("RpAtomicSetStreamRightsCallBack");
    RWASSERT(rightsCB);

    plug = _rwPluginRegistryAddPlgnStrmRightsCB(&atomicTKList, pluginID, rightsCB);
    RWRETURN(plug);
}

RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    RWFUNCTION("RpAtomicGetPluginOffset");

    offset = _rwPluginRegistryGetPluginOffset(&atomicTKList, pluginID);
    RWRETURN(offset);
}

#if (defined(RWDEBUG) || defined(RWSUPPRESSINLINE))
RwFrame* RpAtomicGetFrame(const RpAtomic* atomic)
{
    RwFrame* frameRet;

    RWFUNCTION("RpAtomicGetFrame");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    frameRet = RpAtomicGetFrameMacro(atomic);
    RWRETURN(frameRet);
}
#endif

RpAtomic* RpAtomicSetFrame(RpAtomic* atomic, RwFrame* frame)
{
    RWFUNCTION("RpAtomicSetFrame");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    rwObjectHasFrameSetFrame(atomic, frame);

    rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);

    RWRETURN(atomic);
}

#if (defined(RWDEBUG) || defined(RWSUPPRESSINLINE))
RpClump* RpClumpSetFrame(RpClump* clump, RwFrame* frame)
{
    RWFUNCTION("RpClumpSetFrame");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);

    if (frame)
    {
        RWASSERTISTYPE(frame, rwFRAME);
    }

    RWRETURN(RpClumpSetFrameMacro(clump, frame));
}

RwFrame* RpClumpGetFrame(const RpClump* clump)
{
    RWFUNCTION("RpClumpGetFrame");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(clump);
    RWASSERTISTYPE(clump, rpCLUMP);

    RWRETURN(RpClumpGetFrameMacro(clump));
}

RpAtomic* RpAtomicSetFlags(RpAtomic* atomic, RwUInt32 flags)
{
    RWFUNCTION("RpAtomicSetFlags");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    rwObjectSetFlags(atomic, flags);

    RWRETURN(atomic);
}

RwUInt32 RpAtomicGetFlags(const RpAtomic* atomic)
{
    RWFUNCTION("RpAtomicGetFlags");
    RWASSERT(clumpModule.numInstances);
    RWASSERT(atomic);
    RWASSERTISTYPE(atomic, rpATOMIC);

    RWRETURN(RpAtomicGetFlagsMacro(atomic));
}
#endif

#ifdef RWDEBUG
DECOMP_FORCEACTIVE("geometry")
#endif
