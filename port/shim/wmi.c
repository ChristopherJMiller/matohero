/* WMI for the Linux build (docs/linux.md 1.10; L5): what IsXInputDevice (pcapi.cpp, Microsoft's DirectX SDK
 * sample) asks of it, so that its own test decides which of DirectInput's game controllers are XInput pads.
 * IWbemLocator::ConnectServer gives a service whose CreateInstanceEnum of Win32_PNPEntity lists one device per
 * XInput pad (port/sdl/pads.c: the first four SDL gamepads), its DeviceID in the form Windows gives an XInput
 * pad's ("USB\VID_045E&PID_028E&IG_00\..."): the "IG_" and the VID and PID IsXInputDevice reads. Only those
 * methods do anything; the rest of each interface fails with WBEM_E_NOT_SUPPORTED. Any other class or
 * namespace lists nothing.
 *
 * The objects are C structs whose first member points at a table of functions in the interfaces' order
 * (port/include/wbemidl.h, the game's view), with `this` first (cdecl: STDMETHODCALLTYPE is defined away). The
 * strings are wchar_t's, 4 bytes on Linux, as the game's L"..." literals. */
#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "shim.h"

#define WBEM_S_FALSE 1L
#define WBEM_E_NOT_SUPPORTED ((HRESULT)0x8004100cL)
#define WBEM_E_NOT_FOUND ((HRESULT)0x80041002L)
#define E_NOINTERFACE_ ((HRESULT)0x80004002L)
#define E_POINTER_ ((HRESULT)0x80004003L)

typedef HRESULT (*bh_wmi_fn)(void);

typedef struct {
    const void *const *vtbl;
    LONG refs;
    int kind; /* 0 locator, 1 services, 2 enumerator, 3 class object */
    int next; /* the enumerator's position */
    int count;
    WCHAR device_id[4][96]; /* the enumerator's (all) or the object's (first) */
} bh_wmi;

static bh_wmi *wmi_new(const void *const *vtbl, int kind) {
    bh_wmi *o = calloc(1, sizeof(*o));

    if (o != NULL) {
        o->vtbl = vtbl;
        o->refs = 1;
        o->kind = kind;
    }
    return o;
}

static HRESULT wmi_query_interface(bh_wmi *self, const void *iid, void **out) {
    *out = NULL;
    return E_NOINTERFACE_;
}

static ULONG wmi_add_ref(bh_wmi *self) {
    return (ULONG)++self->refs;
}

static ULONG wmi_release(bh_wmi *self) {
    LONG refs = --self->refs;

    if (refs == 0) {
        free(self);
    }
    return (ULONG)refs;
}

static HRESULT wmi_unsupported(bh_wmi *self) {
    return WBEM_E_NOT_SUPPORTED;
}

/* IWbemClassObject: Get("DeviceID") as a VT_BSTR (the caller frees nothing: IsXInputDevice doesn't, and the
 * string stays the object's). */
static HRESULT object_get(bh_wmi *self, LPCWSTR name, long flags, VARIANT *value, long *type, long *flavor) {
    if (name == NULL || wcscmp(name, L"DeviceID") != 0) {
        return WBEM_E_NOT_FOUND;
    }
    if (value != NULL) {
        memset(value, 0, sizeof(*value));
        value->vt = VT_BSTR;
        value->bstrVal = self->device_id[0];
    }
    if (type != NULL) {
        *type = 8; /* CIM_STRING */
    }
    return S_OK;
}

static const void *const object_vtbl[] = {
    (void *)wmi_query_interface, (void *)wmi_add_ref, (void *)wmi_release,
    (void *)wmi_unsupported, /* GetQualifierSet */
    (void *)object_get,
};

/* IEnumWbemClassObject: Reset, Next (the time-out doesn't matter: everything is there). */
static HRESULT enum_reset(bh_wmi *self) {
    self->next = 0;
    return S_OK;
}

static HRESULT enum_next(bh_wmi *self, long timeout, ULONG count, bh_wmi **objects, ULONG *returned) {
    ULONG n = 0;

    if (objects == NULL || returned == NULL) {
        return E_POINTER_;
    }
    while (n < count && self->next < self->count) {
        bh_wmi *o = wmi_new(object_vtbl, 3);

        if (o == NULL) {
            break;
        }
        wcscpy(o->device_id[0], self->device_id[self->next++]);
        objects[n++] = o;
    }
    *returned = n;
    return n == count ? S_OK : WBEM_S_FALSE;
}

static const void *const enum_vtbl[] = {
    (void *)wmi_query_interface, (void *)wmi_add_ref, (void *)wmi_release, (void *)enum_reset, (void *)enum_next,
};

/* IWbemServices::CreateInstanceEnum(Win32_PNPEntity): the XInput pads now. */
static HRESULT services_create_instance_enum(bh_wmi *self, const WCHAR *cls, long flags, void *ctx, bh_wmi **out) {
    bh_wmi *e;
    bh_pad_info info;
    int i;

    *out = NULL;
    if ((e = wmi_new(enum_vtbl, 2)) == NULL) {
        return E_OUTOFMEMORY;
    }
    if (cls != NULL && wcscmp(cls, L"Win32_PNPEntity") == 0) {
        bh_pads_sync();
        for (i = 0; bh_pads_get(i, &info) && info.xinput_user >= 0; i++) {
            swprintf(e->device_id[e->count], 96, L"USB\\VID_%04X&PID_%04X&IG_%02d\\BH-PORT-SDL-%u", info.vendor,
                     info.product, info.xinput_user, info.id);
            e->count++;
        }
    }
    BH_STUB("(%ls) = S_OK, %d devices", cls != NULL ? cls : L"", e->count);
    *out = e;
    return S_OK;
}

/* IWbemServices' 16 methods up to CreateInstanceEnum, in order (wbemcli.h). */
static const void *const services_vtbl[] = {
    (void *)wmi_query_interface, (void *)wmi_add_ref, (void *)wmi_release,
    (void *)wmi_unsupported, /* OpenNamespace */
    (void *)wmi_unsupported, /* CancelAsyncCall */
    (void *)wmi_unsupported, /* QueryObjectSink */
    (void *)wmi_unsupported, /* GetObject */
    (void *)wmi_unsupported, /* GetObjectAsync */
    (void *)wmi_unsupported, /* PutClass */
    (void *)wmi_unsupported, /* PutClassAsync */
    (void *)wmi_unsupported, /* DeleteClass */
    (void *)wmi_unsupported, /* DeleteClassAsync */
    (void *)wmi_unsupported, /* CreateClassEnum */
    (void *)wmi_unsupported, /* CreateClassEnumAsync */
    (void *)wmi_unsupported, /* PutInstance */
    (void *)wmi_unsupported, /* PutInstanceAsync */
    (void *)wmi_unsupported, /* DeleteInstance */
    (void *)wmi_unsupported, /* DeleteInstanceAsync */
    (void *)services_create_instance_enum,
    (void *)wmi_unsupported, /* CreateInstanceEnumAsync */
    (void *)wmi_unsupported, /* ExecQuery */
};

/* IWbemLocator::ConnectServer: any namespace (the game asks for \\.\root\cimv2). */
static HRESULT locator_connect_server(bh_wmi *self, const WCHAR *ns, const WCHAR *user, const WCHAR *password,
                                      const WCHAR *locale, long flags, const WCHAR *authority, void *ctx,
                                      bh_wmi **out) {
    *out = wmi_new(services_vtbl, 1);
    return *out != NULL ? S_OK : E_OUTOFMEMORY;
}

static const void *const locator_vtbl[] = {
    (void *)wmi_query_interface, (void *)wmi_add_ref, (void *)wmi_release, (void *)locator_connect_server,
};

/* CLSID_WbemLocator, {4590f811-1d3a-11d0-891f-00aa004b2e24}. */
static const GUID clsid_wbem_locator = {0x4590f811, 0x1d3a, 0x11d0, {0x89, 0x1f, 0x00, 0xaa, 0x00, 0x4b, 0x2e, 0x24}};

/* For system.c's CoCreateInstance: a WbemLocator, or 0 for any other class. */
int bh_wmi_create(const GUID *clsid, void **object) {
    if (memcmp(clsid, &clsid_wbem_locator, sizeof(GUID)) != 0) {
        return 0;
    }
    *object = wmi_new(locator_vtbl, 0);
    return *object != NULL;
}
