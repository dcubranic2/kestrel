@echo off
rem Drag a .img file onto this file, or run:  extract-img blank.img [outfolder]
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0ExtractImg.ps1" %*
pause
