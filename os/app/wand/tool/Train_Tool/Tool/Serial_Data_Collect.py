import serial
import serial.tools.list_ports
import os
import subprocess

def list_serial_ports():
    ports = serial.tools.list_ports.comports()
    if not ports:
        print("未检测到串口设备")
        return []
    print("\n可用串口:")
    for i, p in enumerate(ports):
        print(f"  [{i}] {p.device} - {p.description}")
    return [p.device for p in ports]

def is_valid_data_line(line):
    # 1. 去除首尾空白符
    line = line.strip()
    if not line:
        return False
    
    # 2. 核心修改：指定按逗号分割
    # 注意：你的数据一行有 7 个数值（四元数+欧拉角？），所以这里期望长度是 7
    parts = line.split(',')
    
    # 3. 容错处理：如果行尾有逗号，split 会产生一个空元素，将其移除
    if len(parts) > 7 and parts[-1] == '':
        parts = parts[:-1]
        
    # 4. 检查数量是否为 7 (根据你的日志，一行有7个数据)
    # 如果你只想取前4个，或者后3个，可以在这里调整数字
    if len(parts) != 7:
        return False
        
    # 5. 尝试转换为浮点数
    try:
        [float(x) for x in parts]
        return True
    except ValueError:
        return False

def main():
    current_dir = os.path.dirname(os.path.abspath(__file__))
    save_dir = os.path.join(current_dir, "..", "New_Data")
    if not os.path.exists(save_dir):
        os.makedirs(save_dir)
        print(f"已创建保存目录: {save_dir}")
    
    available_ports = list_serial_ports()
    if not available_ports:
        return

    try:
        idx = int(input("\n 选择串口号: "))
        port = available_ports[idx]
    except (ValueError, IndexError):
        print("无效选择")
        return

    BAUD_RATE = 115200
    MAX_FILES = 30
    prefix = input("\n输入文件名前缀（如 circle）: ").strip() or "data"

    try:
        ser = serial.Serial(port, BAUD_RATE, timeout=2)
        print(f"\n已连接 {port} @ {BAUD_RATE}")
        print("等待 IMU 数据...（请按设备按钮发送）")

        file_count = 0
        buffer = ""
        collecting = False
        current_block = []

        while file_count < MAX_FILES:
            # 读取所有可用数据
            if ser.in_waiting > 0:
                try:
                    raw = ser.read(ser.in_waiting)
                    text = raw.decode('utf-8', errors='ignore')
                    buffer += text
                except Exception:
                    continue

            # 按 \r\n 分割，保留不完整行
            lines = buffer.split('\r\n')
            buffer = lines[-1]  # 最后一个可能是不完整的
            full_lines = [line.strip() for line in lines[:-1] if line.strip()]

            for line in full_lines:
                if line.upper() == "IMU":
                    # 开始收集新块
                    current_block = ["IMU"]
                    collecting = True
                    # print("检测到 IMU，开始收集数据...") # 可以注释掉以减少刷屏
                elif collecting:
                    if is_valid_data_line(line):
                        current_block.append(line)
                        if len(current_block) == 151:
                            # 验证后 150 行
                            valid = all(is_valid_data_line(ln) for ln in current_block[1:])
                            if valid:
                                file_count += 1
                                filename = os.path.join(save_dir, f"{prefix}_{file_count}.txt")
                                with open(filename, "w", encoding='utf-8') as f:
                                    f.write("\n".join(current_block) + "\n")
                                print(f"已保存第 {file_count}/{MAX_FILES}: {filename}")
                            else:
                                print("数据块校验失败，跳过")

                            # 重置状态
                            collecting = False
                            current_block = []
                    else:
                        # 修改点：遇到无效行，只打印警告，不直接放弃整个块
                        # 这样可以防止因为蓝牙偶尔的一个乱码导致整个采集失败
                        print(f"跳过无效行: {line}")
                        # 注意：这里不重置 collecting = False，允许后续数据继续进入
                        # 如果你希望遇到坏数据就彻底重来，可以保留原来的逻辑

    except KeyboardInterrupt:
        print("\n用户中断")
    except Exception as e:
        print(f"\n错误: {e}")
        import traceback
        traceback.print_exc()
    finally:
        if 'ser' in locals() and ser.is_open:
            ser.close()
        print(f"\n共保存 {file_count} 个文件")

def data_preprocess():
    print("\n" + "="*30)
    print("正在启动数据整理脚本...")
    print("="*30)
    try:
        script_dir = os.path.dirname(os.path.abspath(__file__))
        process_script = os.path.join(script_dir, "txt_process.py")
        
        if os.path.exists(process_script):
            subprocess.run(["python", process_script])
        else:
            print(f"警告：未找到处理脚本 {process_script}，跳过自动处理。")
            
    except Exception as e:
        print(f"启动处理脚本失败: {e}")

    input("\n所有任务完成。按回车键退出...")

if __name__ == "__main__":
    main()
    data_preprocess()