@echo off
setlocal enabledelayedexpansion

:: 输出文件
set "output=c_files.txt"

:: 清空或创建输出文件
type nul > "%output%"

:: 递归查找所有 .c 文件，并只提取文件名（不含路径）
for /r %%f in (*.c) do (
    echo %%~nxf >> "%output%"
)

echo 已将所有 .c 文件名写入 %output%
pause