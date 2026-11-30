# PortSIP Setup for Call2Unlock

## 1. Enable Startup Launch
1. Open PortSIP and go to **Settings** > **General**.
2. Enable **Start automatically with Windows** and **Minimize to system tray**.
3. Sign in to your SIP account so incoming calls register immediately after boot.

## 2. Enable SIP Logging
1. Open PortSIP **Settings** > **Advanced** > **Logs**.
2. Set log level to **Info** or **Debug**.
3. Note the log folder path (typically `%APPDATA%\PortSIP`) and set `PortSipLogDirectory` in `BackgroundService\appsettings.json`.

## 3. Configure Authorized Number
1. Open `BackgroundService\appsettings.json`.
2. Set `AllowedCallerNumber` to the exact caller ID or E.164 phone number allowed to unlock the workstation.
3. Set `TargetUsername` and `TargetPassword` for the Windows account, then restart `Call2UnlockService`.