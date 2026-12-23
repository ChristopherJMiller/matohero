/* <wbemidl.h> for the Linux build: the WMI interfaces IsXInputDevice (pcapi.cpp) calls, method
 * order as in wbemcli.h. There is no WMI on Linux: CoCreateInstance fails first (port/shim). */
#ifndef BH_PORT_WBEMIDL_H
#define BH_PORT_WBEMIDL_H

#include <windows.h>

#ifdef __cplusplus
typedef long CIMTYPE;
struct IWbemContext;
struct IWbemCallResult;
struct IWbemObjectSink;
struct IWbemQualifierSet;
struct IWbemClassObject;

struct IWbemClassObject : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetQualifierSet(IWbemQualifierSet **qualifiers) = 0;
    virtual HRESULT STDMETHODCALLTYPE Get(LPCWSTR name, long flags, VARIANT *value, CIMTYPE *type, long *flavor) = 0;
};

struct IEnumWbemClassObject : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Reset(void) = 0;
    virtual HRESULT STDMETHODCALLTYPE Next(long timeout, ULONG count, IWbemClassObject **objects, ULONG *returned) = 0;
};

struct IWbemServices : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE OpenNamespace(const BSTR ns, long flags, IWbemContext *ctx, IWbemServices **ws,
                                                    IWbemCallResult **result) = 0;
    virtual HRESULT STDMETHODCALLTYPE CancelAsyncCall(IWbemObjectSink *sink) = 0;
    virtual HRESULT STDMETHODCALLTYPE QueryObjectSink(long flags, IWbemObjectSink **sink) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetObject(const BSTR path, long flags, IWbemContext *ctx, IWbemClassObject **object,
                                                IWbemCallResult **result) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetObjectAsync(const BSTR path, long flags, IWbemContext *ctx,
                                                     IWbemObjectSink *sink) = 0;
    virtual HRESULT STDMETHODCALLTYPE PutClass(IWbemClassObject *object, long flags, IWbemContext *ctx,
                                               IWbemCallResult **result) = 0;
    virtual HRESULT STDMETHODCALLTYPE PutClassAsync(IWbemClassObject *object, long flags, IWbemContext *ctx,
                                                    IWbemObjectSink *sink) = 0;
    virtual HRESULT STDMETHODCALLTYPE DeleteClass(const BSTR cls, long flags, IWbemContext *ctx,
                                                  IWbemCallResult **result) = 0;
    virtual HRESULT STDMETHODCALLTYPE DeleteClassAsync(const BSTR cls, long flags, IWbemContext *ctx,
                                                       IWbemObjectSink *sink) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateClassEnum(const BSTR super_class, long flags, IWbemContext *ctx,
                                                      IEnumWbemClassObject **e) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateClassEnumAsync(const BSTR super_class, long flags, IWbemContext *ctx,
                                                           IWbemObjectSink *sink) = 0;
    virtual HRESULT STDMETHODCALLTYPE PutInstance(IWbemClassObject *inst, long flags, IWbemContext *ctx,
                                                  IWbemCallResult **result) = 0;
    virtual HRESULT STDMETHODCALLTYPE PutInstanceAsync(IWbemClassObject *inst, long flags, IWbemContext *ctx,
                                                       IWbemObjectSink *sink) = 0;
    virtual HRESULT STDMETHODCALLTYPE DeleteInstance(const BSTR path, long flags, IWbemContext *ctx,
                                                     IWbemCallResult **result) = 0;
    virtual HRESULT STDMETHODCALLTYPE DeleteInstanceAsync(const BSTR path, long flags, IWbemContext *ctx,
                                                          IWbemObjectSink *sink) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInstanceEnum(const BSTR cls, long flags, IWbemContext *ctx,
                                                         IEnumWbemClassObject **e) = 0;
};

struct IWbemLocator : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE ConnectServer(const BSTR ns, const BSTR user, const BSTR password,
                                                    const BSTR locale, long flags, const BSTR authority,
                                                    IWbemContext *ctx, IWbemServices **ws) = 0;
};
#endif

#endif
