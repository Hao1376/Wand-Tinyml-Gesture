#!/usr/bin/env python
# -*- coding: utf-8 -*-

import os
import sys
import shutil
import json
from colorama import init

init(autoreset=True)

# Set global paths
root_path = os.path.abspath(os.path.join(sys.path[0], ".."))
aicos_path = os.path.abspath(os.path.join(root_path, "aicos"))
board_info_path = os.path.abspath(os.path.join(root_path, "targets"))

board_index = 0


def read_json_file(input_file):
    try:
        with open(input_file, 'r', encoding='utf-8') as f:
            return json.load(f)
    except Exception as e:
        print(f"\033[1;31mError loading {input_file}: {e}\033[0m")
        sys.exit(-1)


def copy_build_files():
    # Copy build scripts to project root
    shutil.copy(
        os.path.abspath(os.path.join(root_path, "build", "make.py")),
        os.path.abspath(os.path.join(root_path, "make.py"))
    )
    shutil.copy(
        os.path.abspath(os.path.join(root_path, "build", "lunch.py")),
        os.path.abspath(os.path.join(root_path, "lunch.py"))
    )
    shutil.copy(
        os.path.abspath(os.path.join(root_path, "build", "analyze_map.py")),
        os.path.abspath(os.path.join(root_path, "analyze_map.py"))
    )
    # Copy CMakeLists.txt to aicos/
    cmake_src = os.path.abspath(os.path.join(root_path, "build", "cmake", "CMakeLists.txt"))
    cmake_dst = os.path.abspath(os.path.join(aicos_path, "CMakeLists.txt"))
    
    # Ensure aicos/ directory exists
    os.makedirs(aicos_path, exist_ok=True)
    
    if os.path.exists(cmake_src):
        shutil.copy(cmake_src, cmake_dst)
    else:
        print(f"\033[1;33mWarning: {cmake_src} not found. Skipping CMakeLists.txt copy.\033[0m")


def analysis_board_info(json_path):
    global board_index
    data = read_json_file(json_path)
    info = data.get("Board info", {})

    for chip_name, chip_value in info.items():
        for board_info in chip_value:
            # Safely extract fields (order-independent)
            board_name = board_info.get("project board name", "unknown")
            comment = board_info.get("Comments", "")
            
            print("\033[1;32m-- %2d %-36s\033[0m   \033[36m/* %s */\033[0m" 
                  % (board_index, board_name, comment))
            board_index += 1


if __name__ == '__main__':
    copy_build_files()

    print("\033[1;33m============================ support boards ============================")

    found_any = False
    # Walk through all subdirectories of targets/
    for dirpath, dirnames, filenames in os.walk(board_info_path):
        dirnames.sort()  # Sort for consistent order
        for filename in filenames:
            if filename == "board_info.json":
                json_full_path = os.path.join(dirpath, filename)
                analysis_board_info(json_full_path)
                found_any = True

    if not found_any:
        print("\033[1;31mNo 'board_info.json' found in 'targets/' directory!\033[0m")
        print("Please check your project structure.")