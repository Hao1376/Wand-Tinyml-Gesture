#include "ota_data.h"
#include "data.h"
#define OTA_WEIGHTS_SECTION                                                    \
  __attribute__((section(".nnom_weights"), aligned(4), used))

OTA_WEIGHTS_SECTION const int8_t tensor_conv1d_kernel_0_data[] =TENSOR_CONV1D_KERNEL_0;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t tensor_conv1d_kernel_0_dec[] =TENSOR_CONV1D_KERNEL_0_DEC_BITS;
OTA_WEIGHTS_SECTION const int8_t tensor_conv1d_bias_0_data[] =TENSOR_CONV1D_BIAS_0;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t tensor_conv1d_bias_0_dec[] =TENSOR_CONV1D_BIAS_0_DEC_BITS;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t conv1d_output_shift[] =CONV1D_OUTPUT_RSHIFT;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t conv1d_bias_shift[] =CONV1D_BIAS_LSHIFT;
OTA_WEIGHTS_SECTION const int8_t tensor_conv1d_1_kernel_0_data[] =TENSOR_CONV1D_1_KERNEL_0;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t tensor_conv1d_1_kernel_0_dec[] =TENSOR_CONV1D_1_KERNEL_0_DEC_BITS;
OTA_WEIGHTS_SECTION const int8_t tensor_conv1d_1_bias_0_data[] =TENSOR_CONV1D_1_BIAS_0;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t tensor_conv1d_1_bias_0_dec[] =TENSOR_CONV1D_1_BIAS_0_DEC_BITS;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t conv1d_1_output_shift[] =CONV1D_1_OUTPUT_RSHIFT;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t conv1d_1_bias_shift[] =CONV1D_1_BIAS_LSHIFT;
OTA_WEIGHTS_SECTION const int8_t tensor_dense_kernel_0_data[] =TENSOR_DENSE_KERNEL_0;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t tensor_dense_kernel_0_dec[] =TENSOR_DENSE_KERNEL_0_DEC_BITS;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t tensor_dense_bias_0_dec[] =TENSOR_DENSE_BIAS_0_DEC_BITS;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t dense_output_shift[] =DENSE_OUTPUT_RSHIFT;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t dense_bias_shift[] =DENSE_BIAS_LSHIFT;
OTA_WEIGHTS_SECTION const int8_t tensor_dense_1_kernel_0_data[] =TENSOR_DENSE_1_KERNEL_0;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t tensor_dense_1_kernel_0_dec[] =TENSOR_DENSE_1_KERNEL_0_DEC_BITS;
OTA_WEIGHTS_SECTION const int8_t tensor_dense_1_bias_0_data[] =TENSOR_DENSE_1_BIAS_0;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t tensor_dense_1_bias_0_dec[] =TENSOR_DENSE_1_BIAS_0_DEC_BITS;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t dense_1_output_shift[] =DENSE_1_OUTPUT_RSHIFT;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t dense_1_bias_shift[] =DENSE_1_BIAS_LSHIFT;
OTA_WEIGHTS_SECTION const nnom_qformat_param_t tensor_output0_dec[] = {DENSE_1_OUTPUT_DEC};
OTA_WEIGHTS_SECTION const int8_t tensor_dense_bias_0_data[] ={TENSOR_DENSE_BIAS_0};
OTA_WEIGHTS_SECTION const int8_t INPUT_1_OUTPUT_DEC_data[] = {INPUT_1_OUTPUT_DEC};
OTA_WEIGHTS_SECTION const int8_t INPUT_1_OUTPUT_OFFSET_data[] = {INPUT_1_OUTPUT_OFFSET};