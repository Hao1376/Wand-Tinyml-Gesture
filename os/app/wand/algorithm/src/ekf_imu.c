/**
 * @file ekf_imu.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief EKF算法文件，实现了基于MPU6050的姿态估计算法，完全按照教材的推导办法
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */

#include "ekf_imu.h"
#include "logger.h"

#define DELTA_T                 0.01f                       // 100 Hz
#define MPU6050_GYRO_SENS_2000  16.4f                       // ±2000 dps
#define MPU6050_ACCEL_SENS_2G   16384.0f                    // ±2g
#define DEG_TO_RAD              0.01745329251994329577f     //用来转角度

typedef struct {
  float32_t w;
  float32_t x;
  float32_t y;
  float32_t z;
} Quaternion;

typedef struct {
  float32_t gx;
  float32_t gy;
  float32_t gz;
} GyroData;

typedef struct {
  float32_t ax;
  float32_t ay;
  float32_t az;
} AccData;

/* 当前传感器数据 */
static AccData current_acc = {0.0f, 0.0f, 0.0f};
static GyroData current_gyro = {0.0f, 0.0f, 0.0f};
static float32_t current_temp = 0.0f;

/* EKF状态: x = [q0 q1 q2 q3 bgx bgy bgz]^T */
static float32_t State_Vector_Data[7] = {
    1.0f, 0.0f, 0.0f, 0.0f, // quaternion
    0.0f, 0.0f, 0.0f        // gyro bias
};

static float32_t Predicted_State_Vector_Data[7] = {1.0f, 0.0f, 0.0f, 0.0f,
                                                   0.0f, 0.0f, 0.0f};

/* 各种矩阵数据 */
static float32_t Predicted_Acc_Matrix_Data[3] = {0.0f, 0.0f, 0.0f};
static float32_t current_Acc_bias_matrix_data[3] = {0.0f, 0.0f, 0.0f};
static float32_t Observation_Jacobian_Matrix_data[3 * 7] = {0};
static float32_t Innovation_Covariance_Matrix_data[3 * 3] = {0};
static float32_t Observation_Jacobian_Matrix_Trans_data[7 * 3] = {0};
static float32_t F_Jacobian_Matrix_data[7 * 7] = {0};
static float32_t P_Covariance_Matrix_data[7 * 7] = {0};
static float32_t Q_Noise_Matrix_data[7 * 7] = {0};
static float32_t R_Noise_Matrix_data[3 * 3] = {0};
static float32_t Kalman_Gain_Matrix_data[7 * 3] = {0};

/* 矩阵实例 */
static arm_matrix_instance_f32 State_Vector;
static arm_matrix_instance_f32 Predicted_State_Vector;
static arm_matrix_instance_f32 Predicted_Acc_Matrix;
static arm_matrix_instance_f32 current_Acc_bias_matrix;
static arm_matrix_instance_f32 Kalman_Gain_Matrix;
static arm_matrix_instance_f32 Observation_Jacobian_Matrix;
static arm_matrix_instance_f32 Innovation_Covariance_Matrix;
static arm_matrix_instance_f32 Observation_Jacobian_Matrix_Trans;
static arm_matrix_instance_f32 F_Jacobian_Matrix;
static arm_matrix_instance_f32 P_Covariance_Matrix;
static arm_matrix_instance_f32 Q_Noise_Matrix;
static arm_matrix_instance_f32 R_Noise_Matrix;

/* ========================= 基础函数 ========================= */

static void Quaternion_Multiply(const Quaternion *q1, const Quaternion *q2,
                                Quaternion *result) {
  result->w = q1->w * q2->w - q1->x * q2->x - q1->y * q2->y - q1->z * q2->z;
  result->x = q1->w * q2->x + q1->x * q2->w + q1->y * q2->z - q1->z * q2->y;
  result->y = q1->w * q2->y - q1->x * q2->z + q1->y * q2->w + q1->z * q2->x;
  result->z = q1->w * q2->z + q1->x * q2->y - q1->y * q2->x + q1->z * q2->w;
}

static void Normalize_Quaternion_In_State(float32_t *state) {
  float32_t norm = sqrtf(state[0] * state[0] + state[1] * state[1] +
                         state[2] * state[2] + state[3] * state[3]);

  if (norm > 0.0f) {
    state[0] /= norm;
    state[1] /= norm;
    state[2] /= norm;
    state[3] /= norm;
  }
}

/* ========================= 数据转换 ========================= */

void Mpu_Data_Change(void) {
  int32_t Accel[3], Gyro[3], Temp;
  float32_t acc_norm;

  MPU6050_Get_Data(Accel, Gyro, &Temp);

  /* gyro: 配置为 ±2000 dps，所以除以16.4，再转rad/s */
  current_gyro.gx = ((float32_t)Gyro[0] / MPU6050_GYRO_SENS_2000) * DEG_TO_RAD;
  current_gyro.gy = ((float32_t)Gyro[1] / MPU6050_GYRO_SENS_2000) * DEG_TO_RAD;
  current_gyro.gz = ((float32_t)Gyro[2] / MPU6050_GYRO_SENS_2000) * DEG_TO_RAD;

  /* accel: ±2g */
  current_acc.ax = (float32_t)Accel[0] / MPU6050_ACCEL_SENS_2G;
  current_acc.ay = (float32_t)Accel[1] / MPU6050_ACCEL_SENS_2G;
  current_acc.az = (float32_t)Accel[2] / MPU6050_ACCEL_SENS_2G;

  /*变成单位向量，否则跳变的太厉害了*/
  acc_norm =sqrtf(current_acc.ax * current_acc.ax + current_acc.ay * current_acc.ay +
            current_acc.az * current_acc.az);
  //防止除0
  if (acc_norm > 1e-6f) {
    current_acc.ax /= acc_norm;
    current_acc.ay /= acc_norm;
    current_acc.az /= acc_norm;
  }
  //手册写的公式 直接用
  current_temp = (float32_t)Temp / 340.0f + 36.53f;

}


void EKF_Init(void)
{
    arm_mat_init_f32(&State_Vector, 7, 1, State_Vector_Data);
    arm_mat_init_f32(&Predicted_State_Vector, 7, 1, Predicted_State_Vector_Data);
    arm_mat_init_f32(&Predicted_Acc_Matrix, 3, 1, Predicted_Acc_Matrix_Data);
    arm_mat_init_f32(&current_Acc_bias_matrix, 3, 1, current_Acc_bias_matrix_data);
    arm_mat_init_f32(&Observation_Jacobian_Matrix, 3, 7, Observation_Jacobian_Matrix_data);
    arm_mat_init_f32(&Innovation_Covariance_Matrix, 3, 3, Innovation_Covariance_Matrix_data);
    arm_mat_init_f32(&Observation_Jacobian_Matrix_Trans, 7, 3, Observation_Jacobian_Matrix_Trans_data);
    arm_mat_init_f32(&F_Jacobian_Matrix, 7, 7, F_Jacobian_Matrix_data);
    arm_mat_init_f32(&P_Covariance_Matrix, 7, 7, P_Covariance_Matrix_data);
    arm_mat_init_f32(&Q_Noise_Matrix, 7, 7, Q_Noise_Matrix_data);
    arm_mat_init_f32(&R_Noise_Matrix, 3, 3, R_Noise_Matrix_data);
    arm_mat_init_f32(&Kalman_Gain_Matrix, 7, 3, Kalman_Gain_Matrix_data);

    /* 初始化 P */
    for (int i = 0; i < 7; i++)
    {
        P_Covariance_Matrix_data[i * 7 + i] = 0.01f;
    }

    /* 初始化 Q */
    Q_Noise_Matrix_data[0 * 7 + 0] = 1e-5f;
    Q_Noise_Matrix_data[1 * 7 + 1] = 1e-5f;
    Q_Noise_Matrix_data[2 * 7 + 2] = 1e-5f;
    Q_Noise_Matrix_data[3 * 7 + 3] = 1e-5f;
    Q_Noise_Matrix_data[4 * 7 + 4] = 1e-6f;
    Q_Noise_Matrix_data[5 * 7 + 5] = 1e-6f;
    Q_Noise_Matrix_data[6 * 7 + 6] = 1e-6f;

    /* 初始化 R */
    R_Noise_Matrix_data[0 * 3 + 0] = 1e-2f;
    R_Noise_Matrix_data[1 * 3 + 1] = 1e-2f;
    R_Noise_Matrix_data[2 * 3 + 2] = 1e-2f;
}

/**
 * @brief 状态预测
 * @detail 用上一次的状态来预测下一次的状态，这里我们假设模型中的零偏在短时间内不改变
 */
void State_predict(void) {
    Quaternion q_last;
    Quaternion dq;
    Quaternion q_temp;

    //**取上一次计算出来的姿态**//
    q_last.w = State_Vector_Data[0];
    q_last.x = State_Vector_Data[1];
    q_last.y = State_Vector_Data[2];
    q_last.z = State_Vector_Data[3];

    //**当前角速度参数-估计零偏**//
    float32_t gx = current_gyro.gx - State_Vector_Data[4];
    float32_t gy = current_gyro.gy - State_Vector_Data[5];
    float32_t gz = current_gyro.gz - State_Vector_Data[6];

    //**构建增量四元数**//
    dq.w = 1.0f;
    dq.x = gx * DELTA_T * 0.5f;
    dq.y = gy * DELTA_T * 0.5f;
    dq.z = gz * DELTA_T * 0.5f;

    //**四元数乘法，将这一个DELTA_T的时间的旋转叠加在原来的姿态上，也就是投影到另一个向量空间中**//
    Quaternion_Multiply(&q_last, &dq, &q_temp);

    //**这里我们假设 我们的零偏短时间内不变，也就是上一次的值，此时状态预测**//
    Predicted_State_Vector_Data[0] = q_temp.w;
    Predicted_State_Vector_Data[1] = q_temp.x;
    Predicted_State_Vector_Data[2] = q_temp.y;
    Predicted_State_Vector_Data[3] = q_temp.z;
    Predicted_State_Vector_Data[4] = State_Vector_Data[4];
    Predicted_State_Vector_Data[5] = State_Vector_Data[5];
    Predicted_State_Vector_Data[6] = State_Vector_Data[6];

    //**这里必须要归一化，否则会跑偏，在数学上会出现放缩性质，而不是旋转性质）**//
    Normalize_Quaternion_In_State(Predicted_State_Vector_Data);
}
/**
 * @brief 观测预测
 * @detail 说白了就是，我根据我前面的状态预测，那我理应，注意是“理应”，读到的观测数值应该是多少
 *          
 */
void ACC_prediction(void) {
    //**定义世界坐标系 **//
    arm_matrix_instance_f32 R_matrix;
    arm_matrix_instance_f32 Real_world_Acc_Matrix;

    float32_t Real_world_Acc_Matrix_data[3] = {0.0f, 0.0f, 1.0f};
    float32_t R_matrix_data[3 * 3] = {0};

    //**提取四元数**//
    float32_t q0 = Predicted_State_Vector_Data[0];
    float32_t q1 = Predicted_State_Vector_Data[1];
    float32_t q2 = Predicted_State_Vector_Data[2];
    float32_t q3 = Predicted_State_Vector_Data[3];

    //**构建旋转矩阵**//
    arm_mat_init_f32(&R_matrix, 3, 3, R_matrix_data);
    //**构建真实世界坐标系**/
    arm_mat_init_f32(&Real_world_Acc_Matrix, 3, 1, Real_world_Acc_Matrix_data);

    //**使用四元数转换为旋转矩阵**//
    R_matrix_data[0] = 1.0f - 2.0f * (q2 * q2 + q3 * q3);
    R_matrix_data[1] = 2.0f * (q1 * q2 - q0 * q3);
    R_matrix_data[2] = 2.0f * (q1 * q3 + q0 * q2);

    R_matrix_data[3] = 2.0f * (q1 * q2 + q0 * q3);
    R_matrix_data[4] = 1.0f - 2.0f * (q1 * q1 + q3 * q3);
    R_matrix_data[5] = 2.0f * (q2 * q3 - q0 * q1);

    R_matrix_data[6] = 2.0f * (q1 * q3 - q0 * q2);
    R_matrix_data[7] = 2.0f * (q2 * q3 + q0 * q1);
    R_matrix_data[8] = 1.0f - 2.0f * (q1 * q1 + q2 * q2);
    //**开始预测 这里从数学上看 就是一个坐标系变换 将旋转矩阵通过矩阵相乘 直接把坐标空间拉到真实世界坐标系上**//
    arm_mat_mult_f32(&R_matrix, &Real_world_Acc_Matrix, &Predicted_Acc_Matrix);
    //**这一步的主要意义是为了与一会测量到的观测加速度进行对比，我观测的肯定是真实世界坐标系嘛**//
}
/**
 * @brief 新息计算 （更新第一步)
 * 
 */
void Observation_Residual(void)
{
  current_Acc_bias_matrix.pData[0] =current_acc.ax - Predicted_Acc_Matrix.pData[0];
  current_Acc_bias_matrix.pData[1] =current_acc.ay - Predicted_Acc_Matrix.pData[1];
  current_Acc_bias_matrix.pData[2] =current_acc.az - Predicted_Acc_Matrix.pData[2];
}
/**
 * @brief 计算观测雅可比矩阵（也就是所谓的求导）但是这里找的是所谓的对应关系 也就是F（）
 *
 */
void Build_Observation_Jacobian_Matrix(void)
{
    float32_t q0 = Predicted_State_Vector_Data[0];
    float32_t q1 = Predicted_State_Vector_Data[1];
    float32_t q2 = Predicted_State_Vector_Data[2];
    float32_t q3 = Predicted_State_Vector_Data[3];

    Observation_Jacobian_Matrix.pData[0 * 7 + 0] = 2.0f * q2;
    Observation_Jacobian_Matrix.pData[0 * 7 + 1] = 2.0f * q3;
    Observation_Jacobian_Matrix.pData[0 * 7 + 2] = 2.0f * q0;
    Observation_Jacobian_Matrix.pData[0 * 7 + 3] = 2.0f * q1;
    Observation_Jacobian_Matrix.pData[0 * 7 + 4] = 0.0f;
    Observation_Jacobian_Matrix.pData[0 * 7 + 5] = 0.0f;
    Observation_Jacobian_Matrix.pData[0 * 7 + 6] = 0.0f;

    Observation_Jacobian_Matrix.pData[1 * 7 + 0] = -2.0f * q1;
    Observation_Jacobian_Matrix.pData[1 * 7 + 1] = -2.0f * q0;
    Observation_Jacobian_Matrix.pData[1 * 7 + 2] = 2.0f * q3;
    Observation_Jacobian_Matrix.pData[1 * 7 + 3] = 2.0f * q2;
    Observation_Jacobian_Matrix.pData[1 * 7 + 4] = 0.0f;
    Observation_Jacobian_Matrix.pData[1 * 7 + 5] = 0.0f;
    Observation_Jacobian_Matrix.pData[1 * 7 + 6] = 0.0f;

    Observation_Jacobian_Matrix.pData[2 * 7 + 0] = 0.0f;
    Observation_Jacobian_Matrix.pData[2 * 7 + 1] = -4.0f * q1;
    Observation_Jacobian_Matrix.pData[2 * 7 + 2] = -4.0f * q2;
    // 观测模型只是把重力矢量旋转一下。这个旋转过程只和姿态（四元数）有关，和陀螺仪的零偏（Bias）没有直接数学关系。Bias是通过影响下一时刻的姿态来间接影响观测的，所以说直接就是0.
    Observation_Jacobian_Matrix.pData[2 * 7 + 3] = 0.0f;
    Observation_Jacobian_Matrix.pData[2 * 7 + 4] = 0.0f;
    Observation_Jacobian_Matrix.pData[2 * 7 + 5] = 0.0f;
    Observation_Jacobian_Matrix.pData[2 * 7 + 6] = 0.0f;
}
/**
 * @brief 计算状态转移雅可比矩阵
 * 
 */
void Build_Transition_Jacobian_Matrix(void)
{
  float32_t q0 = State_Vector_Data[0];
  float32_t q1 = State_Vector_Data[1];
  float32_t q2 = State_Vector_Data[2];
  float32_t q3 = State_Vector_Data[3];

  float32_t bx = State_Vector_Data[4];
  float32_t by = State_Vector_Data[5];
  float32_t bz = State_Vector_Data[6];

  float32_t gx = current_gyro.gx;
  float32_t gy = current_gyro.gy;
  float32_t gz = current_gyro.gz;

  float32_t half_dt = 0.5f * DELTA_T;
  float32_t a = half_dt * (gx - bx);
  float32_t b = half_dt * (gy - by);
  float32_t c = half_dt * (gz - bz);

  for (int i = 0; i < 7 * 7; i++) {
    F_Jacobian_Matrix.pData[i] = 0.0f;
  }

  F_Jacobian_Matrix.pData[0 * 7 + 0] = 1.0f;
  F_Jacobian_Matrix.pData[0 * 7 + 1] = -a;
  F_Jacobian_Matrix.pData[0 * 7 + 2] = -b;
  F_Jacobian_Matrix.pData[0 * 7 + 3] = -c;
  F_Jacobian_Matrix.pData[0 * 7 + 4] = half_dt * q1;
  F_Jacobian_Matrix.pData[0 * 7 + 5] = half_dt * q2;
  F_Jacobian_Matrix.pData[0 * 7 + 6] = half_dt * q3;

  F_Jacobian_Matrix.pData[1 * 7 + 0] = a;
  F_Jacobian_Matrix.pData[1 * 7 + 1] = 1.0f;
  F_Jacobian_Matrix.pData[1 * 7 + 2] = c;
  F_Jacobian_Matrix.pData[1 * 7 + 3] = -b;
  F_Jacobian_Matrix.pData[1 * 7 + 4] = -half_dt * q0;
  F_Jacobian_Matrix.pData[1 * 7 + 5] = half_dt * q3;
  F_Jacobian_Matrix.pData[1 * 7 + 6] = -half_dt * q2;

  F_Jacobian_Matrix.pData[2 * 7 + 0] = b;
  F_Jacobian_Matrix.pData[2 * 7 + 1] = -c;
  F_Jacobian_Matrix.pData[2 * 7 + 2] = 1.0f;
  F_Jacobian_Matrix.pData[2 * 7 + 3] = a;
  F_Jacobian_Matrix.pData[2 * 7 + 4] = -half_dt * q3;
  F_Jacobian_Matrix.pData[2 * 7 + 5] = -half_dt * q0;
  F_Jacobian_Matrix.pData[2 * 7 + 6] = half_dt * q1;

  F_Jacobian_Matrix.pData[3 * 7 + 0] = c;
  F_Jacobian_Matrix.pData[3 * 7 + 1] = b;
  F_Jacobian_Matrix.pData[3 * 7 + 2] = -a;
  F_Jacobian_Matrix.pData[3 * 7 + 3] = 1.0f;
  F_Jacobian_Matrix.pData[3 * 7 + 4] = half_dt * q2;
  F_Jacobian_Matrix.pData[3 * 7 + 5] = -half_dt * q1;
  F_Jacobian_Matrix.pData[3 * 7 + 6] = -half_dt * q0;

  F_Jacobian_Matrix.pData[4 * 7 + 4] = 1.0f;
  F_Jacobian_Matrix.pData[5 * 7 + 5] = 1.0f;
  F_Jacobian_Matrix.pData[6 * 7 + 6] = 1.0f;
}
/**
 * @brief 协方差预测
 * @detail 我们对这个状态的信心还剩多少
 */
void EKF_COVARIANCE_PREDICT(void) {
  arm_matrix_instance_f32 F_T;
  arm_matrix_instance_f32 Temp1;
  arm_matrix_instance_f32 Temp2;

  float32_t F_T_data[7 * 7] = {0};
  float32_t Temp1_data[7 * 7] = {0};
  float32_t Temp2_data[7 * 7] = {0};

  arm_mat_init_f32(&F_T, 7, 7, F_T_data);
  arm_mat_init_f32(&Temp1, 7, 7, Temp1_data);
  arm_mat_init_f32(&Temp2, 7, 7, Temp2_data);

  arm_mat_trans_f32(&F_Jacobian_Matrix, &F_T);
  arm_mat_mult_f32(&F_Jacobian_Matrix, &P_Covariance_Matrix, &Temp1);
  arm_mat_mult_f32(&Temp1, &F_T, &Temp2);

  // P_Covariance_Matrix表示的是我也许偏离了多少，
  arm_mat_add_f32(&Temp2, &Q_Noise_Matrix, &P_Covariance_Matrix);
}
/**
 * @brief 计算新息协方差矩阵Innovation_Covariance_Matrix 也即是公式中的S
 * @detail 如果S很大，说明我前面预测的不正确，更相信传感器 如果S很小，说明预测非常准，更相信预测值
 */
void Calculate_Innovation_Covariance(void) {
  arm_matrix_instance_f32 HP;
  arm_matrix_instance_f32 HPHt;

  float32_t HP_data[3 * 7] = {0};
  float32_t HPHt_data[3 * 3] = {0};

  arm_mat_init_f32(&HP, 3, 7, HP_data);
  arm_mat_init_f32(&HPHt, 3, 3, HPHt_data);

  arm_mat_trans_f32(&Observation_Jacobian_Matrix,
                    &Observation_Jacobian_Matrix_Trans);
  arm_mat_mult_f32(&Observation_Jacobian_Matrix, &P_Covariance_Matrix, &HP);
  arm_mat_mult_f32(&HP, &Observation_Jacobian_Matrix_Trans, &HPHt);
  arm_mat_add_f32(&HPHt, &R_Noise_Matrix, &Innovation_Covariance_Matrix);
}
/**
 * @brief 计算卡尔曼增益
 * 
 */
void Calculate_Kalman_Gain(void)
{
  arm_matrix_instance_f32 Innovation_Covariance_Matrix_inv;
  arm_matrix_instance_f32 PHt;

  float32_t Innovation_Covariance_Matrix_inv_data[3 * 3] = {0};
  float32_t PHt_data[7 * 3] = {0};

  arm_mat_init_f32(&Innovation_Covariance_Matrix_inv, 3, 3,Innovation_Covariance_Matrix_inv_data);
  arm_mat_init_f32(&PHt, 7, 3, PHt_data);

  if (arm_mat_inverse_f32(&Innovation_Covariance_Matrix,&Innovation_Covariance_Matrix_inv) !=ARM_MATH_SUCCESS) {return;}

  arm_mat_mult_f32(&P_Covariance_Matrix, &Observation_Jacobian_Matrix_Trans,&PHt);
  arm_mat_mult_f32(&PHt, &Innovation_Covariance_Matrix_inv,&Kalman_Gain_Matrix);
}

void Update_State_Estimate(void) {
  arm_matrix_instance_f32 Correction;
  float32_t Correction_data[7] = {0};

  arm_mat_init_f32(&Correction, 7, 1, Correction_data);

  arm_mat_mult_f32(&Kalman_Gain_Matrix, &current_Acc_bias_matrix, &Correction);

  for (int i = 0; i < 7; i++) {
    State_Vector_Data[i] = Predicted_State_Vector_Data[i] + Correction_data[i];
  }

  Normalize_Quaternion_In_State(State_Vector_Data);
}

void Update_Covariance_Estimate(void) {
  arm_matrix_instance_f32 KH;
  arm_matrix_instance_f32 I;
  arm_matrix_instance_f32 I_minus_KH;
  arm_matrix_instance_f32 Temp;

  float32_t KH_data[7 * 7] = {0};
  float32_t I_data[7 * 7] = {0};
  float32_t I_minus_KH_data[7 * 7] = {0};
  float32_t Temp_data[7 * 7] = {0};

  arm_mat_init_f32(&KH, 7, 7, KH_data);
  arm_mat_init_f32(&I, 7, 7, I_data);
  arm_mat_init_f32(&I_minus_KH, 7, 7, I_minus_KH_data);
  arm_mat_init_f32(&Temp, 7, 7, Temp_data);

  for (int i = 0; i < 7; i++) {
    I_data[i * 7 + i] = 1.0f;
  }

  arm_mat_mult_f32(&Kalman_Gain_Matrix, &Observation_Jacobian_Matrix, &KH);
  arm_mat_sub_f32(&I, &KH, &I_minus_KH);
  arm_mat_mult_f32(&I_minus_KH, &P_Covariance_Matrix, &Temp);

  for (int i = 0; i < 7 * 7; i++) {
    P_Covariance_Matrix_data[i] = Temp_data[i];
  }
}

#define RAD_TO_DEG 57.2957795f

/**
 * @brief 四元数转欧拉角（单位：度）
 */

void Quaternion_To_Euler(float32_t qw, float32_t qx, float32_t qy, float32_t qz,
                                float32_t *roll, float32_t *pitch, float32_t *yaw) {
  float32_t sinr_cosp = 2.0f * (qw * qx + qy * qz);
  float32_t cosr_cosp = 1.0f - 2.0f * (qx * qx + qy * qy);
  *roll = atan2f(sinr_cosp, cosr_cosp) * RAD_TO_DEG;

  float32_t sinp = 2.0f * (qw * qy - qz * qx);
  if (sinp >= 1.0f)
    *pitch = 90.0f;
  else if (sinp <= -1.0f)
    *pitch = -90.0f;
  else
    *pitch = asinf(sinp) * RAD_TO_DEG;

  float32_t siny_cosp = 2.0f * (qw * qz + qx * qy);
  float32_t cosy_cosp = 1.0f - 2.0f * (qy * qy + qz * qz);
  *yaw = atan2f(siny_cosp, cosy_cosp) * RAD_TO_DEG;
}

/**
 * @brief 输出到 VOFA+ 的CSV格式
 * 格式:
 * roll,pitch,yaw,ax,ay,az,pred_ax,pred_ay,pred_az
 * 其中一部分用来做算法验证的LOG打印，现在已经停用了，后续如果需要可以再打开
 */
void EKF_VOFA_Send(void) {
  float32_t qw = State_Vector_Data[0];
  float32_t qx = State_Vector_Data[1];
  float32_t qy = State_Vector_Data[2];
  float32_t qz = State_Vector_Data[3];

  float32_t roll, pitch, yaw;
  Quaternion_To_Euler(qw, qx, qy, qz, &roll, &pitch, &yaw);

  LOG_COLLECT("%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f", qw,qx, qy,qz, current_acc.ax, current_acc.ay, current_acc.az);
}

/**
 * @brief 外露接口，暂时没什么用
 * 
 */
void EKF_PROCESS_TO_OUTESIDE_DATA(float32_t *qw, float32_t *qx, float32_t *qy, float32_t *qz,
                                float32_t *ax, float32_t *ay, float32_t *az)
{
   *qw = State_Vector_Data[0];
   *qx = State_Vector_Data[1];
   *qy = State_Vector_Data[2];
   *qz = State_Vector_Data[3];
   *ax = current_acc.ax;
   *ay = current_acc.ay;
   *az = current_acc.az;
}

/* ========================= EKF主流程 ========================= */

void EKF_PROCESS(void)
{
    //1.MPU6050采集数据转换
    Mpu_Data_Change();
    //2.状态预测
    State_predict();
    //3.加速度（观测量）预测
	ACC_prediction();
    //4.计算观测量的残差(新息)
	Observation_Residual();
    //5.计算观测雅各比矩阵，也就是坐标系变换法则 "F()"
	Build_Observation_Jacobian_Matrix();
    //6.计算状态转移雅各比矩阵
	Build_Transition_Jacobian_Matrix();
    //7.协方差预测
	EKF_COVARIANCE_PREDICT();
    //8.计算计算新息协方差矩阵
	Calculate_Innovation_Covariance();
    //9.计算卡尔曼增益
	Calculate_Kalman_Gain();
    //10.更新状态
	Update_State_Estimate();
    //11.更新协方差矩阵
	Update_Covariance_Estimate();

}