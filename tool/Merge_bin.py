# Merge_bin.py
import os
from pathlib import Path
import re

# Flash 基地址（STM32）
FLASH_BASE = 0x08000000

def _parse_memory_block(ld_content: str):
    """从链接脚本内容中解析 MEMORY 块"""
    memory_match = re.search(r'MEMORY\s*{([^}]*)}', ld_content, re.DOTALL | re.IGNORECASE)
    if not memory_match:
        raise ValueError("No MEMORY block found in linker script!")

    regions = {}
    for line in memory_match.group(1).splitlines():
        line = line.strip()
        if not line or line.startswith('/*'):
            continue

        match = re.match(
            r'^(\w+)\s*\([^)]*\)\s*:\s*ORIGIN\s*=\s*(0x[0-9A-Fa-f]+)\s*,\s*LENGTH\s*=\s*([0-9]+)([KMG]?)',
            line
        )
        if match:
            name = match.group(1)
            origin = int(match.group(2), 16)
            length_val = int(match.group(3))
            unit = match.group(4).upper()
            multiplier = {'K': 1024, 'M': 1024**2, 'G': 1024**3}.get(unit, 1)
            regions[name] = {"origin": origin, "length": length_val * multiplier}
    return regions

def entry(board_name: str, flash_size_kb: int, root_path: str = "."):
    """
    合并 final_output 下的 .bin 文件为完整固件镜像。
    规则：
      - bootloader.bin → BOOTLOADER
      - error_main.bin → ERROR_MAIN
      - 剩下的唯一一个 .bin → APP_A（无论文件名）
    注意：APP_A 不做大小或 Flash 边界检查，只按地址写入。
    """
    root = Path(root_path).resolve()
    final_output = root / "out" / board_name / "final_output"

    if not final_output.exists():
        print(f"[WARN] final_output directory not found: {final_output}")
        return

    ld_files = list(final_output.glob("*.ld"))
    if not ld_files:
        print(f"[WARN] No .ld file in {final_output}, skipping merge.")
        return

    try:
        with open(ld_files[0], 'r', encoding='utf-8') as f:
            ld_content = f.read()
        regions = _parse_memory_block(ld_content)
    except Exception as e:
        print(f"[ERROR] Failed to parse linker script: {e}")
        return

    # 检查必需区域是否存在
    required_regions = ["BOOTLOADER", "ERROR_MAIN"]
    addresses = {}
    for region in required_regions:
        if region in regions:
            addresses[region] = regions[region]["origin"]
        else:
            print(f"[ERROR] Required region '{region}' not found in linker script")
            return

    # 记录 APP_A 地址（如果存在）
    if "APP_A" in regions:
        addresses["APP_A"] = regions["APP_A"]["origin"]
    else:
        print("[ERROR] Region 'APP_A' not found in linker script")
        return

    # 加载所有 .bin 文件
    bin_files = list(final_output.glob("*.bin"))
    if len(bin_files) != 3:
        print(f"[WARN] Expected exactly 3 .bin files, but found {len(bin_files)}. Skipping smart merge.")
        _fallback_merge(bin_files, addresses, final_output, flash_size_kb, root)
        return

    # 匹配 bootloader 和 error_main
    assigned = {}
    remaining_bins = []

    for bin_file in bin_files:
        name_lower = bin_file.stem.lower()
        if name_lower == "bootloader":
            assigned["BOOTLOADER"] = bin_file
        elif name_lower == "error_main":
            assigned["ERROR_MAIN"] = bin_file
        else:
            remaining_bins.append(bin_file)

    if len(assigned) != 2 or len(remaining_bins) != 1:
        print("[WARN] Could not identify bootloader.bin and error_main.bin uniquely.")
        _fallback_merge(bin_files, addresses, final_output, flash_size_kb, root)
        return

    # 自动分配最后一个给 APP_A
    app_bin = remaining_bins[0]
    assigned["APP_A"] = app_bin
    print(f"  → Auto-assigned '{app_bin.name}' to APP_A")

    # 创建 Flash 镜像
    flash_size = flash_size_kb * 1024
    flash_image = bytearray(b'\xff' * flash_size)
    written = False

    for region_name, bin_file in assigned.items():
        if region_name not in addresses:
            print(f"[WARN] Region '{region_name}' not in linker script, skip {bin_file.name}")
            continue

        origin = addresses[region_name]
        offset = origin - FLASH_BASE

        with open(bin_file, 'rb') as f:
            data = f.read()

        if region_name in ("BOOTLOADER", "ERROR_MAIN"):
            # 严格检查这两个区域
            if offset < 0 or offset >= flash_size:
                print(f"[ERROR] Offset 0x{offset:X} out of range for {bin_file.name}")
                continue
            if offset + len(data) > flash_size:
                print(f"[ERROR] {bin_file.name} exceeds flash boundary!")
                continue
            flash_image[offset:offset + len(data)] = data
            print(f"  → Merged {bin_file.name} at 0x{offset:08X} (region: {region_name})")
            written = True

        elif region_name == "APP_A":
            # ✅ 关键修改：APP_A 只要 offset >= 0，就写（最多写到 flash 结尾）
            if offset < 0:
                print(f"[SKIP] APP_A has negative offset: 0x{offset:X}")
                continue

            # 如果 offset 在 flash 范围内，尽可能写入
            if offset < flash_size:
                end = min(offset + len(data), flash_size)
                flash_image[offset:end] = data[:end - offset]
                print(f"  → Merged {bin_file.name} at 0x{offset:08X} (APP_A, no size check)")
                written = True
            else:
                print(f"  → [INFO] APP_A starts beyond flash (offset 0x{offset:08X}), skipped")
                # 不写入，但也不报错

    if written:
        output_file = final_output / "firmware_full.bin"
        with open(output_file, 'wb') as f:
            f.write(flash_image)
        print(f"[OK] Full firmware saved: {output_file.relative_to(root)}")
    else:
        print("[INFO] No files merged.")


def _fallback_merge(bin_files, addresses, final_output, flash_size_kb, root):
    """回退到原始的基于文件名匹配的逻辑（仍对所有区域做边界检查）"""
    print("[INFO] Falling back to filename-based matching...")
    flash_size = flash_size_kb * 1024
    flash_image = bytearray(b'\xff' * flash_size)
    written = False

    for bin_file in bin_files:
        region_name = bin_file.stem.upper()
        if region_name in addresses:
            origin = addresses[region_name]
            offset = origin - FLASH_BASE
            if 0 <= offset < flash_size:
                with open(bin_file, 'rb') as f:
                    data = f.read()
                if offset + len(data) <= flash_size:
                    flash_image[offset:offset + len(data)] = data
                    print(f"  → Fallback merged {bin_file.name} at 0x{offset:08X}")
                    written = True

    if written:
        output_file = final_output / "firmware_full.bin"
        with open(output_file, 'wb') as f:
            f.write(flash_image)
        print(f"[OK] Full firmware (fallback) saved: {output_file.relative_to(root)}")