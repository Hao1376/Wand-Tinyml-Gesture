#!/usr/bin/env python3
"""
手势识别模型训练脚本 (7维输入：四元数+加速度)
输入：(150, 7) -> [qw, qx, qy, qz, ax, ay, az]  <-- 修改点
输出：3 类手势分类
"""

import os
import numpy as np
import tensorflow as tf
from sklearn.model_selection import train_test_split
from glob import glob
from sklearn.manifold import TSNE
import matplotlib.pyplot as plt

# ==================== 配置 ====================
DATA_DIR = "../New_Data"           
WINDOW_SIZE = 150               
NUM_CLASSES = 3                 
EPOCHS = 200                    
BATCH_SIZE = 4                  
MODEL_SAVE_PATH = "../Out/gesture_model.h5"
TFLITE_PATH = "../Out/gesture_model.tflite"
C_ARRAY_PATH = "../Out/model_data.h"

# 类别映射
LABEL_MAP = {
    'circle': 0,
    'no_motion': 1,
    'sqa': 2
}

# ==================== 数据加载 ====================
def load_sample(filepath):
    """加载单个样本，统一长度为 WINDOW_SIZE"""
    data = np.loadtxt(filepath, delimiter=',')
    
    # 确保是 2D 数组
    if data.ndim == 1:
        data = data.reshape(1, -1)
    
    # 检查维度
    if data.shape[1] != 7:
        raise ValueError(f"Expected 7 columns (qw,qx,qy,qz,ax,ay,az), got {data.shape[1]}")
    
    n_frames = len(data)
    
    if n_frames > WINDOW_SIZE:
        # 取中间段
        start = (n_frames - WINDOW_SIZE) // 2
        data = data[start:start+WINDOW_SIZE]
    elif n_frames < WINDOW_SIZE:
        # 末尾补零
        pad = np.zeros((WINDOW_SIZE - n_frames, 7))
        data = np.vstack([data, pad])
    
    return data.astype(np.float32)  # shape: (150, 7)


def augment_data(sequence, noise_scale=0.02):
    """
    数据增强：添加小噪声 + 随机时间偏移
    sequence shape: (150, 7)
    """
    augmented = sequence.copy()
    
    # 四元数部分加噪声并重新归一化
    q_noise = np.random.randn(WINDOW_SIZE, 4) * noise_scale
    augmented[:, :4] += q_noise
    norms = np.sqrt(np.sum(augmented[:, :4]**2, axis=1, keepdims=True))
    augmented[:, :4] = augmented[:, :4] / (norms + 1e-8)
    
    # 加速度部分加噪声
    a_noise = np.random.randn(WINDOW_SIZE, 3) * noise_scale * 0.1
    augmented[:, 4:] += a_noise
    
    # 随机循环移位 (稍微扩大移位范围以适应更长的序列)
    if np.random.rand() > 0.5:
        shift = np.random.randint(-15, 15)  # 【修改】从 -10~10 扩大到 -15~15
        augmented = np.roll(augmented, shift, axis=0)
    
    return augmented


def load_dataset(augment=True, augment_factor=3):
    """加载整个数据集，可选数据增强"""
    X = []
    y = []
    
    for class_name, label in LABEL_MAP.items():
        pattern = os.path.join(DATA_DIR, f"{class_name}_*.txt")
        files = glob(pattern)
        
        print(f"加载 {class_name}: {len(files)} 个样本")
        
        for filepath in files:
            try:
                data = load_sample(filepath)
                X.append(data)
                y.append(label)
                
                # 数据增强
                if augment:
                    for _ in range(augment_factor - 1):
                        aug_data = augment_data(data)
                        X.append(aug_data)
                        y.append(label)
                        
            except Exception as e:
                print(f"  加载失败 {filepath}: {e}")
    
    X = np.array(X)  # shape: (N, 150, 7)
    y = np.array(y)
    
    # One-hot 编码
    y = tf.keras.utils.to_categorical(y, NUM_CLASSES)
    
    return X, y


# ==================== 可视化 ====================
def visualize_data(X, y):
    X_flat = X.reshape(len(X), -1)  # (N, 1050) -> 150 * 7
    
    print("计算 t-SNE...")
    X_tsne = TSNE(n_components=2, random_state=42, perplexity=30).fit_transform(X_flat)
    
    plt.figure(figsize=(10, 8))
    colors = ['red', 'blue', 'green']
    labels = ['circle', 'no_motion', 'sqa']
    
    for i in range(NUM_CLASSES):
        mask = np.argmax(y, axis=1) == i
        plt.scatter(X_tsne[mask, 0], X_tsne[mask, 1], 
                   c=colors[i], label=labels[i], alpha=0.6)
    
    plt.legend()
    plt.title('t-SNE Visualization (Quaternion + Accel)')
    plt.xlabel('t-SNE 1')
    plt.ylabel('t-SNE 2')
    plt.savefig('tsne_visualization.png', dpi=150)
    plt.show()
    print("可视化已保存: tsne_visualization.png")



def create_model():
    model = tf.keras.Sequential([
        # 输入层: (150, 7)
        tf.keras.layers.Conv1D(16, 5, padding='same', activation='relu',input_shape=(WINDOW_SIZE, 7)),
        tf.keras.layers.MaxPooling1D(2),
        
        tf.keras.layers.Conv1D(32, 3, padding='same', activation='relu'),
        tf.keras.layers.MaxPooling1D(2),
        
        tf.keras.layers.Conv1D(64, 3, padding='same', activation='relu'),
        tf.keras.layers.GlobalAveragePooling1D(),
        
        tf.keras.layers.Dense(32, activation='relu'),
        tf.keras.layers.Dense(NUM_CLASSES, activation='softmax')
    ])
    
    model.compile(
        optimizer=tf.keras.optimizers.Adam(learning_rate=0.001),
        loss='categorical_crossentropy',
        metrics=['accuracy']
    )
    
    return model


# ==================== 量化转换 ====================
def convert_to_tflite(model, representative_data):
    """转换为 INT8 量化的 TFLite 模型"""
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    
    def representative_dataset():
        for i in range(min(200, len(representative_data))):
            sample = representative_data[i:i+1].astype(np.float32)
            yield [sample]
    
    converter.representative_dataset = representative_dataset
    converter.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    converter.inference_input_type = tf.int8
    converter.inference_output_type = tf.int8
    
    tflite_model = converter.convert()
    return tflite_model


def save_c_array(tflite_model, filepath):
    """保存为 C 数组格式"""
    c_array = ', '.join(f'0x{b:02x}' for b in tflite_model)
    
    header = f'''#ifndef MODEL_DATA_H
#define MODEL_DATA_H

const unsigned char gesture_model_tflite[] = {{
    {c_array}
}};
const int gesture_model_tflite_len = {len(tflite_model)};

#endif /* MODEL_DATA_H */
'''
    
    with open(filepath, 'w') as f:
        f.write(header)
    
    print(f"C 数组已保存: {filepath} ({len(tflite_model)} bytes)")


# ==================== 主程序 ====================
def main():
    print("=" * 50)
    print("手势识别模型训练 (7维输入: 四元数+加速度)")
    print(f"窗口大小: {WINDOW_SIZE}") # 打印确认
    print("=" * 50)
    
    # 1. 加载数据
    print("\n[1/6] 加载数据...")
    X, y = load_dataset(augment=True, augment_factor=3)
    print(f"数据形状: X={X.shape}, y={y.shape}")
    
    # 2. 可视化数据分布
    print("\n[2/6] 可视化数据分布...")
    visualize_data(X, y)
    
    # 3. 划分训练集/测试集
    print("\n[3/6] 划分数据集...")
    X_train, X_test, y_train, y_test = train_test_split(
        X, y, test_size=0.2, random_state=42, stratify=np.argmax(y, axis=1)
    )
    print(f"训练集: {len(X_train)}, 测试集: {len(X_test)}")
    
    # 4. 训练模型
    print("\n[4/6] 训练模型...")
    model = create_model()
    model.summary()
    
    early_stop = tf.keras.callbacks.EarlyStopping(
        monitor='val_accuracy',
        patience=30,
        restore_best_weights=True,
        verbose=1
    )
    
    lr_reduce = tf.keras.callbacks.ReduceLROnPlateau(
        monitor='val_loss',
        factor=0.5,
        patience=10,
        min_lr=1e-6,
        verbose=1
    )
    
    history = model.fit(
        X_train, y_train,
        validation_split=0.2,
        epochs=EPOCHS,
        batch_size=BATCH_SIZE,
        callbacks=[early_stop, lr_reduce],
        verbose=1
    )
    
    # 5. 评估模型
    print("\n[5/6] 评估模型...")
    loss, acc = model.evaluate(X_test, y_test, verbose=0)
    print(f"测试集准确率: {acc:.4f}")
    
    from sklearn.metrics import classification_report
    y_pred = model.predict(X_test, verbose=0)
    y_true_labels = np.argmax(y_test, axis=1)
    y_pred_labels = np.argmax(y_pred, axis=1)
    print("\n分类报告:")
    print(classification_report(y_true_labels, y_pred_labels, 
                               target_names=['circle', 'no_motion', 'sqa']))
    
    model.save(MODEL_SAVE_PATH)
    print(f"模型已保存: {MODEL_SAVE_PATH}")
    
    # 6. 转换为 TFLite
    print("\n[6/6] 转换为 TFLite (INT8 量化)...")
    tflite_model = convert_to_tflite(model, X_train)
    
    with open(TFLITE_PATH, 'wb') as f:
        f.write(tflite_model)
    print(f"TFLite 模型已保存: {TFLITE_PATH} ({len(tflite_model)} bytes)")
    
    save_c_array(tflite_model, C_ARRAY_PATH)
    
    print("\n" + "=" * 50)
    print("训练完成!")
    print("=" * 50)
    
    # 验证量化模型
    print("\n验证量化模型...")
    interpreter = tf.lite.Interpreter(model_content=tflite_model)
    interpreter.allocate_tensors()
    
    input_details = interpreter.get_input_details()
    output_details = interpreter.get_output_details()
    
    print(f"输入类型: {input_details[0]['dtype']}")
    print(f"输出类型: {output_details[0]['dtype']}")
    
    correct = 0
    for i in range(len(X_test)):
        test_sample = X_test[i:i+1]
        input_scale, input_zero_point = input_details[0]['quantization']
        test_sample_int8 = (test_sample / input_scale + input_zero_point).astype(np.int8)
        
        interpreter.set_tensor(input_details[0]['index'], test_sample_int8)
        interpreter.invoke()
        output = interpreter.get_tensor(output_details[0]['index'])
        
        pred = np.argmax(output)
        true = np.argmax(y_test[i])
        if pred == true:
            correct += 1
    
    quant_acc = correct / len(X_test)
    print(f"量化模型测试准确率: {quant_acc:.4f}")


if __name__ == "__main__":
    main()