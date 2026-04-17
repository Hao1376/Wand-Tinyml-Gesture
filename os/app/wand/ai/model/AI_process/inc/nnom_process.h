#ifndef __NNOM_PROCESS_H
#define __NNOM_PROCESS_H

#include "ekf_imu.h"
#include "weights.h"
#include "nnom.h"
#include <stdint.h>
#include <math.h>
#define FRAME_LEN 150
extern float imu_seq[FRAME_LEN][4];


void nnom_Init(void);
void nnom_Process(void);

void Store_Quaternion_For_nnom(void);
int8_t model_get_output(void);
#endif /* __NNOM_PROCESS_H */