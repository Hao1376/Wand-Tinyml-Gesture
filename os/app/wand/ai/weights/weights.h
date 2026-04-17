#include "nnom.h"
#include "ota_data.h"
/* bias shift and output shift for none-weighted layer */

/* tensors and configurations for each layer */
static int8_t nnom_input_data[600] = {0};

const nnom_shape_data_t tensor_input_1_dim[] = {150, 4};
const nnom_qformat_param_t tensor_input_1_dec[] = {7};
const nnom_qformat_param_t tensor_input_1_offset[] = {0};
const nnom_tensor_t tensor_input_1 = {
    .p_data = (void *)nnom_input_data,
    .dim = (nnom_shape_data_t *)tensor_input_1_dim,
    .q_dec = (nnom_qformat_param_t *)tensor_input_1_dec,
    .q_offset = (nnom_qformat_param_t *)tensor_input_1_offset,
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .num_dim = 2,
    .bitwidth = 8};

const nnom_io_config_t input_1_config = {
    .super = {.name = "input_1"}, .tensor = (nnom_tensor_t *)&tensor_input_1};


const nnom_shape_data_t tensor_conv1d_kernel_0_dim[] = {3, 4, 32};

const nnom_qformat_param_t tensor_conv1d_kernel_0_offset[] = {0};
const nnom_tensor_t tensor_conv1d_kernel_0 = {
    .p_data = (void *)tensor_conv1d_kernel_0_data,
    .dim = (nnom_shape_data_t *)tensor_conv1d_kernel_0_dim,
    .q_dec = (nnom_qformat_param_t *)tensor_conv1d_kernel_0_dec,
    .q_offset = (nnom_qformat_param_t *)tensor_conv1d_kernel_0_offset,
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .num_dim = 3,
    .bitwidth = 8};


const nnom_shape_data_t tensor_conv1d_bias_0_dim[] = {32};

const nnom_qformat_param_t tensor_conv1d_bias_0_offset[] = {0};
const nnom_tensor_t tensor_conv1d_bias_0 = {
    .p_data = (void *)tensor_conv1d_bias_0_data,
    .dim = (nnom_shape_data_t *)tensor_conv1d_bias_0_dim,
    .q_dec = (nnom_qformat_param_t *)tensor_conv1d_bias_0_dec,
    .q_offset = (nnom_qformat_param_t *)tensor_conv1d_bias_0_offset,
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .num_dim = 1,
    .bitwidth = 8};


const nnom_conv2d_config_t conv1d_config = {
    .super = {.name = "conv1d"},
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .weight = (nnom_tensor_t *)&tensor_conv1d_kernel_0,
    .bias = (nnom_tensor_t *)&tensor_conv1d_bias_0,
    .output_shift = (nnom_qformat_param_t *)&conv1d_output_shift,
    .bias_shift = (nnom_qformat_param_t *)&conv1d_bias_shift,
    .filter_size = 32,
    .kernel_size = {3},
    .stride_size = {1},
    .padding_size = {0, 0},
    .dilation_size = {1},
    .padding_type = PADDING_SAME};

const nnom_pool_config_t max_pooling1d_config = {
    .super = {.name = "max_pooling1d"},
    .padding_type = PADDING_VALID,
    .output_shift = 0,
    .kernel_size = {2},
    .stride_size = {2},
    .num_dim = 1};


const nnom_shape_data_t tensor_conv1d_1_kernel_0_dim[] = {3, 32, 64};

const nnom_qformat_param_t tensor_conv1d_1_kernel_0_offset[] = {0};
const nnom_tensor_t tensor_conv1d_1_kernel_0 = {
    .p_data = (void *)tensor_conv1d_1_kernel_0_data,
    .dim = (nnom_shape_data_t *)tensor_conv1d_1_kernel_0_dim,
    .q_dec = (nnom_qformat_param_t *)tensor_conv1d_1_kernel_0_dec,
    .q_offset = (nnom_qformat_param_t *)tensor_conv1d_1_kernel_0_offset,
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .num_dim = 3,
    .bitwidth = 8};


const nnom_shape_data_t tensor_conv1d_1_bias_0_dim[] = {64};

const nnom_qformat_param_t tensor_conv1d_1_bias_0_offset[] = {0};
const nnom_tensor_t tensor_conv1d_1_bias_0 = {
    .p_data = (void *)tensor_conv1d_1_bias_0_data,
    .dim = (nnom_shape_data_t *)tensor_conv1d_1_bias_0_dim,
    .q_dec = (nnom_qformat_param_t *)tensor_conv1d_1_bias_0_dec,
    .q_offset = (nnom_qformat_param_t *)tensor_conv1d_1_bias_0_offset,
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .num_dim = 1,
    .bitwidth = 8};


const nnom_conv2d_config_t conv1d_1_config = {
    .super = {.name = "conv1d_1"},
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .weight = (nnom_tensor_t *)&tensor_conv1d_1_kernel_0,
    .bias = (nnom_tensor_t *)&tensor_conv1d_1_bias_0,
    .output_shift = (nnom_qformat_param_t *)&conv1d_1_output_shift,
    .bias_shift = (nnom_qformat_param_t *)&conv1d_1_bias_shift,
    .filter_size = 64,
    .kernel_size = {3},
    .stride_size = {1},
    .padding_size = {0, 0},
    .dilation_size = {1},
    .padding_type = PADDING_SAME};

const nnom_global_pool_config_t global_average_pooling1d_config = {
    .super = {.name = "global_average_pooling1d"},
    .output_shift = 0,
};


const nnom_shape_data_t tensor_dense_kernel_0_dim[] = {64, 64};

const nnom_qformat_param_t tensor_dense_kernel_0_offset[] = {0};
const nnom_tensor_t tensor_dense_kernel_0 = {
    .p_data = (void *)tensor_dense_kernel_0_data,
    .dim = (nnom_shape_data_t *)tensor_dense_kernel_0_dim,
    .q_dec = (nnom_qformat_param_t *)tensor_dense_kernel_0_dec,
    .q_offset = (nnom_qformat_param_t *)tensor_dense_kernel_0_offset,
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .num_dim = 2,
    .bitwidth = 8};


const nnom_shape_data_t tensor_dense_bias_0_dim[] = {64};

const nnom_qformat_param_t tensor_dense_bias_0_offset[] = {0};
const nnom_tensor_t tensor_dense_bias_0 = {
    .p_data = (void *)tensor_dense_bias_0_data,
    .dim = (nnom_shape_data_t *)tensor_dense_bias_0_dim,
    .q_dec = (nnom_qformat_param_t *)tensor_dense_bias_0_dec,
    .q_offset = (nnom_qformat_param_t *)tensor_dense_bias_0_offset,
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .num_dim = 1,
    .bitwidth = 8};


const nnom_dense_config_t dense_config = {
    .super = {.name = "dense"},
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .weight = (nnom_tensor_t *)&tensor_dense_kernel_0,
    .bias = (nnom_tensor_t *)&tensor_dense_bias_0,
    .output_shift = (nnom_qformat_param_t *)&dense_output_shift,
    .bias_shift = (nnom_qformat_param_t *)&dense_bias_shift};

const nnom_shape_data_t tensor_dense_1_kernel_0_dim[] = {64, 3};

const nnom_qformat_param_t tensor_dense_1_kernel_0_offset[] = {0};
const nnom_tensor_t tensor_dense_1_kernel_0 = {
    .p_data = (void *)tensor_dense_1_kernel_0_data,
    .dim = (nnom_shape_data_t *)tensor_dense_1_kernel_0_dim,
    .q_dec = (nnom_qformat_param_t *)tensor_dense_1_kernel_0_dec,
    .q_offset = (nnom_qformat_param_t *)tensor_dense_1_kernel_0_offset,
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .num_dim = 2,
    .bitwidth = 8};


const nnom_shape_data_t tensor_dense_1_bias_0_dim[] = {3};

const nnom_qformat_param_t tensor_dense_1_bias_0_offset[] = {0};
const nnom_tensor_t tensor_dense_1_bias_0 = {
    .p_data = (void *)tensor_dense_1_bias_0_data,
    .dim = (nnom_shape_data_t *)tensor_dense_1_bias_0_dim,
    .q_dec = (nnom_qformat_param_t *)tensor_dense_1_bias_0_dec,
    .q_offset = (nnom_qformat_param_t *)tensor_dense_1_bias_0_offset,
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .num_dim = 1,
    .bitwidth = 8};


const nnom_dense_config_t dense_1_config = {
    .super = {.name = "dense_1"},
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .weight = (nnom_tensor_t *)&tensor_dense_1_kernel_0,
    .bias = (nnom_tensor_t *)&tensor_dense_1_bias_0,
    .output_shift = (nnom_qformat_param_t *)&dense_1_output_shift,
    .bias_shift = (nnom_qformat_param_t *)&dense_1_bias_shift};
static int8_t nnom_output_data[3] = {0};

const nnom_shape_data_t tensor_output0_dim[] = {3};

const nnom_qformat_param_t tensor_output0_offset[] = {0};
const nnom_tensor_t tensor_output0 = {
    .p_data = (void *)nnom_output_data,
    .dim = (nnom_shape_data_t *)tensor_output0_dim,
    .q_dec = (nnom_qformat_param_t *)tensor_output0_dec,
    .q_offset = (nnom_qformat_param_t *)tensor_output0_offset,
    .qtype = NNOM_QTYPE_PER_TENSOR,
    .num_dim = 1,
    .bitwidth = 8};

const nnom_io_config_t output0_config = {
    .super = {.name = "output0"}, .tensor = (nnom_tensor_t *)&tensor_output0};
/* model version */
#define NNOM_MODEL_VERSION (10000 * 0 + 100 * 4 + 3)

/* nnom model */
static nnom_model_t *nnom_model_create(void) {
  static nnom_model_t model;
  nnom_layer_t *layer[10];

  check_model_version(NNOM_MODEL_VERSION);
  new_model(&model);

  layer[0] = input_s(&input_1_config);
  layer[1] = model.hook(conv2d_s(&conv1d_config), layer[0]);
  layer[2] = model.active(act_leaky_relu(0.300000f), layer[1]);
  layer[3] = model.hook(maxpool_s(&max_pooling1d_config), layer[2]);
  layer[4] = model.hook(conv2d_s(&conv1d_1_config), layer[3]);
  layer[5] = model.active(act_leaky_relu(0.300000f), layer[4]);
  layer[6] =
      model.hook(global_avgpool_s(&global_average_pooling1d_config), layer[5]);
  layer[7] = model.hook(dense_s(&dense_config), layer[6]);
  layer[8] = model.hook(dense_s(&dense_1_config), layer[7]);
  layer[9] = model.hook(output_s(&output0_config), layer[8]);
  model_compile(&model, layer[0], layer[9]);
  return &model;
}
