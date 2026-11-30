# Call2Unlock

Unlock a Windows workstation automatically when an authorized incoming call arrives on a SIP softphone such as PortSIP.

## Architecture

- **CredentialProvider (C++ DLL):** Registers as a Windows Credential Provider (`CLSID_Call2UnlockProvider`), displays status on `LogonUI.exe`, listens on `\\.\pipe\Call2UnlockPipe`, and packs credentials for logon/unlock.
- **BackgroundService (C# Worker):** Runs as a Windows service (`Call2UnlockService`), monitors PortSIP log files for incoming `INVITE` caller identities, matches `AllowedCallerNumber`, and sends credentials over the named pipe.
- **Installer (Batch Scripts):** Copies `Call2UnlockProvider.dll` to `System32`, applies registry entries, and registers/removes `Call2UnlockService`.

## Prerequisites

- Windows 10/11 (x64)
- Visual Studio with MSVC v143 C++ build tools (`credentialprovider.h`, `Credui.lib`)
- .NET 8 SDK (`net8.0-windows`)
- PortSIP configured to start on boot with logging enabled

## Build Steps

### Build C++ Credential Provider (x64 Release)
```cmd
msbuild CredentialProvider\Call2UnlockProvider.vcxproj /p:Configuration=Release /p:Platform=x64