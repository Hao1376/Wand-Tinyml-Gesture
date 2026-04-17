#ifndef _OTA_DATA_H_
#define _OTA_DATA_H_

#include "stdint.h"
#include "nnom.h"

extern const int8_t tensor_conv1d_kernel_0_data[];
extern  const nnom_qformat_param_t tensor_conv1d_kernel_0_dec[];
extern const int8_t tensor_conv1d_bias_0_data[];
extern const nnom_qformat_param_t tensor_conv1d_bias_0_dec[];
extern const nnom_qformat_param_t conv1d_output_shift[];
extern const nnom_qformat_param_t conv1d_bias_shift[];
extern const int8_t tensor_conv1d_1_kernel_0_data[];
extern const nnom_qformat_param_t tensor_conv1d_1_kernel_0_dec[];
extern const int8_t tensor_conv1d_1_bias_0_data[];
extern const nnom_qformat_param_t tensor_conv1d_1_bias_0_dec[];
extern const nnom_qformat_param_t conv1d_1_output_shift[];
extern const nnom_qformat_param_t conv1d_1_bias_shift[];
extern const int8_t tensor_dense_kernel_0_data[];
extern const nnom_qformat_param_t tensor_dense_kernel_0_dec[];
extern const nnom_qformat_param_t tensor_dense_bias_0_dec[];
extern const nnom_qformat_param_t dense_output_shift[];
extern const nnom_qformat_param_t dense_bias_shift[];
extern const int8_t tensor_dense_1_kernel_0_data[];
extern const nnom_qformat_param_t tensor_dense_1_kernel_0_dec[];
extern const int8_t tensor_dense_1_bias_0_data[];
extern const nnom_qformat_param_t tensor_dense_1_bias_0_dec[];
extern const nnom_qformat_param_t dense_1_output_shift[];
extern const nnom_qformat_param_t dense_1_bias_shift[];
extern const nnom_qformat_param_t tensor_output0_dec[];
extern const int8_t tensor_dense_bias_0_data[];
extern const int8_t INPUT_1_OUTPUT_DEC_data[];
extern const int8_t INPUT_1_OUTPUT_OFFSET_data[];
#endif /* _OTA_DATA_H_ */