#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
lunch.py  —  选择开发板，写入 out/build_info.txt
用法：
    python lunch.py           # 列出所有可选板子
    python lunch.py 0         # 按序号选择
    python lunch.py F407      # 按 project board name 选择
"""

import os
import sys
import json

# ─── 路径定义 ────────────────────────────────────────────────────────────────
ROOT             = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
BOARD_INFO_PATH  = os.path.join(ROOT, "targets")
OUT_DIR          = os.path.join(ROOT, "out")
BUILD_INFO_FILE  = os.path.join(OUT_DIR, "build_info.txt")

# ─── 工具函数 ─────────────────────────────────────────────────────────────────
def read_json(path):
    try:
        with open(path, "r", encoding="utf-8") as f:
            return json.load(f)
    except Exception as e:
        print(f"\033[31mError loading {path}: {e}\033[0m")
        sys.exit(1)


def collect_boards():
    """遍历 targets/ 下所有 board_info.json，返回 (json_path, board_dict) 列表"""
    boards = []
    for dirpath, dirnames, filenames in os.walk(BOARD_INFO_PATH):
        dirnames.sort()
        for filename in sorted(filenames):
            if filename == "board_info.json":
                data = read_json(os.path.join(dirpath, filename))
                for chip_key, chip_list in data.get("Board info", {}).items():
                    for board in chip_list:
                        boards.append({
                            "json_path" : os.path.join(dirpath, filename),
                            "chip"      : chip_key,
                            "board"     : board,
                        })
    return boards


def list_boards(boards):
    print("\033[1;33m============================ support boards ============================\033[0m")
    for i, b in enumerate(boards):
        name    = b["board"].get("project board name", "unknown")
        comment = b["board"].get("Comments", "")
        print(f"\033[1;32m-- {i:2d}  {name:<36}\033[0m  \033[36m/* {comment} */\033[0m")
    print("\033[1;33m=======================================================================\033[0m")
    print("Usage: python lunch.py <index|board_name>")


def find_board(boards, selector):
    """按序号或 project board name 查找"""
    if selector.isnumeric():
        idx = int(selector)
        if 0 <= idx < len(boards):
            return boards[idx]
    else:
        for b in boards:
            if b["board"].get("project board name", "") == selector:
                return b
    return None


def write_build_info(chip, board_dict):
    os.makedirs(OUT_DIR, exist_ok=True)
    project_name   = board_dict.get("project board name", "unknown")
    ap_board_name  = board_dict.get("ap board name", project_name)
    bl_board_name  = board_dict.get("bootloader board name", "")
    security       = board_dict.get("security", "NSEC")
    flash_size     = board_dict.get("FLASH_SIZE", "0")
    sram_size      = board_dict.get("SRAM_SIZE",  "0")
    board_name     = board_dict.get("BOARD_NAME", project_name)  # e.g. STM32F407xx
    arm_cpu        = board_dict.get("ARM",        "cortex-m4")
    platform_name  = board_dict.get("name",       project_name)  # e.g. F407

    with open(BUILD_INFO_FILE, "w", encoding="utf-8") as f:
        f.write("/* Embedded learning platform build info */\n")
        f.write(f"CMAKE_CONFIG_CHIP:STRING={chip}\n")
        f.write(f"CMAKE_CONFIG_PROJ_NAME:STRING={project_name}\n")
        f.write(f"CMAKE_CONFIG_AP_BOARD_NAME:STRING={ap_board_name}\n")
        f.write(f"CMAKE_CONFIG_BL_BOARD_NAME:STRING={bl_board_name}\n")
        f.write(f"CMAKE_BOARD_NAME:STRING={board_name}\n")
        f.write(f"CMAKE_PLATFROM:STRING={platform_name}\n")
        f.write(f"CMAKE_ARM_CPU:STRING={arm_cpu}\n")
        f.write(f"AIC_SECURITY:VALUE={security}\n")
        f.write(f"FLASH_SIZE:NUM={flash_size}\n")
        f.write(f"SRAM_SIZE:NUM={sram_size}\n")

    print(f"\033[1;33m============================ lunch board ============================\033[0m")
    print(f"\033[1;32m-- lunched : {project_name}\033[0m")
    print(f"\033[36m--  chip      -> {chip}\033[0m")
    print(f"\033[36m--  board     -> {board_name}\033[0m")
    print(f"\033[36m--  platform  -> {platform_name}\033[0m")
    print(f"\033[36m--  cpu       -> {arm_cpu}\033[0m")
    print(f"\033[36m--  flash     -> {flash_size} bytes\033[0m")
    print(f"\033[36m--  sram      -> {sram_size} bytes\033[0m")
    if bl_board_name:
        print(f"\033[36m--  bl board  -> {bl_board_name}\033[0m")
    print(f"\033[36m--  security  -> {security}\033[0m")
    print(f"\033[1;32m-- build_info written to: {BUILD_INFO_FILE}\033[0m")


# ─── 主程序 ───────────────────────────────────────────────────────────────────
if __name__ == "__main__":
    boards = collect_boards()

    if not boards:
        print("\033[31mNo board_info.json found in targets/!\033[0m")
        sys.exit(1)

    if len(sys.argv) < 2:
        list_boards(boards)
        sys.exit(0)

    entry = find_board(boards, sys.argv[1])
    if entry is None:
        print(f"\033[31mBoard '{sys.argv[1]}' not found!\033[0m")
        list_boards(boards)
        sys.exit(1)

    write_build_info(entry["chip"], entry["board"])
