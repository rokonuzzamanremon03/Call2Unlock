#include "Call2UnlockProvider.h"

static const CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR s_rgCredProvFieldDescriptors[] =
{
    { FID_LOGO, CPFT_TILE_IMAGE, L"Icon" },
    { FID_LARGE_TEXT, CPFT_LARGE_TEXT, L"Title" },
    { FID_STATUS_TEXT, CPFT_SMALL_TEXT, L"Status" }
};

Call2UnlockProvider::Call2UnlockProvider() :
    _cRef(1),
    _cpus(CPUS_INVALID),
    _pCredential(nullptr),
    _pCredProvEvents(nullptr),
    _upAdviseContext(0),
    _stopPipeThread(false)
{
}

Call2UnlockProvider::~Call2UnlockProvider()
{
    _stopPipeThread = true;
    if (_pipeThread.joinable()) _pipeThread.detach();
    if (_pCredential) _pCredential->Release();
    if (_pCredProvEvents) _pCredProvEvents->Release();
}

ULONG Call2UnlockProvider::AddRef()
{
    return InterlockedIncrement(&_cRef);
}

ULONG Call2UnlockProvider::Release()
{
    LONG cRef = InterlockedDecrement(&_cRef);
    if (!cRef) delete this;
    return cRef;
}

HRESULT Call2UnlockProvider::QueryInterface(REFIID riid, void** ppv)
{
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == IID_ICredentialProvider)
    {
        *ppv = static_cast<ICredentialProvider*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

HRESULT Call2UnlockProvider::SetUsageScenario(CREDENTIAL_PROVIDER_USAGE_SCENARIO cpus, DWORD dwFlags)
{
    if (cpus == CPUS_LOGON || cpus == CPUS_UNLOCK_WORKSTATION)
    {
        _cpus = cpus;
        return S_OK;
    }
    return E_NOTIMPL;
}

HRESULT Call2UnlockProvider::SetSerialization(const CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION* pcpcs)
{
    return E_NOTIMPL;
}

HRESULT Call2UnlockProvider::Advise(ICredentialProviderEvents* pcpe, UINT_PTR upAdviseContext)
{
    if (_pCredProvEvents) _pCredProvEvents->Release();
    _pCredProvEvents = pcpe;
    if (_pCredProvEvents) _pCredProvEvents->AddRef();
    _upAdviseContext = upAdviseContext;

    if (!_pipeThread.joinable())
    {
        _stopPipeThread = false;
        _pipeThread = std::thread(&Call2UnlockProvider::PipeListenerLoop, this);
    }
    return S_OK;
}

HRESULT Call2UnlockProvider::UnAdvise()
{
    _stopPipeThread = true;
    if (_pCredProvEvents)
    {
        _pCredProvEvents->Release();
        _pCredProvEvents = nullptr;
    }
    return S_OK;
}

HRESULT Call2UnlockProvider::GetFieldDescriptorCount(DWORD* pdwCount)
{
    *pdwCount = FID_NUM_FIELDS;
    return S_OK;
}

HRESULT Call2UnlockProvider::GetFieldDescriptorAt(DWORD dwIndex, CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR** ppcpfd)
{
    if (dwIndex >= FID_NUM_FIELDS) return E_INVALIDARG;

    *ppcpfd = (CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR*)CoTaskMemAlloc(sizeof(CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR));
    if (!*ppcpfd) return E_OUTOFMEMORY;

    (*ppcpfd)->dwFieldID = s_rgCredProvFieldDescriptors[dwIndex].dwFieldID;
    (*ppcpfd)->cpft = s_rgCredProvFieldDescriptors[dwIndex].cpft;

    size_t len = wcslen(s_rgCredProvFieldDescriptors[dwIndex].pszLabel) + 1;
    (*ppcpfd)->pszLabel = (PWSTR)CoTaskMemAlloc(len * sizeof(wchar_t));
    wcscpy_s((*ppcpfd)->pszLabel, len, s_rgCredProvFieldDescriptors[dwIndex].pszLabel);

    return S_OK;
}

HRESULT Call2UnlockProvider::GetCredentialCount(DWORD* pdwCount, DWORD* pdwDefault, BOOL* pbAutoLogonWithDefault)
{
    if (!_pCredential)
    {
        _pCredential = new Call2UnlockCredential();
        _pCredential->Initialize(_cpus, s_rgCredProvFieldDescriptors, _pCredProvEvents, _upAdviseContext);
    }

    *pdwCount = 1;
    *pdwDefault = 0;
    *pbAutoLogonWithDefault = TRUE;
    return S_OK;
}

HRESULT Call2UnlockProvider::GetCredentialAt(DWORD dwIndex, ICredentialProviderCredential** ppcpc)
{
    if (dwIndex != 0 || !_pCredential) return E_INVALIDARG;
    return _pCredential->QueryInterface(IID_ICredentialProviderCredential, (void**)ppcpc);
}

void Call2UnlockProvider::PipeListenerLoop()
{
    while (!_stopPipeThread)
    {
        HANDLE hPipe = CreateNamedPipeW(
            L"\\\\.\\pipe\\Call2UnlockPipe",
            PIPE_ACCESS_INBOUND,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            1, 1024, 1024, 0, nullptr
        );

        if (hPipe != INVALID_HANDLE_VALUE)
        {
            if (ConnectNamedPipe(hPipe, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED)
            {
                wchar_t buffer[512] = { 0 };
                DWORD bytesRead = 0;
                if (ReadFile(hPipe, buffer, sizeof(buffer) - sizeof(wchar_t), &bytesRead, nullptr) && bytesRead > 0)
                {
                    std::wstring payload(buffer);
                    size_t delimiter = payload.find(L'|');
                    if (delimiter != std::wstring::npos && _pCredential)
                    {
                        std::wstring user = payload.substr(0, delimiter);
                        std::wstring pass = payload.substr(delimiter + 1);
                        _pCredential->TriggerUnlock(user, pass);
                    }
                }
            }
            DisconnectNamedPipe(hPipe);
            CloseHandle(hPipe);
        }
        Sleep(200);
    }
}