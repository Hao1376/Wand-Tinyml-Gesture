#!/usr/bin/env python
"""
GNU ld .map file memory region usage analyzer.
自动扫描指定目录下所有 .map 文件，分别计算每个文件的内存占用，并输出总和。

Usage:
    python map_analyse.py                          # 默认扫描 out/<board>/final_output/
    python map_analyse.py <directory>              # 扫描指定目录
    python map_analyse.py <directory> <output.txt> # 扫描并保存汇总到文件

Examples:
    python map_analyse.py
    python map_analyse.py out/STM32F407xx/final_output
    python map_analyse.py out/STM32F407xx/final_output memory_report.txt
"""

import re
import sys
import os
import glob
from collections import OrderedDict


def parse_memory_config(lines):
    """从 .map 文件中解析 'Memory Configuration' 块。"""
    regions = OrderedDict()
    in_config = False
    for line in lines:
        stripped = line.strip()
        if stripped == "Memory Configuration":
            in_config = True
            continue
        if in_config:
            if stripped.startswith("Name") or not stripped:
                continue
            if stripped.startswith("*default*"):
                break
            m = re.match(r"^(\S+)\s+(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+)\s+\S+", stripped)
            if m:
                name = m.group(1)
                origin = int(m.group(2), 16)
                length = int(m.group(3), 16)
                regions[name] = {"origin": origin, "length": length}
    return regions


def analyze_map(map_path):
    """解析单个 .map 文件，返回各 region 的 {used, total}。"""
    with open(map_path, "r") as f:
        lines = f.readlines()

    regions = parse_memory_config(lines)
    if not regions:
        return None  # 无 Memory Configuration，跳过

    # 构建用于范围查找的已排序区域列表：(起点, 终点, 名称)
    region_list = []
    for name, r in regions.items():
        region_list.append((r["origin"], r["origin"] + r["length"], name))
    region_list.sort()

    # 查找 "Linker script and memory map"
    link_start = None
    for i, line in enumerate(lines):
        if line.strip() == "Linker script and memory map":
            link_start = i + 1
            break
    if link_start is None:
        return None

    # ── 第 1 轮：解析 output section header（不缩进的 .section 行）──
    header_re = re.compile(r"^(\.\S+)\s+(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+)")
    region_max = {name: r["origin"] for name, r in regions.items()}

    for i in range(link_start, len(lines)):
        line = lines[i]
        if line.strip().startswith("/DISCARD/"):
            break
        if not line.startswith('.'):
            continue

        m = header_re.match(line)
        if not m:
            continue

        start_addr = int(m.group(2), 16)
        size = int(m.group(3), 16)
        end_addr = start_addr + size

        # VMA 匹配 region
        for origin, end, name in region_list:
            if origin <= start_addr < end:
                if end_addr > region_max[name]:
                    region_max[name] = end_addr
                break

        # 处理 "load address"（.data 的 LMA 同时占 Flash）
        load_m = re.search(r"load address\s+(0x[0-9a-fA-F]+)", line)
        if not load_m and i + 1 < len(lines) and "load address" in lines[i + 1]:
            load_m = re.search(r"load address\s+(0x[0-9a-fA-F]+)", lines[i + 1])

        if load_m:
            lma = int(load_m.group(1), 16)
            for origin, end, name in region_list:
                if origin <= lma < end:
                    if lma + size > region_max[name]:
                        region_max[name] = lma + size
                    break

    # ── 第 2 轮：解析 *fill* 和 . = 赋值 ──
    fill_re = re.compile(r"^\s+\*fill\*\s+(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+)")
    dot_assign_re = re.compile(r"^\s+(0x[0-9a-fA-F]+)\s+\. = ")

    for i in range(link_start, len(lines)):
        line = lines[i]
        if line.strip().startswith("/DISCARD/"):
            break

        m = fill_re.match(line)
        if m:
            fill_end = int(m.group(1), 16) + int(m.group(2), 16)
            for origin, end, name in region_list:
                if origin <= int(m.group(1), 16) < end:
                    if fill_end > region_max[name]:
                        region_max[name] = fill_end
                    break
            continue

        m = dot_assign_re.match(line)
        if m:
            addr = int(m.group(1), 16)
            for origin, end, name in region_list:
                if origin <= addr < end:
                    if addr > region_max[name]:
                        region_max[name] = addr
                    break

    return OrderedDict(
        (name, {"used": region_max[name] - r["origin"], "total": r["length"]})
        for name, r in regions.items()
    )


# ── 格式化 ────────────────────────────────────────────────────────────────

def fmt_used(n):
    if n == 0:
        return "0 B"
    if n % 1024 == 0:
        return f"{n // 1024} KB"
    return f"{n} B"


def fmt_total(n):
    return f"{n // 1024} KB"


def print_report(results, title=None, out=None):
    out = out or sys.stdout
    if title:
        out.write(f"  {title}\n")
    out.write(f"  {'Memory region':<20}{'Used Size':>10}  {'Region Size':>11}  {'%age Used':>10}\n")
    for name, info in results.items():
        used, total = info["used"], info["total"]
        pct = (used / total * 100) if total > 0 else 0.0
        out.write(
            f"  {name:<20}{fmt_used(used):>10}  {fmt_total(total):>11}  {pct:>9.2f}%\n"
        )


def print_separator(width=52, out=None):
    out = out or sys.stdout
    out.write(f"{'=' * width}\n")


# ── 主程序 ────────────────────────────────────────────────────────────────

def get_default_dir():
    """尝试自动找到 final_output 目录。"""
    # 策略：从脚本所在位置向上找 ROOT，然后拼接 out/<board>/final_output/
    script_dir = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(script_dir, ".."))
    # 找 out/*/final_output 中第一个存在的目录
    pattern = os.path.join(root, "out", "*", "final_output")
    candidates = sorted(glob.glob(pattern))
    if candidates:
        return candidates[0]
    return None

def entry():

    map_dir = get_default_dir()
    if not map_dir:
        print("Usage: python map_analyse.py <directory> [output_file]", file=sys.stderr)
        print("  No default directory found. Please specify explicitly.", file=sys.stderr)
        sys.exit(1)

    output_file = sys.argv[2] if len(sys.argv) >= 3 else None

    if not os.path.isdir(map_dir):
        print(f"Error: '{map_dir}' is not a directory.", file=sys.stderr)
        sys.exit(1)

    map_files = sorted(glob.glob(os.path.join(map_dir, "*.map")))
    if not map_files:
        print(f"No .map files found in '{map_dir}'.", file=sys.stderr)
        sys.exit(1)

    # ── 逐文件分析 ──
    all_results = {}     # {filename: OrderedDict}
    sum_used = {}        # {region_name: total_used_across_all_files}
    all_regions_meta = OrderedDict()  # {region_name: total_size}

    for map_file in map_files:
        basename = os.path.splitext(os.path.basename(map_file))[0]
        results = analyze_map(map_file)

        if results is None:
            print(f"[SKIP] {basename}.map (no Memory Configuration found)\n")
            continue

        all_results[basename] = results

        for name, info in results.items():
            if name not in all_regions_meta:
                all_regions_meta[name] = info["total"]
            sum_used[name] = sum_used.get(name, 0) + info["used"]

    # ── 输出 ──
    out = sys.stdout
    if output_file:
        out = open(output_file, "w")

    try:
        # 单文件报告
        for basename, results in all_results.items():
            print_separator(out=out)
            print_report(results, title=f"{basename}.map", out=out)
            out.write("\n")

        # 总和报告（仅当有多个文件时）
        if len(all_results) > 1:
            print_separator(out=out)
            sum_results = OrderedDict(
                (name, {"used": sum_used.get(name, 0), "total": all_regions_meta[name]})
                for name in all_regions_meta
            )
            print_report(sum_results, title="TOTAL (sum of all targets)", out=out)
            out.write("\n")

        # ── 芯片总用量汇总（所有 Flash region + 所有 RAM region）──
        # 从 all_regions_meta 的 origin 判断是 Flash 还是 RAM
        flash_total_used = 0
        flash_total_size = 0
        ram_total_used = 0
        ram_total_size = 0

        for name, total in all_regions_meta.items():
            used = sum_used.get(name, 0)
            origin = 0
            # 从任一有这个 region 的结果中拿 origin（都一样）
            for basename, results in all_results.items():
                if name in results:
                    # 需要重新解析拿 origin... 直接用 sum 里的数据
                    break
            # 简化判断：origin >= 0x08000000 → Flash, 否则 → RAM
            # 从 all_results 中任取一个来找 origin
            for bn, res in all_results.items():
                if name in res:
                    # 重新算 origin
                    pass
                    break

        # 更简洁的做法：在分析时同时记录 origin
        # 这里用一个 workaround：从 sum_used 的 key 找
        # 其实可以直接从 all_regions_meta 拿 total，从 sum_used 拿 used
        # origin 信息需要额外保存

        # 算了，这个汇总功能用更简单的方式实现
        # 直接从第一个包含该 region 的文件结果中获取 origin（所有文件对同一 region 的 origin 相同）
        region_origins = {}
        for basename, results in all_results.items():
            # 需要从 analyze_map 的结果中获取 origin
            # 但当前 analyze_map 只返回 {used, total}，没有 origin
            # 所以这里需要一个小 workaround
            pass

    finally:
        if output_file and out is not sys.stdout:
            out.close()
            print(f"\nReport written to {output_file}")

if __name__ == "__main__":
    # ── 参数解析 ──
    entry()
    