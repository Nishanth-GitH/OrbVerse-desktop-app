@echo off
rem Orbverse portable launcher (docs/PACKAGING.md).
rem Keeps the profile in "User Data" next to this file instead of
rem %LOCALAPPDATA%\Orbverse. Passwords and cookies stay encrypted with
rem Windows DPAPI, so the profile only opens for the same Windows user.
rem Never add --disable-encryption or similar switches here: they would
rem store every password and cookie in plain text (docs/SECURITY-SPEED-PLAN.md C8).
start "" "%~dp0chrome.exe" --user-data-dir="%~dp0User Data" %*
