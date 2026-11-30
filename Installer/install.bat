@echo off
net session >nul 2>&1
if %errorLevel% neq 0 (
    echo Administrator privileges required. Run as Administrator.
    pause
    exit /b 1
)

set "ROOT_DIR=%~dp0.."
set "DLL_SRC=%ROOT_DIR%\CredentialProvider\x64\Release\Call2UnlockProvider.dll"
set "SVC_EXE=%ROOT_DIR%\BackgroundService\bin\Release\net8.0-windows\win-x64\publish\Call2Unlock.Service.exe"

if not exist "%DLL_SRC%" (
    echo Missing Call2UnlockProvider.dll at %DLL_SRC%
    pause
    exit /b 1
)

if not exist "%SVC_EXE%" (
    echo Missing Call2Unlock.Service.exe at %SVC_EXE%
    pause
    exit /b 1
)

copy /Y "%DLL_SRC%" "C:\Windows\System32\Call2UnlockProvider.dll" >nul
reg import "%ROOT_DIR%\CredentialProvider\Register.reg" >nul

sc create "Call2UnlockService" binPath= "\"%SVC_EXE%\"" start= auto DisplayName= "Call2Unlock SIP Monitor Service" >nul
sc failure "Call2UnlockService" reset= 86400 actions= restart/5000/restart/5000/restart/5000 >nul
sc start "Call2UnlockService" >nul

echo Call2Unlock installed and service started.
pause