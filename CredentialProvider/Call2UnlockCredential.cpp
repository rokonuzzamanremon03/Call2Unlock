#include "Call2UnlockCredential.h"
#include <wincred.h>

#pragma comment(lib, "Credui.lib")

Call2UnlockCredential::Call2UnlockCredential() :
    _cRef(1),
    _cpus(CPUS_INVALID),
    _pCredProvCredentialEvents(nullptr),
    _pCredProvEvents(nullptr),
    _upAdviseContext(0),
    _statusText(L"Waiting for authorized call..."),
    _isUnlocked(false)
{
}

Call2UnlockCredential::~Call2UnlockCredential()
{
    if (_pCredProvCredentialEvents) _pCredProvCredentialEvents->Release();
    if (_pCredProvEvents) _pCredProvEvents->Release();
}

ULONG Call2UnlockCredential::AddRef()
{
    return InterlockedIncrement(&_cRef);
}

ULONG Call2UnlockCredential::Release()
{
    LONG cRef = InterlockedDecrement(&_cRef);
    if (!cRef) delete this;
    return cRef;
}

HRESULT Call2UnlockCredential::QueryInterface(REFIID riid, void** ppv)
{
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == IID_ICredentialProviderCredential)
    {
        *ppv = static_cast<ICredentialProviderCredential*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

HRESULT Call2UnlockCredential::Initialize(CREDENTIAL_PROVIDER_USAGE_SCENARIO cpus, const CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR* rgcpfd, ICredentialProviderEvents* pcpe, UINT_PTR upAdviseContext)
{
    _cpus = cpus;
    _pCredProvEvents = pcpe;
    if (_pCredProvEvents) _pCredProvEvents->AddRef();
    _upAdviseContext = upAdviseContext;
    return S_OK;
}

void Call2UnlockCredential::TriggerUnlock(const std::wstring& username, const std::wstring& password)
{
    _username = username;
    _password = password;
    _statusText = L"Call verified! Unlocking...";
    _isUnlocked = true;

    if (_pCredProvCredentialEvents)
    {
        _pCredProvCredentialEvents->SetFieldString(this, FID_STATUS_TEXT, _statusText.c_str());
    }
    if (_pCredProvEvents)
    {
        _pCredProvEvents->CredentialsChanged(_upAdviseContext);
    }
}

HRESULT Call2UnlockCredential::Advise(ICredentialProviderCredentialEvents* pcpce)
{
    if (_pCredProvCredentialEvents) _pCredProvCredentialEvents->Release();
    _pCredProvCredentialEvents = pcpce;
    if (_pCredProvCredentialEvents) _pCredProvCredentialEvents->AddRef();
    return S_OK;
}

HRESULT Call2UnlockCredential::UnAdvise()
{
    if (_pCredProvCredentialEvents)
    {
        _pCredProvCredentialEvents->Release();
        _pCredProvCredentialEvents = nullptr;
    }
    return S_OK;
}

HRESULT Call2UnlockCredential::SetSelected(BOOL* pbAutoLogon)
{
    *pbAutoLogon = _isUnlocked ? TRUE : FALSE;
    return S_OK;
}

HRESULT Call2UnlockCredential::SetDeselected()
{
    return S_OK;
}

HRESULT Call2UnlockCredential::GetFieldState(DWORD dwFieldID, CREDENTIAL_PROVIDER_FIELD_STATE* pcpfs, CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE* pcpfis)
{
    if (dwFieldID >= FID_NUM_FIELDS) return E_INVALIDARG;
    *pcpfs = CPFS_DISPLAY_IN_SELECTED_TILE;
    if (dwFieldID == FID_LARGE_TEXT) *pcpfs = CPFS_DISPLAY_IN_BOTH;
    *pcpfis = CPFIS_NONE;
    return S_OK;
}

HRESULT Call2UnlockCredential::GetStringValue(DWORD dwFieldID, PWSTR* ppwsz)
{
    const wchar_t* text = L"";
    if (dwFieldID == FID_LARGE_TEXT) text = L"Call2Unlock";
    else if (dwFieldID == FID_STATUS_TEXT) text = _statusText.c_str();
    else return E_INVALIDARG;

    size_t len = wcslen(text) + 1;
    *ppwsz = (PWSTR)CoTaskMemAlloc(len * sizeof(wchar_t));
    if (!*ppwsz) return E_OUTOFMEMORY;
    wcscpy_s(*ppwsz, len, text);
    return S_OK;
}

HRESULT Call2UnlockCredential::GetBitmapValue(DWORD dwFieldID, HBITMAP* phbmp) { return E_NOTIMPL; }
HRESULT Call2UnlockCredential::GetCheckboxValue(DWORD dwFieldID, BOOL* pbChecked, PWSTR* ppwszLabel) { return E_NOTIMPL; }
HRESULT Call2UnlockCredential::GetComboBoxValueCount(DWORD dwFieldID, DWORD* pcItems, DWORD* pdwSelectedItem) { return E_NOTIMPL; }
HRESULT Call2UnlockCredential::GetComboBoxValueAt(DWORD dwFieldID, DWORD dwItem, PWSTR* ppwszItem) { return E_NOTIMPL; }
HRESULT Call2UnlockCredential::GetSubmitButtonValue(DWORD dwFieldID, DWORD* pdwAdjacentTo) { return E_NOTIMPL; }
HRESULT Call2UnlockCredential::SetStringValue(DWORD dwFieldID, PCWSTR pwz) { return E_NOTIMPL; }
HRESULT Call2UnlockCredential::SetCheckboxValue(DWORD dwFieldID, BOOL bChecked) { return E_NOTIMPL; }
HRESULT Call2UnlockCredential::SetComboBoxSelectedValue(DWORD dwFieldID, DWORD dwSelectedItem) { return E_NOTIMPL; }
HRESULT Call2UnlockCredential::CommandLinkClicked(DWORD dwFieldID) { return E_NOTIMPL; }

HRESULT Call2UnlockCredential::GetSerialization(CREDENTIAL_PROVIDER_GET_SERIALIZATION_RESPONSE* pcpgsr, CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION* pcpcs, PWSTR* ppwszOptionalStatusText, CREDENTIAL_PROVIDER_STATUS_ICON* pcpsiOptionalStatusIcon)
{
    if (!_isUnlocked)
    {
        *pcpgsr = CPGSR_NO_CREDENTIAL_NOT_FINISHED;
        return S_OK;
    }

    WCHAR domain[MAX_PATH] = { 0 };
    DWORD domainLen = MAX_PATH;
    GetComputerNameW(domain, &domainLen);

    CREDUI_INFO cui = { sizeof(cui) };
    DWORD authPackage = 0;
    LPVOID outCredBuffer = nullptr;
    ULONG outCredSize = 0;

    // Pack credentials using CredPackAuthenticationBufferW
    BOOL packed = CredPackAuthenticationBufferW(
        CRED_PACK_GENERIC_CREDENTIALS,
        const_cast<LPWSTR>(_username.c_str()),
        const_cast<LPWSTR>(_password.c_str()),
        nullptr,
        &outCredSize
    );

    if (!packed && GetLastError() == ERROR_INSUFFICIENT_BUFFER)
    {
        outCredBuffer = CoTaskMemAlloc(outCredSize);
        if (outCredBuffer)
        {
            if (CredPackAuthenticationBufferW(
                CRED_PACK_GENERIC_CREDENTIALS,
                const_cast<LPWSTR>(_username.c_str()),
                const_cast<LPWSTR>(_password.c_str()),
                (PBYTE)outCredBuffer,
                &outCredSize))
            {
                pcpcs->ulAuthenticationPackage = authPackage;
                pcpcs->cbSerialization = outCredSize;
                pcpcs->rgbSerialization = (byte*)outCredBuffer;
                pcpcs->clsidCredentialProvider = CLSID_Call2UnlockProvider;
                *pcpgsr = CPGSR_RETURN_CREDENTIAL_FINISHED;
                return S_OK;
            }
            CoTaskMemFree(outCredBuffer);
        }
    }

    *pcpgsr = CPGSR_NO_CREDENTIAL_FINISHED;
    return E_FAIL;
}

HRESULT Call2UnlockCredential::ReportResult(NTSTATUS ntsStatus, NTSTATUS ntsSubstatus, PWSTR* ppwszOptionalStatusText, CREDENTIAL_PROVIDER_STATUS_ICON* pcpsiOptionalStatusIcon)
{
    _isUnlocked = false;
    _statusText = L"Waiting for authorized call...";
    return S_OK;
}