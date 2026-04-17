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
import shutil

# ─── 路径定义 ────────────────────────────────────────────────────────────────
ROOT           = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
BUILD_INFO     = os.path.join(ROOT, "out", "build_info.txt")

# 工具链路径（Windows 绝对路径，如果已加入 PATH 可以直接写 "cmake" / "ninja"）
CMAKE_EXE      = r"D:\cmake\bin\cmake.exe"
NINJA_EXE      = r"G:\ninja\ninja.exe"

# ─── 工具函数 ─────────────────────────────────────────────────────────────────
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

    # ── CMake configure ───────────────────────────────────────────────────────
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

    # ── Ninja build ───────────────────────────────────────────────────────────
    run([NINJA_EXE], cwd=cmake_build_dir)

    # ── 打印输出目录 ───────────────────────────────────────────────────────────
    out_bin = os.path.join(ROOT, "out", board_name, compile_option, "bin")
    out_lib = os.path.join(ROOT, "out", board_name, compile_option, "libs")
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


# ─── 主程序 ───────────────────────────────────────────────────────────────────
VALID_TARGETS = ("bootloader", "app","all")

def main():
    args = sys.argv[1:]
    if not args or args[0] == "clean":
        if args and args[0] == "clean":
            clean()
            return
        print("Usage:")
        print("  python make.py bootloader [--fresh]")
        print("  python make.py app        [--fresh]")
        print("  python make.py all        [--fresh]")     
        print("  python make.py clean")
        sys.exit(0)

    target = args[0]
    fresh  = "--fresh" in args

    if target not in VALID_TARGETS:
        print(f"[ERROR] Unknown target '{target}'. Valid: {VALID_TARGETS}")
        sys.exit(1)
    if target == "app" or target == "bootloader":
        build(target, fresh)
    elif target == "all":
        build("bootloader",fresh)
        build("app",fresh)


if __name__ == "__main__":
    main()
