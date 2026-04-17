/**
  ******************************************************************************
  * @file    cmw_imx296.h
  * @author  MDG Application Team
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2024 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

#ifndef CMW_IMX296
#define CMW_IMX296

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "cmw_sensors_if.h"
#include "cmw_errno.h"
#include "imx296.h"
#include "isp_api.h"
#include "cmw_camera.h"

typedef struct
{
  uint16_t Address;
  uint32_t ClockInHz;
  IMX296_Object_t ctx_driver;
  ISP_HandleTypeDef hIsp;
  ISP_AppliHelpersTypeDef appliHelpers;
  DCMIPP_HandleTypeDef *hdcmipp;
  uint8_t IsInitialized;
  int32_t (*Init)(void);
  int32_t (*DeInit)(void);
  int32_t (*WriteReg)(uint16_t, uint16_t, uint8_t *, uint16_t);
  int32_t (*ReadReg) (uint16_t, uint16_t, uint8_t *, uint16_t);
  int32_t (*GetTick) (void);
  void (*Delay)(uint32_t delay_in_ms);
  void (*ShutdownPin)(int value);
  void (*EnablePin)(int value);
} CMW_IMX296_t;

int CMW_IMX296_Probe(CMW_IMX296_t *io_ctx, CMW_Sensor_if_t *imx296_if);
void CMW_IMX296_SetDefaultSensorValues(CMW_IMX296_config_t *imx296_config);

#ifdef __cplusplus
}
#endif

#endif /* CMW_IMX296 */
