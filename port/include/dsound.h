/* <dsound.h> for the Linux build: DirectSound 8 as the sound layer uses it (nusound.cpp), method
 * order as in the DirectX SDK's dsound.h. The shim (port/shim/dsound.c) answers
 * DirectSoundCreate8; the mixer behind it is docs/linux.md 2.4's. */
#ifndef BH_PORT_DSOUND_H
#define BH_PORT_DSOUND_H

#include <windows.h>
#include <mmsystem.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef float D3DVALUE;
#ifndef D3DVECTOR_DEFINED
#define D3DVECTOR_DEFINED
typedef struct _D3DVECTOR {
    float x;
    float y;
    float z;
} D3DVECTOR;
#endif

typedef struct _DSCAPS {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwMinSecondarySampleRate;
    DWORD dwMaxSecondarySampleRate;
    DWORD dwPrimaryBuffers;
    DWORD dwMaxHwMixingAllBuffers;
    DWORD dwMaxHwMixingStaticBuffers;
    DWORD dwMaxHwMixingStreamingBuffers;
    DWORD dwFreeHwMixingAllBuffers;
    DWORD dwFreeHwMixingStaticBuffers;
    DWORD dwFreeHwMixingStreamingBuffers;
    DWORD dwMaxHw3DAllBuffers;
    DWORD dwMaxHw3DStaticBuffers;
    DWORD dwMaxHw3DStreamingBuffers;
    DWORD dwFreeHw3DAllBuffers;
    DWORD dwFreeHw3DStaticBuffers;
    DWORD dwFreeHw3DStreamingBuffers;
    DWORD dwTotalHwMemBytes;
    DWORD dwFreeHwMemBytes;
    DWORD dwMaxContigFreeHwMemBytes;
    DWORD dwUnlockTransferRateHwBuffers;
    DWORD dwPlayCpuOverheadSwBuffers;
    DWORD dwReserved1;
    DWORD dwReserved2;
} DSCAPS, *LPDSCAPS;

typedef struct _DSBCAPS {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwUnlockTransferRate;
    DWORD dwPlayCpuOverhead;
} DSBCAPS, *LPDSBCAPS;

typedef struct _DSBUFFERDESC {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwReserved;
    LPWAVEFORMATEX lpwfxFormat;
    GUID guid3DAlgorithm;
} DSBUFFERDESC, *LPDSBUFFERDESC;
typedef const DSBUFFERDESC *LPCDSBUFFERDESC;

typedef struct _DSBPOSITIONNOTIFY {
    DWORD dwOffset;
    HANDLE hEventNotify;
} DSBPOSITIONNOTIFY, *LPDSBPOSITIONNOTIFY;
typedef const DSBPOSITIONNOTIFY *LPCDSBPOSITIONNOTIFY;

typedef struct _DS3DBUFFER DS3DBUFFER, *LPDS3DBUFFER;
typedef const DS3DBUFFER *LPCDS3DBUFFER;
typedef struct _DS3DLISTENER DS3DLISTENER, *LPDS3DLISTENER;
typedef const DS3DLISTENER *LPCDS3DLISTENER;
typedef struct _DSEFFECTDESC DSEFFECTDESC, *LPDSEFFECTDESC;

#define DS_OK S_OK
#define _FACDS 0x878
#define MAKE_DSHRESULT(code) MAKE_HRESULT(1, _FACDS, code)
#define DSERR_ALLOCATED MAKE_DSHRESULT(10)
#define DSERR_INVALIDPARAM E_INVALIDARG
#define DSERR_GENERIC E_FAIL
#define DSERR_NODRIVER MAKE_DSHRESULT(120)
#define DSERR_BUFFERLOST MAKE_DSHRESULT(150)

#define DSSCL_NORMAL 0x00000001
#define DSSCL_PRIORITY 0x00000002
#define DSSCL_EXCLUSIVE 0x00000003
#define DSSCL_WRITEPRIMARY 0x00000004

#define DSBCAPS_PRIMARYBUFFER 0x00000001
#define DSBCAPS_STATIC 0x00000002
#define DSBCAPS_LOCHARDWARE 0x00000004
#define DSBCAPS_LOCSOFTWARE 0x00000008
#define DSBCAPS_CTRL3D 0x00000010
#define DSBCAPS_CTRLFREQUENCY 0x00000020
#define DSBCAPS_CTRLPAN 0x00000040
#define DSBCAPS_CTRLVOLUME 0x00000080
#define DSBCAPS_CTRLPOSITIONNOTIFY 0x00000100
#define DSBCAPS_CTRLFX 0x00000200
#define DSBCAPS_STICKYFOCUS 0x00004000
#define DSBCAPS_GLOBALFOCUS 0x00008000
#define DSBCAPS_GETCURRENTPOSITION2 0x00010000
#define DSBCAPS_MUTE3DATMAXDISTANCE 0x00020000

#define DSBPLAY_LOOPING 0x00000001
#define DSBSTATUS_PLAYING 0x00000001
#define DSBSTATUS_BUFFERLOST 0x00000002
#define DSBSTATUS_LOOPING 0x00000004
#define DSBLOCK_FROMWRITECURSOR 0x00000001
#define DSBLOCK_ENTIREBUFFER 0x00000002
#define DSBVOLUME_MIN -10000
#define DSBVOLUME_MAX 0
#define DSBPN_OFFSETSTOP 0xFFFFFFFF

#define DS3D_IMMEDIATE 0x00000000
#define DS3D_DEFERRED 0x00000001
#define DS3DMODE_NORMAL 0x00000000
#define DS3DMODE_HEADRELATIVE 0x00000001
#define DS3DMODE_DISABLE 0x00000002

#ifdef __cplusplus
struct IDirectSound;
struct IDirectSoundBuffer;

struct IDirectSoundBuffer : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCaps(LPDSBCAPS caps) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentPosition(LPDWORD play, LPDWORD write) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetFormat(LPWAVEFORMATEX format, DWORD size, LPDWORD written) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetVolume(LPLONG volume) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPan(LPLONG pan) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetFrequency(LPDWORD frequency) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetStatus(LPDWORD status) = 0;
    virtual HRESULT STDMETHODCALLTYPE Initialize(IDirectSound *ds, LPCDSBUFFERDESC desc) = 0;
    virtual HRESULT STDMETHODCALLTYPE Lock(DWORD offset, DWORD bytes, LPVOID *ptr1, LPDWORD bytes1, LPVOID *ptr2,
                                           LPDWORD bytes2, DWORD flags) = 0;
    virtual HRESULT STDMETHODCALLTYPE Play(DWORD reserved, DWORD priority, DWORD flags) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD position) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetFormat(LPCWAVEFORMATEX format) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetVolume(LONG volume) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPan(LONG pan) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetFrequency(DWORD frequency) = 0;
    virtual HRESULT STDMETHODCALLTYPE Stop(void) = 0;
    virtual HRESULT STDMETHODCALLTYPE Unlock(LPVOID ptr1, DWORD bytes1, LPVOID ptr2, DWORD bytes2) = 0;
    virtual HRESULT STDMETHODCALLTYPE Restore(void) = 0;
};

struct IDirectSoundBuffer8 : public IDirectSoundBuffer {
    virtual HRESULT STDMETHODCALLTYPE SetFX(DWORD count, LPDSEFFECTDESC effects, LPDWORD results) = 0;
    virtual HRESULT STDMETHODCALLTYPE AcquireResources(DWORD flags, DWORD count, LPDWORD results) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetObjectInPath(REFGUID object, DWORD index, REFGUID iface, LPVOID *out) = 0;
};

struct IDirectSound : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreateSoundBuffer(LPCDSBUFFERDESC desc, IDirectSoundBuffer **buffer,
                                                        LPUNKNOWN outer) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCaps(LPDSCAPS caps) = 0;
    virtual HRESULT STDMETHODCALLTYPE DuplicateSoundBuffer(IDirectSoundBuffer *original,
                                                           IDirectSoundBuffer **duplicate) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND window, DWORD level) = 0;
    virtual HRESULT STDMETHODCALLTYPE Compact(void) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSpeakerConfig(LPDWORD config) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetSpeakerConfig(DWORD config) = 0;
    virtual HRESULT STDMETHODCALLTYPE Initialize(LPCGUID device) = 0;
};

struct IDirectSound8 : public IDirectSound {
    virtual HRESULT STDMETHODCALLTYPE VerifyCertification(LPDWORD certified) = 0;
};

struct IDirectSound3DBuffer : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetAllParameters(LPDS3DBUFFER params) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConeAngles(LPDWORD inside, LPDWORD outside) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConeOrientation(D3DVECTOR *orientation) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConeOutsideVolume(LPLONG volume) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMaxDistance(D3DVALUE *distance) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMinDistance(D3DVALUE *distance) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMode(LPDWORD mode) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPosition(D3DVECTOR *position) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetVelocity(D3DVECTOR *velocity) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDS3DBUFFER params, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetConeAngles(DWORD inside, DWORD outside, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetConeOrientation(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetConeOutsideVolume(LONG volume, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMaxDistance(D3DVALUE distance, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMinDistance(D3DVALUE distance, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMode(DWORD mode, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetVelocity(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) = 0;
};

struct IDirectSound3DListener : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetAllParameters(LPDS3DLISTENER params) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDistanceFactor(D3DVALUE *factor) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDopplerFactor(D3DVALUE *factor) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetOrientation(D3DVECTOR *front, D3DVECTOR *top) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPosition(D3DVECTOR *position) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRolloffFactor(D3DVALUE *factor) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetVelocity(D3DVECTOR *velocity) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDS3DLISTENER params, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDistanceFactor(D3DVALUE factor, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDopplerFactor(D3DVALUE factor, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetOrientation(D3DVALUE xf, D3DVALUE yf, D3DVALUE zf, D3DVALUE xt, D3DVALUE yt,
                                                     D3DVALUE zt, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetRolloffFactor(D3DVALUE factor, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetVelocity(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) = 0;
    virtual HRESULT STDMETHODCALLTYPE CommitDeferredSettings(void) = 0;
};

struct IDirectSoundNotify : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SetNotificationPositions(DWORD count, LPCDSBPOSITIONNOTIFY positions) = 0;
};

typedef IDirectSound *LPDIRECTSOUND;
typedef IDirectSound8 *LPDIRECTSOUND8;
typedef IDirectSoundBuffer *LPDIRECTSOUNDBUFFER;
typedef IDirectSoundBuffer8 *LPDIRECTSOUNDBUFFER8;
typedef IDirectSound3DBuffer *LPDIRECTSOUND3DBUFFER;
typedef IDirectSound3DListener *LPDIRECTSOUND3DLISTENER;
typedef IDirectSoundNotify *LPDIRECTSOUNDNOTIFY;
HRESULT WINAPI DirectSoundCreate8(LPCGUID device, IDirectSound8 **ds, LPUNKNOWN outer);
#else
typedef struct IDirectSound8 IDirectSound8;
HRESULT WINAPI DirectSoundCreate8(LPCGUID device, IDirectSound8 **ds, LPUNKNOWN outer);
#endif

#ifdef __cplusplus
}
#endif

#endif
