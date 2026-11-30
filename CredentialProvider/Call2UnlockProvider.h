#pragma once

#include <windows.h>
#include <credentialprovider.h>
#include <thread>
#include <atomic>
#include "Call2UnlockCredential.h"

// {8F4B2D10-9C3E-4A71-B5E2-1D8A9F0C3E44}
DEFINE_GUID(CLSID_Call2UnlockProvider, 0x8f4b2d10, 0x9c3e, 0x4a71, 0xb5, 0xe2, 0x1d, 0x8a, 0x9f, 0x0c, 0x3e, 0x44);

class Call2UnlockProvider : public ICredentialProvider
{
public:
    IFACEMETHODIMP_(ULONG) AddRef();
    IFACEMETHODIMP_(ULONG) Release();
    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv);

    IFACEMETHODIMP SetUsageScenario(CREDENTIAL_PROVIDER_USAGE_SCENARIO cpus, DWORD dwFlags);
    IFACEMETHODIMP SetSerialization(const CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION* pcpcs);
    IFACEMETHODIMP Advise(ICredentialProviderEvents* pcpe, UINT_PTR upAdviseContext);
    IFACEMETHODIMP UnAdvise();
    IFACEMETHODIMP GetFieldDescriptorCount(DWORD* pdwCount);
    IFACEMETHODIMP GetFieldDescriptorAt(DWORD dwIndex, CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR** ppcpfd);
    IFACEMETHODIMP GetCredentialCount(DWORD* pdwCount, DWORD* pdwDefault, BOOL* pbAutoLogonWithDefault);
    IFACEMETHODIMP GetCredentialAt(DWORD dwIndex, ICredentialProviderCredential** ppcpc);

    Call2UnlockProvider();

private:
    virtual ~Call2UnlockProvider();
    void PipeListenerLoop();

    LONG _cRef;
    CREDENTIAL_PROVIDER_USAGE_SCENARIO _cpus;
    Call2UnlockCredential* _pCredential;
    ICredentialProviderEvents* _pCredProvEvents;
    UINT_PTR _upAdviseContext;

    std::thread _pipeThread;
    std::atomic<bool> _stopPipeThread;
};