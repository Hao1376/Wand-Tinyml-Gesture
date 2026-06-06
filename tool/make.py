#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
make.py  —  读取 build_info.txt，调用 CMake + Ninja 编译
用法：
    python make.py bootloader        # 编译 bootloader
    python make.py app               # 编译 app
    python make.py bootloader --fresh  # 强制重新 configure
    python make.py app --fresh
    python make.py clean             # 删除 out/ 下编译产物（保留 build_info.txt）
"""

import os
import sys
import subprocess
from pathlib import Path
import shutil
import map_analyse
import app_crc32_calc
import Merge_bin

# 路径定义
ROOT           = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
BUILD_INFO     = os.path.join(ROOT, "out", "build_info.txt")
LD_PATH        = '../bootloader/board_config/{platform}/linker'
OUT_PATH       = '../out/{board_name}/final_output'

# 工具链路径（Windows 绝对路径，如果已加入 PATH 可以直接写 "cmake" / "ninja"）
CMAKE_EXE      = r"D:\cmake\bin\cmake.exe"
NINJA_EXE      = r"G:\ninja\ninja.exe"

def copy_ld_files(src_dir, dst_dir):
    src = Path(src_dir)
    dst = Path(dst_dir)
    
    # 确保源目录存在
    if not src.exists():
        raise FileNotFoundError(f"Source directory not found: {src}")
    
    # 自动创建目标目录（如果不存在）
    dst.mkdir(parents=True, exist_ok=True)
    
    # 查找所有 .ld 文件（不递归子目录）
    ld_files = list(src.glob("*.ld"))
    
    if not ld_files:
        print(f"No .ld files found in {src}")
        return
    
    copied = []
    for ld_file in ld_files:
        destination = dst / ld_file.name
        shutil.copy2(ld_file, destination)  # copy2 保留元数据（如修改时间）
        copied.append(str(destination))
        print(f"Copied: {ld_file} → {destination}")
    
    print(f"\nSuccessfully copied {len(copied)} .ld file(s) to {dst}")
    return copied

# 工具函数 
def read_build_info():
    if not os.path.exists(BUILD_INFO):
        print("[ERROR] build_info.txt not found. Run 'python lunch.py <board>' first!")
        sys.exit(1)
    cfg = {}
    with open(BUILD_INFO, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if ":" in line and "=" in line:
                key   = line.split(":")[0]
                value = line.split("=", 1)[1]
                cfg[key] = value
    return cfg


def run(cmd, cwd=None):
    print(f"\n\033[36m>> {' '.join(cmd)}\033[0m")
    result = subprocess.run(cmd, cwd=cwd)
    if result.returncode != 0:
        print(f"\033[31m[ERROR] Command failed (exit {result.returncode})\033[0m")
        sys.exit(result.returncode)


def build(compile_option: str, fresh: bool):
    global board_name,flash_size,platform,arm_cpu,sram_size,security,ld_src,out_dst
    cfg        = read_build_info()
    board_name = cfg.get("CMAKE_BOARD_NAME",  "unknown")   # e.g. STM32F407xx
    platform   = cfg.get("CMAKE_PLATFROM",    "unknown")   # e.g. F407
    arm_cpu    = cfg.get("CMAKE_ARM_CPU",     "cortex-m4")
    flash_size = cfg.get("FLASH_SIZE",        "0")
    sram_size  = cfg.get("SRAM_SIZE",         "0")
    security   = cfg.get("AIC_SECURITY",      "NSEC")

    # CMake build 目录放在 out/<board>/<option>/cmake_build，避免污染 out/bin
    cmake_build_dir = os.path.join(ROOT, "out", board_name, compile_option, "cmake_build")
    os.makedirs(cmake_build_dir, exist_ok=True)

    print(f"\033[1;33m{'='*65}\033[0m")
    print(f"\033[1;32m  Building : {compile_option.upper()}  |  Board : {board_name}  |  Platform : {platform}\033[0m")
    print(f"\033[1;33m{'='*65}\033[0m")

    #CMake configure
    cmake_args = [
        CMAKE_EXE,
        "-S", ROOT,
        "-B", cmake_build_dir,
        "-G", "Ninja",
        f"-DCMAKE_MAKE_PROGRAM={NINJA_EXE}",
        f"-DCMAKE_BUILD_TYPE=Debug",
        f"-DCOMPILE_OPTION={compile_option}",
        f"-DCMAKE_BOARD_NAME={board_name}",
        f"-DCMAKE_PLATFROM={platform}",
        f"-DCMAKE_ARM_CPU={arm_cpu}",
        f"-DFLASH_SIZE={flash_size}",
        f"-DSRAM_SIZE={sram_size}",
        f"-DAIC_SECURITY={security}",
    ]
    if fresh:
        cmake_args.append("--fresh")

    run(cmake_args)

    #Ninja build 
    run([NINJA_EXE], cwd=cmake_build_dir)

    #打印输出目录 
    out_bin = os.path.join(ROOT, "out", board_name, compile_option, "bin")
    out_lib = os.path.join(ROOT, "out", board_name, compile_option, "libs")
    ld_src = os.path.join(ROOT, "bootloader", "board_config", platform, "linker")
    out_dst = os.path.join(ROOT, "out", board_name, "final_output")
    print(f"\n\033[1;32m[OK] Build complete!\033[0m")
    print(f"\033[36m   bin  -> {out_bin}\033[0m")
    print(f"\033[36m   libs -> {out_lib}\033[0m")

def clean():
    out_dir = os.path.join(ROOT, "out")
    if not os.path.exists(out_dir):
        print("Nothing to clean.")
        return
    # 只删编译产物，保留 build_info.txt
    for entry in os.scandir(out_dir):
        if entry.is_dir():
            shutil.rmtree(entry.path)
            print("[CLEAN] Removed " + entry.path)
        elif entry.name != "build_info.txt":
            os.remove(entry.path)
    print("[OK] Clean done.")

def print_usage():
    print("Usage:")
    print("  python make.py bootloader            [--fresh]")
    print("  python make.py app                   [--fresh]")
    print("  python make.py Error_main            [--fresh]")
    print("  python make.py bootloader_all        [--fresh]")
    print("  python make.py all                   [--fresh]")
    print("  python make.py clean")

# 主程序
VALID_TARGETS = ("bootloader", "app","all","bootloader_all","Error_main")

def main():
    args = sys.argv[1:]
    # 没有提供任何参数 
    if not args:
        print_usage()
        sys.exit(0)
    

    if args[0] == "clean":
        clean()
        return

    # 情况3: 以上都不是
    target = args[0]
    fresh = "--fresh" in args

    #(后续根据 target 和 fresh 进行构建的逻辑)
    if target not in VALID_TARGETS:
        print(f"[ERROR] Unknown target '{target}'. Valid: {VALID_TARGETS}")
        print_usage()
        sys.exit(1)

    if target == "app" or target == "bootloader" or target == "bootloader_all" or target == "all" or target == "Error_main":
        #开始构建
        build(target, fresh)
        copy_ld_files(ld_src,out_dst)
        # map分析
        map_analyse.entry()
        app_crc32_calc.calc_bin(board_name,root_path=ROOT)
        flash_size_kb = int(flash_size) // 1024
        Merge_bin.entry(board_name=board_name, flash_size_kb=flash_size_kb, root_path=ROOT)

if __name__ == "__main__":
    main()

