; The layout of the app changed in v0.3.2 (#93). Before, the app and Qt were at
; the root of the installation folder: FinanceDashboard.exe (the app), the Qt
; DLLs, qt.conf, and the plugins, qml and translations folders. Now the root
; has the launcher (FinanceDashboard.exe) and the app is in app\.
; An update in place writes the new files but does not remove the old ones.
; These entries remove them before the installation, so that the folder has
; one copy of Qt. FinanceDashboard.exe is not in the list: the launcher
; replaces it.
; https://jrsoftware.org/ishelp/topic_installdeletesection.htm
; CMakeLists.txt adds this file with CPACK_INNOSETUP_EXTRA_SCRIPTS.

[InstallDelete]
Type: files; Name: "{app}\*.dll"
Type: files; Name: "{app}\qt.conf"
Type: filesandordirs; Name: "{app}\plugins"
Type: filesandordirs; Name: "{app}\qml"
Type: filesandordirs; Name: "{app}\translations"
