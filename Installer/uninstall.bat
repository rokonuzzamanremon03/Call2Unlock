@echo off
net session >nul 2>&1
if %errorLevel% neq 0 (
    echo Administrator privileges required. Run as Administrator.
    pause
    exit /b 1
)

set "ROOT_DIR=%~dp0.."

sc stop "Call2UnlockService" >nul 2>&1
sc delete "Call2UnlockService" >nul 2>&1
reg import "%ROOT_DIR%\CredentialProvider\Unregister.reg" >nul
del /F /Q "C:\Windows\System32\Call2UnlockProvider.dll" >nul 2>&1

echo Call2Unlock uninstalled.
pause