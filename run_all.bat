@echo off
setlocal

set BINSRC=bin\
set "name=%~1"

if not exist "%name%.txt" goto :err_not_existing_file

if not exist build\logs mkdir build\logs

echo.
echo === Step 1/4: code.txt -^> build\savefile.txt ===
%BINSRC%ast_builder.exe %name%
if errorlevel 1 goto :err

echo.
echo === Step 2/4: build\savefile.txt -^> build\code\gen.asm ===
%BINSRC%code_generator.exe %name%
if errorlevel 1 goto :err

echo.
echo === Step 3/4: build\code\gen.asm -^> build\code\bin_gen.bin ===
%BINSRC%assembler.exe %name%.asm
if errorlevel 1 goto :err

echo.
echo === Step 4/4: run build\code\bin_gen.asm.bin ===
%BINSRC%vm.exe bin_%name%.asm.bin
if errorlevel 1 goto :err

echo.
echo === Pipeline OK ===
endlocal
exit /b 0

:err
echo.
echo *** PIPELINE FAILED (see logg.htm) ***
endlocal
exit /b 1

:err_not_existing_file
echo.
echo *** UNKNOWN filename: %name% ***
endlocal
exit /b 1