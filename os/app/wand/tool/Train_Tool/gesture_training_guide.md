# 手势识别模型训练详解

## 一、问题背景与核心挑战

### 1.1 原始困境
最初使用纯四元数（4维）作为输入时，模型无法区分三类手势：
- **circle（画圆）**：设备旋转，四元数变化明显
- **no_motion（静止）**：姿态不变，四元数稳定
- **sqa（画方）**：**平移运动为主**，四元数几乎不变

**关键洞察**：四元数描述的是**姿态（旋转）**，无法捕捉**位置变化（平移）**。

### 1.2 物理原理
| 运动类型 | 四元数变化 | 加速度变化 | 角速度变化 |
|---------|-----------|-----------|-----------|
| 旋转（画圆） | ✅ 明显 | ⚠️ 向心加速度 | ✅ 明显 |
| 平移（画方） | ❌ 微弱 | ✅ 明显 | ⚠️ 手腕转动 |
| 静止 | ❌ 无 | ❌ 只有重力 | ❌ 无 |

**结论**：单一传感器模态无法覆盖所有运动类型，需要**多模态融合**。

---

## 二、数据工程

### 2.1 输入特征设计

最终选择 **7维输入**：
```
[qw, qx, qy, qz, ax, ay, az]
│  └── 四元数 ───┘  └── 加速度 ──┘
│      (姿态)         (平移+重力)
└─ 旋转信息          └─ 平移信息
```

**为什么不用欧拉角？**

- 欧拉角和四元数是**同一信息的不同表示**
- 如果运动没有旋转，欧拉角也不会变化
- 增加维度但不增加信息量 = 冗余

**为什么不用角速度？**

- 7维已经能解决问题
- 角速度会增加3维，模型更大
- 可作为后续优化方向

### 2.2 数据预处理

#### 时间窗口对齐
```python
WINDOW_SIZE = 150  # 固定150帧

if n_frames > WINDOW_SIZE:
    # 取中间段：保留最稳定的运动阶段
    start = (n_frames - WINDOW_SIZE) // 2
    data = data[start:start+WINDOW_SIZE]
elif n_frames < WINDOW_SIZE:
    # 末尾补零：避免前置零影响时序特征
    pad = np.zeros((WINDOW_SIZE - n_frames, 7))
    data = np.vstack([data, pad])
```

**设计考量**：
- **取中间段**：手势开始和结束通常有加速/减速，中间段最稳定
- **末尾补零**：CNN的卷积核会扫描整个序列，前置零会污染早期特征

#### 数据增强策略
```python
def augment_data(sequence, noise_scale=0.02):
    # 四元数加噪声 + 重新归一化
    q_noise = np.random.randn(100, 4) * noise_scale
    augmented[:, :4] += q_noise
    norms = np.sqrt(np.sum(augmented[:, :4]**2, axis=1, keepdims=True))
    augmented[:, :4] = augmented[:, :4] / (norms + 1e-8)
    
    # 加速度加噪声（幅度更小）
    a_noise = np.random.randn(100, 3) * noise_scale * 0.1
    augmented[:, 4:] += a_noise
    
    # 随机时间偏移（循环移位）
    shift = np.random.randint(-10, 10)
    augmented = np.roll(augmented, shift, axis=0)
```

**为什么这样做？**

| 增强操作 | 物理意义 | 目的 |
|---------|---------|------|
| 四元数噪声+归一化 | 模拟EKF估计误差 | 提高对传感器噪声的鲁棒性 |
| 加速度噪声 | 模拟加速度计噪声 | 同上 |
| 循环移位 | 时间偏移不变性 | 手势开始时间不影响识别 |

**增强因子 = 3**：原始30样本 → 增强后90样本，平衡数据量与真实性。

---

## 三、模型架构设计

### 3.1 网络结构
```python
def create_model():
    model = tf.keras.Sequential([
        # Block 1: 提取局部时序特征
        Conv1D(16, kernel_size=5, activation='relu'),
        MaxPooling1D(2),  # 100 -> 50
        
        # Block 2: 提取更高层模式
        Conv1D(32, kernel_size=3, activation='relu'),
        MaxPooling1D(2),  # 50 -> 25
        
        # Block 3: 深层特征
        Conv1D(64, kernel_size=3, activation='relu'),
        GlobalAveragePooling1D(),  # 25 -> 1 (替代Flatten，减少参数量)
        
        # 分类器
        Dense(32, activation='relu'),
        Dense(3, activation='softmax')
    ])
```

### 3.2 设计决策解析

#### 为什么用1D-CNN？
| 特性 | 1D-CNN | LSTM/GRU |
|-----|--------|----------|
| 参数量 | 少 | 多 |
| 推理速度 | 快（可并行） | 慢（串行） |
| 局部模式捕捉 | 强 | 弱 |
| 长程依赖 | 弱（但手势不需要） | 强 |

**手势识别的特点**：
- 局部运动模式（如"向上加速"）比长程依赖更重要
- MCU资源有限，CNN更高效

#### 卷积核尺寸选择
- **第一层 kernel=5**：覆盖约5帧的局部运动，捕捉基本动作单元
- **后续 kernel=3**：在降采样后的特征图上提取组合模式

#### 为什么用 GlobalAveragePooling？
```
传统: Flatten -> Dense  (25*64=1600维输入到Dense)
本文: GlobalAveragePooling -> Dense  (64维输入)
```

- **减少参数量**：降低过拟合风险
- **保持平移不变性**：特征位置不影响输出
- **适合嵌入式**：更小的模型体积

### 3.3 激活函数与归一化

**使用 ReLU，不用 BatchNorm/Dropout**：
- BatchNorm 在 MCU 上推理开销大
- Dropout 只在训练时用，推理时移除，收益有限
- ReLU 简单高效，配合早停策略足够

---

## 四、训练策略

### 4.1 损失函数与优化器
```python
model.compile(
    optimizer=Adam(learning_rate=0.001),
    loss='categorical_crossentropy',
    metrics=['accuracy']
)
```

**选择依据**：
- **Adam**：自适应学习率，对超参数不敏感，适合快速迭代
- **Categorical Crossentropy**：多分类标准选择

### 4.2 回调函数设计

#### 早停（Early Stopping）
```python
early_stop = EarlyStopping(
    monitor='val_accuracy',
    patience=30,           # 30轮不提升则停止
    restore_best_weights=True  # 回滚到最佳模型
)
```

**为什么 patience=30？**
- 数据量小（90样本），训练不稳定
- 给足时间让学习率衰减发挥作用
- 避免过早停止错过更好的收敛点

#### 学习率衰减
```python
lr_reduce = ReduceLROnPlateau(
    monitor='val_loss',
    factor=0.5,      # 衰减一半
    patience=10,     # 10轮loss不降则衰减
    min_lr=1e-6
)
```

**作用**：在损失平台期自动降低学习率，帮助模型跳出局部最优。

### 4.3 训练配置
```python
EPOCHS = 200
BATCH_SIZE = 4
validation_split = 0.2  # 训练集再分20%做验证
```

**小批次（batch=4）的原因**：
- 数据总量小，大批次导致更新频率低
- 小批次引入噪声，有正则化效果
- 适合小数据集的训练动态

---

## 五、模型量化

### 5.1 为什么要量化？
| 指标 | 浮点模型 | 量化后 | 收益 |
|-----|---------|-------|------|
| 模型大小 | ~100KB | ~25KB | 4x压缩 |
| 推理速度 | 基准 | 2-4x | 更快 |
| 内存占用 | 高 | 低 | 适合MCU |

### 5.2 量化配置
```python
def convert_to_tflite(model, representative_data):
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    
    # 启用默认优化（包含量化）
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    
    # 代表性数据集：用于确定量化范围
    def representative_dataset():
        for i in range(min(200, len(representative_data))):
            yield [representative_data[i:i+1].astype(np.float32)]
    
    converter.representative_dataset = representative_dataset
    
    # 强制全整数量化
    converter.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    converter.inference_input_type = tf.int8   # 输入INT8
    converter.inference_output_type = tf.int8  # 输出INT8
    
    return converter.convert()
```

### 5.3 量化原理简述

**Post-Training Quantization（训练后量化）**：
1. 统计代表性数据的激活值范围
2. 将 float32 权重映射到 int8：`int8 = (float32 / scale) + zero_point`
3. 推理时用整数运算，最后反量化回浮点

**为什么用 representative_dataset？**
- 不同输入数据的激活范围不同
- 用训练数据作为代表，确保量化参数覆盖实际场景

---

## 六、结果分析与验证

### 6.1 最终性能
```
测试集准确率: 96.3%

分类报告:
              precision    recall  f1-score
      circle       0.90      1.00      0.95
   no_motion       1.00      1.00      1.00
         sqa       1.00      0.89      0.94
```

### 6.2 结果解读

**no_motion 完美识别**：静止状态特征最稳定，四元数+加速度都有明显模式。

**circle 100% 召回**：所有画圆动作都被识别，没有漏检。

**sqa 89% 召回**：少量画方被误判为画圆，因为两者在某些运动阶段加速度模式相似。

**混淆分析**：
- circle 和 sqa 的混淆是预期内的——都是周期性运动
- 实际应用中可通过**后处理**（如状态机、投票窗口）进一步消除抖动

---

## 七、关键经验总结

### 7.1 特征工程 > 模型调优
- 从4维到7维，准确率从~50%提升到96%
- 好的特征让简单模型也能work

### 7.2 理解物理本质
- 四元数 = 旋转，加速度 = 平移
- 根据运动类型选择传感器融合策略

### 7.3 数据增强的艺术
- 增强要符合物理规律（四元数必须归一化）
- 增强因子要平衡数据量与真实性

### 7.4 嵌入式优先的设计
- 不用BatchNorm/Dropout，减少推理开销
- GlobalAveragePooling替代Flatten
- 小模型 + 量化 = MCU友好

---

## 八、后续优化方向

1. **增加角速度（10维）**：进一步区分旋转特征
2. **更多真实样本**：减少数据增强依赖
3. **时序注意力**：让模型关注关键帧
4. **滑动窗口推理**：实时流式识别
5. **后处理状态机**：消除单帧误判

---

*文档版本: v1.0*  
*适用项目: STM32F407 + MPU6050 手势识别*  
*输入维度: 7 (qw, qx, qy, qz, ax, ay, az)*  
*输出类别: 3 (circle, no_motion, sqa)*
