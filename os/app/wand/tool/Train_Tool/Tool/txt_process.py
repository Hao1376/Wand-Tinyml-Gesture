import os

# 设置你的数据文件夹路径
current_dir = os.path.dirname(os.path.abspath(__file__))
folder = os.path.join(current_dir, "..", "New_Data")

for filename in os.listdir(folder):
    if filename.endswith(".txt"):  # 只处理 .txt 文件
        filepath = os.path.join(folder, filename)
        
        # 读取所有行
        with open(filepath, 'r', encoding='utf-8') as f:
            lines = f.readlines()
        
        # 如果文件非空，跳过第一行并写回
        if len(lines) > 1:
            with open(filepath, 'w', encoding='utf-8') as f:
                f.writelines(lines[1:])
            print(f"已删除 {filename} 的第一行")
        elif len(lines) == 1:
            # 如果只有1行（比如只剩 "IMU"），清空文件
            open(filepath, 'w').close()
            print(f"{filename} 只有一行，已清空")
print("\n所有文件处理完成！")