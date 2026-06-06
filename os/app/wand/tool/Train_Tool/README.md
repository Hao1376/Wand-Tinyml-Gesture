### 具体使用方法

New_Data为训练要用的数据集

Out是生成文件夹

Tool是构建所需要的python脚本文件夹



#### Train-V4.py

- 训练脚本 
- 生成**gesture_model.h5** 
- 生成**gesture_model.tflite**  **这个可以通过[Netron](https://netron.app/)来解析所需要的算子，不建议直接看训练脚本！**
- 生成**model_data.h** 这个就是权重文件！！！

### serial_data_collect.py

- 串口接收数据+数据整理脚本

