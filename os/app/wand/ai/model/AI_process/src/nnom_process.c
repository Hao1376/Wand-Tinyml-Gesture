#include "nnom_process.h"

// ===== 数据缓存 =====
float imu_seq[FRAME_LEN][4];
#define NNoM_MODEL_BUF_SIZE 17408
#define OUTPUT_CLASS_NUM 3 
// ===== 模型 =====
static nnom_model_t *model = NULL;
static uint8_t __attribute__((section(".ccmram"))) static_buf[NNoM_MODEL_BUF_SIZE]={0};



/**
 * @brief 建议的缩放比例数组
 * @details 这些数值对应各轴数据的标准差。
 *          在推理前，请使用以下公式处理输入数据：
 *          input[i] = (raw_data[i] - mean[i]) / suggested_scale[i];
 *          或者如果已去 DC：
 *          input[i] = dc_removed_data[i] / suggested_scale[i];
 */
const float global_mean[4] = {0.278408f, 0.455714f, -0.621011f, 0.149295f};
const float suggested_scale[4] = {0.464545f, 0.128055f, 0.064240f, 0.265642f};






void nnom_Init(void)
{
    nnom_set_static_buf(static_buf, sizeof(static_buf));
    model = nnom_model_create();

    if (model == NULL)
    {
    }

}






static int8_t quantize(float x, uint8_t axis) {
	  // 1. 标准化： (原始值 - 均值) / 标准差
	  float normalized = (x - global_mean[axis]) / suggested_scale[axis];

	  // 2. 转换为 NNoM 要求的 int8 定点数
	  int32_t q = (int32_t)roundf(normalized * (1 << INPUT_1_OUTPUT_DEC_data[0]));

	  // 3. 加上零点偏移（此处为0）
	  q += INPUT_1_OUTPUT_OFFSET_data[0];

	  // 4. 限幅到 int8 范围
	  if (q > 127)
	    q = 127;
	  if (q < -128)
	    q = -128;
	  return (int8_t)q;
}


static void model_feed_data(void) {
  for (uint16_t i = 0; i < FRAME_LEN; i++) {
    nnom_input_data[i * 4 + 0] = quantize(imu_seq[i][0], 0);
    nnom_input_data[i * 4 + 1] = quantize(imu_seq[i][1], 1);
    nnom_input_data[i * 4 + 2] = quantize(imu_seq[i][2], 2);
    nnom_input_data[i * 4 + 3] = quantize(imu_seq[i][3], 3);
  }
}



int8_t model_get_output(void)
{
    uint8_t i;
    int8_t max_output = -128;
    int8_t ret = 0;

    if (model == NULL)
    {
        //Debug_Printf("ERROR: model is NULL\r\n");
        return -1;
    }
    model_feed_data();
    model_run(model);

    for (i = 0; i < OUTPUT_CLASS_NUM; i++)
    {
        if (nnom_output_data[i] >= max_output)
        {
            max_output = nnom_output_data[i];
            ret = i;
        }
    }
    //Debug_Printf("predict=%d, max=%d\r\n", ret, max_output);

    return ret;
}






