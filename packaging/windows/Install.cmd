@echo off
set "common=%LOCALAPPDATA%\Programs\Common"
if not exist "%common%\CLAP" mkdir "%common%\CLAP"
copy /Y "%~dp0terrarium-vat.clap" "%common%\CLAP\" || goto failed
xcopy "%~dp0terrarium-vat.lv2" "%APPDATA%\LV2\terrarium-vat.lv2" /E /I /Y || goto failed
xcopy "%~dp0terrarium-vat.vst3" "%common%\VST3\terrarium-vat.vst3" /E /I /Y || goto failed
echo Installed. Rescan in your DAW.
pause
exit /b 0
:failed
echo Installation incomplete.
pause
exit /b 1
