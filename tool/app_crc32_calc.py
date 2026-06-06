#!/usr/bin/env python
# -*- coding: utf-8 -*-
import zlib
import os
from pathlib import Path

def Algorithm(file_path):
    file_size = os.path.getsize(file_path)
    with open(file_path, 'rb') as f:
        data = f.read()
    crc32_value = zlib.crc32(data) & 0xFFFFFFFF
    return crc32_value, file_size

def calc_bin(board_name, root_path=None):
    """
    计算 final_output 目录下所有 .bin 文件的 CRC32
    
    :param board_name: 板子名称，如 "STM32F407xx"
    :param root_path: 项目根目录（包含 out/ 的目录），默认为调用者所在目录的父级
    """
    if not board_name or board_name == "unknown":
        print("无效的 board_name，跳过 CRC32 计算。")
        return

    if root_path is None:
        # 如果没传 root_path，默认使用调用此函数的脚本所在目录的父目录
        root_path = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
    folder = Path(root_path) / "out" / board_name / "final_output"

    if not folder.exists():
        print(f"错误：目录 '{folder}' 不存在。")
        return
    if not folder.is_dir():
        print(f"错误：'{folder}' 不是一个目录。")
        return

    bin_files = [f for f in folder.iterdir() if f.is_file() and f.suffix.lower() == '.bin']
    if not bin_files:
        print(f"在 '{folder}' 中没有找到任何 .bin 文件。")
        return

    bin_files.sort()
    print(f"\n扫描目录: {folder}\n")
    print(f"{'文件名':<30} {'大小 (字节)':<12} {'CRC32'}")
    print("-" * 60)

    for bin_file in bin_files:
        try:
            crc, size = Algorithm(bin_file)
            print(f"{bin_file.name:<30} {size:<12} 0x{crc:08X}")
        except Exception as e:
            print(f"{bin_file.name:<30}计算失败: {e}")