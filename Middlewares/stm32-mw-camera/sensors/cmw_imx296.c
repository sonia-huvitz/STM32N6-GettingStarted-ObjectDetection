/**
  ******************************************************************************
  * @file    cmw_imx296.c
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

#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include "cmw_imx296.h"
#include "cmw_camera.h"
#include "imx296_reg.h"
#include "imx296.h"
#include "isp_services.h"
#ifndef ISP_MW_TUNING_TOOL_SUPPORT
/* isp_param_conf.h aggregates all sensor IQ parameter caches,
 * including ISP_IQParamCacheInit_IMX296 (from imx296_isp_param_conf.h).
 */
#include "isp_param_conf.h"
#endif

#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))


static int CMW_IMX296_GetResType(uint32_t width, uint32_t height, uint32_t *res)
{
  if (width == 1456 && height == 1088)
  {
    *res = IMX296_R1456_1088;
  }
  else
  {
    return CMW_ERROR_WRONG_PARAM;
  }
  return 0;
}

static int32_t CMW_IMX296_getMirrorFlipConfig(uint32_t Config)
{
  int32_t ret;

  switch (Config)
  {
    case CMW_MIRRORFLIP_NONE:
      ret = IMX296_MIRROR_FLIP_NONE;
      break;
    case CMW_MIRRORFLIP_FLIP:
      ret = IMX296_FLIP;
      break;
    case CMW_MIRRORFLIP_MIRROR:
      ret = IMX296_MIRROR;
      break;
    case CMW_MIRRORFLIP_FLIP_MIRROR:
    default:
      ret = IMX296_MIRROR_FLIP;
      break;
  }

  return ret;
}

static int32_t CMW_IMX296_DeInit(void *io_ctx)
{
  int ret = CMW_ERROR_NONE;

  ret = ISP_DeInit(&((CMW_IMX296_t *)io_ctx)->hIsp);
  if (ret)
  {
    return CMW_ERROR_COMPONENT_FAILURE;
  }

  ret = IMX296_DeInit(&((CMW_IMX296_t *)io_ctx)->ctx_driver);
  if (ret)
  {
    return CMW_ERROR_COMPONENT_FAILURE;
  }

  return ret;
}

static int32_t CMW_IMX296_ReadID(void *io_ctx, uint32_t *Id)
{
  return IMX296_ReadID(&((CMW_IMX296_t *)io_ctx)->ctx_driver, Id);
}

static int32_t CMW_IMX296_SetGain(void *io_ctx, int32_t gain)
{
  return IMX296_SetGain(&((CMW_IMX296_t *)io_ctx)->ctx_driver, gain);
}

static int32_t CMW_IMX296_SetExposure(void *io_ctx, int32_t exposure)
{
  return IMX296_SetExposure(&((CMW_IMX296_t *)io_ctx)->ctx_driver, exposure);
}

int32_t CMW_IMX296_SetWBRefMode(void *io_ctx, uint8_t Automatic, uint32_t RefColorTemp)
{
  int ret = CMW_ERROR_NONE;

  ret = ISP_SetWBRefMode(&((CMW_IMX296_t *)io_ctx)->hIsp, Automatic, RefColorTemp);
  if (ret)
  {
    return CMW_ERROR_PERIPH_FAILURE;
  }

  return CMW_ERROR_NONE;
}

int32_t CMW_IMX296_ListWBRefModes(void *io_ctx, uint32_t RefColorTemp[])
{
  int ret = CMW_ERROR_NONE;

  ret = ISP_ListWBRefModes(&((CMW_IMX296_t *)io_ctx)->hIsp, RefColorTemp);
  if (ret)
  {
    return CMW_ERROR_PERIPH_FAILURE;
  }

  return CMW_ERROR_NONE;
}

static int32_t CMW_IMX296_SetFrequency(void *io_ctx, int32_t frequency)
{
  return IMX296_SetFrequency(&((CMW_IMX296_t *)io_ctx)->ctx_driver, frequency);
}

static int32_t CMW_IMX296_SetFramerate(void *io_ctx, int32_t framerate)
{
  /* IMX296 supports 15, 30, 60 fps */
  const int32_t available_imx296_fps[] = {15, 30, 60};

  for (int i = 0; i < ARRAY_SIZE(available_imx296_fps); i++)
  {
    if (framerate == available_imx296_fps[i])
    {
      return IMX296_SetFramerate(&((CMW_IMX296_t *)io_ctx)->ctx_driver, framerate);
    }
  }

  return CMW_ERROR_WRONG_PARAM;
}

static int32_t CMW_IMX296_SetMirrorFlip(void *io_ctx, uint32_t config)
{
  int32_t mirrorFlip = CMW_IMX296_getMirrorFlipConfig(config);
  return IMX296_MirrorFlipConfig(&((CMW_IMX296_t *)io_ctx)->ctx_driver, mirrorFlip);
}

static int32_t CMW_IMX296_GetSensorInfo(void *io_ctx, ISP_SensorInfoTypeDef *info)
{
  if ((io_ctx == NULL) || (info == NULL))
  {
    return CMW_ERROR_WRONG_PARAM;
  }

  if (sizeof(info->name) >= strlen(IMX296_NAME) + 1)
  {
    strcpy(info->name, IMX296_NAME);
  }
  else
  {
    return CMW_ERROR_COMPONENT_FAILURE;
  }

  info->bayer_pattern = IMX296_BAYER_PATTERN;
  info->color_depth   = IMX296_COLOR_DEPTH;
  info->width         = IMX296_WIDTH;
  info->height        = IMX296_HEIGHT;
  info->gain_min      = IMX296_GAIN_MIN;
  info->gain_max      = IMX296_GAIN_MAX;
  info->again_max     = IMX296_AGAIN_MAX;
  info->exposure_min  = IMX296_EXPOSURE_MIN;
  info->exposure_max  = IMX296_EXPOSURE_MAX;

  return CMW_ERROR_NONE;
}

static int32_t CMW_IMX296_SetTestPattern(void *io_ctx, int32_t mode)
{
  return IMX296_SetTestPattern(&((CMW_IMX296_t *)io_ctx)->ctx_driver, mode);
}

static int32_t CMW_IMX296_Init(void *io_ctx, CMW_Sensor_Init_t *initSensor)
{
  int ret = CMW_ERROR_NONE;
  uint32_t resolution;
  CMW_IMX296_config_t *sensor_config;

  sensor_config = (CMW_IMX296_config_t *)(initSensor->sensor_config);
  if (sensor_config == NULL)
  {
    printf("[IMX296] sensor_config is NULL\r\n");
    return CMW_ERROR_WRONG_PARAM;
  }

  ret = CMW_IMX296_GetResType(initSensor->width, initSensor->height, &resolution);
  if (ret)
  {
    printf("[IMX296] GetResType failed: w=%lu h=%lu\r\n", initSensor->width, initSensor->height);
    return CMW_ERROR_WRONG_PARAM;
  }

  printf("[IMX296] IMX296_Init start\r\n");
  ret = IMX296_Init(&((CMW_IMX296_t *)io_ctx)->ctx_driver, resolution, sensor_config->pixel_format);
  if (ret != IMX296_OK)
  {
    printf("[IMX296] IMX296_Init FAILED ret=%d\r\n", ret);
    return CMW_ERROR_COMPONENT_FAILURE;
  }

  ret = CMW_IMX296_SetMirrorFlip(io_ctx, initSensor->mirrorFlip);
  if (ret)
  {
    printf("[IMX296] SetMirrorFlip FAILED ret=%d\r\n", ret);
    return CMW_ERROR_WRONG_PARAM;
  }

  printf("[IMX296] Init done (%lux%lu)\r\n", initSensor->width, initSensor->height);
  return CMW_ERROR_NONE;
}

void CMW_IMX296_SetDefaultSensorValues(CMW_IMX296_config_t *imx296_config)
{
  assert(imx296_config != NULL);
  imx296_config->pixel_format = CMW_PIXEL_FORMAT_RAW10;
}

/* Initial manual exposure/gain values used when AEC is disabled.
 * Reasonable starting point for typical indoor lighting.
 * IMX296 gain range: 0 (0 dB) to 480 (48 dB), 0.3 dB step.
 * IMX296 exposure: in microseconds.
 *
 * Exposure 8333us = 1/120 s, exactly one cycle of 60 Hz AC light flicker
 * (KR/JP-East/US). This integrates over one full light cycle, eliminating
 * frame-to-frame brightness variation from fluorescent / LED lighting.
 *
 * If image is too dark at this exposure, raise gain (up to ~18000 = 18 dB)
 * rather than lengthening exposure — keep exposure at a multiple of 8333us
 * (8333, 16666, 25000, 33333) to maintain flicker rejection.
 */
#define IMX296_INIT_GAIN_MDB    (6000)    /* 6 dB  (= 2x analog gain) */
#define IMX296_INIT_EXPO_US     (8333)    /* 1/120 s — anti-flicker for 60 Hz mains */

static int32_t CMW_IMX296_Start(void *io_ctx)
{
  int ret;
#ifndef ISP_MW_TUNING_TOOL_SUPPORT
  /* Initialize ISP with IMX296-dedicated IQ parameter cache.
   * AEC is currently disabled in IQParam — using fixed gain/exposure below.
   */
  ret = ISP_Init(&((CMW_IMX296_t *)io_ctx)->hIsp,
                 ((CMW_IMX296_t *)io_ctx)->hdcmipp,
                 0,
                 &((CMW_IMX296_t *)io_ctx)->appliHelpers,
                 &ISP_IQParamCacheInit_IMX296);
  if (ret) { printf("[IMX296] ISP_Init FAILED ret=%d\r\n", ret); }

  ret = ISP_Start(&((CMW_IMX296_t *)io_ctx)->hIsp);
  if (ret) { printf("[IMX296] ISP_Start FAILED ret=%d\r\n", ret); }
#endif

  ret = IMX296_SetFrequency(&((CMW_IMX296_t *)io_ctx)->ctx_driver, IMX296_INCK_37MHZ);
  if (ret != IMX296_OK)
  {
    return CMW_ERROR_COMPONENT_FAILURE;
  }

  ret = IMX296_Start(&((CMW_IMX296_t *)io_ctx)->ctx_driver);
  if (ret != IMX296_OK)
  {
    printf("[IMX296] sensor Start FAILED ret=%d\r\n", ret);
    return CMW_ERROR_COMPONENT_FAILURE;
  }
#if 0
  /* Apply initial manual exposure/gain (AEC is off).
   * Adjust via IMX296_INIT_* defines if image is too dark / bright.
   */
  (void)IMX296_SetGain(&((CMW_IMX296_t *)io_ctx)->ctx_driver, IMX296_INIT_GAIN_MDB);
  (void)IMX296_SetExposure(&((CMW_IMX296_t *)io_ctx)->ctx_driver, IMX296_INIT_EXPO_US);
  printf("[IMX296] manual expo=%dus gain=%dmdB\r\n",
         IMX296_INIT_EXPO_US, IMX296_INIT_GAIN_MDB);
#endif
  return CMW_ERROR_NONE;
}

static int32_t CMW_IMX296_Run(void *io_ctx)
{
#ifndef ISP_MW_TUNING_TOOL_SUPPORT
  /* 반환값 무시 */
  ISP_BackgroundProcess(&((CMW_IMX296_t *)io_ctx)->hIsp);
#endif
  return CMW_ERROR_NONE;
}

#if 0
static void CMW_IMX296_PowerOn(CMW_IMX296_t *io_ctx)
{
  /* IMX296 power-on sequence:
   * 1. DVDD(1.2V) -> OVDD(1.8V) -> AVDD(2.8V) 순서로 파워 인가
   * 2. 파워 안정화 후 XCLR(NRST) Low 500ns 이상 유지
   * 3. XCLR High 로 시스템 클리어
   * 4. 레지스터 설정 시작
   *
   * CN14 핀 매핑 (MB1939 기준):
   *   ShutdownPin : PC8 (CN14-17) NRST_CAM  → IMX296 XCLR
   *   EnablePin   : PD2 (CN14-18) EN_MODULE → 모듈 전원 enable
   */
  io_ctx->EnablePin(1);   /* 모듈 전원 enable (1.2V DVDD + 24MHz CAM_CLK) */
  io_ctx->ShutdownPin(0); /* XCLR Low */
  io_ctx->Delay(1);       /* 500ns 이상 대기 (1ms로 마진 확보) */
  io_ctx->ShutdownPin(1); /* XCLR High – 시스템 클리어 해제 */
  io_ctx->Delay(1);       /* 센서 ready 대기 */
}
#endif

static void CMW_IMX296_PowerOn(CMW_IMX296_t *io_ctx)
{
  /* RPi GS Camera 전용 power-on 시퀀스
   *
   * NOTE: PD2(EN_MODULE)은 IMX296 사용 시 GPIO output이 아니라 TIM1_CH3 PWM
   *       (INCK 클럭 출력)으로 사용된다. 클럭 초기화는 app_camerapipeline.c의
   *       IMX296_InckClock_Init()에서 미리 수행되며, 여기서는 호출하지 않는다.
   *       따라서 EnablePin() 호출은 의도적으로 생략한다.
   *
   * - NRST_CAM(PC8) = ShutdownPin: IMX296 RESET (XCLR) 핀
   */
  io_ctx->ShutdownPin(0);  /* RESET assert */
  io_ctx->Delay(10);
  io_ctx->ShutdownPin(1);  /* RESET release */
  io_ctx->Delay(500);      /* IMX296 부팅 대기 (Linux DT: startup-delay-us=500000) */
}

static void CMW_IMX296_VsyncEventCallback(void *io_ctx, uint32_t pipe)
{
#ifndef ISP_MW_TUNING_TOOL_SUPPORT
  switch (pipe)
  {
    case DCMIPP_PIPE0:
      ISP_IncDumpFrameId(&((CMW_IMX296_t *)io_ctx)->hIsp);
      break;
    case DCMIPP_PIPE1:
      ISP_IncMainFrameId(&((CMW_IMX296_t *)io_ctx)->hIsp);
      ISP_GatherStatistics(&((CMW_IMX296_t *)io_ctx)->hIsp);
      break;
    case DCMIPP_PIPE2:
      ISP_IncAncillaryFrameId(&((CMW_IMX296_t *)io_ctx)->hIsp);
      break;
  }
#endif
}

static void CMW_IMX296_FrameEventCallback(void *io_ctx, uint32_t pipe)
{
}

int CMW_IMX296_Probe(CMW_IMX296_t *io_ctx, CMW_Sensor_if_t *imx296_if)
{
  int ret = CMW_ERROR_NONE;
  uint32_t id;

  io_ctx->ctx_driver.IO.Address  = io_ctx->Address;
  io_ctx->ctx_driver.IO.Init     = io_ctx->Init;
  io_ctx->ctx_driver.IO.DeInit   = io_ctx->DeInit;
  io_ctx->ctx_driver.IO.GetTick  = io_ctx->GetTick;
  io_ctx->ctx_driver.IO.ReadReg  = io_ctx->ReadReg;
  io_ctx->ctx_driver.IO.WriteReg = io_ctx->WriteReg;

  CMW_IMX296_PowerOn(io_ctx);

  ret = IMX296_RegisterBusIO(&io_ctx->ctx_driver, &io_ctx->ctx_driver.IO);
  if (ret != IMX296_OK)
  {
    printf("[IMX296] RegisterBusIO FAILED ret=%d\r\n", ret);
    return CMW_ERROR_COMPONENT_FAILURE;
  }

  ret = IMX296_ReadID(&io_ctx->ctx_driver, &id);
  if (ret != IMX296_OK)
  {
    printf("[IMX296] ReadID FAILED ret=%d\r\n", ret);
    return CMW_ERROR_COMPONENT_FAILURE;
  }

  if (id != 296U)
  {
    printf("[IMX296] ID mismatch: expected 296, got %lu\r\n", id);
    return CMW_ERROR_UNKNOWN_COMPONENT;
  }

  printf("[IMX296] Probe OK (id=%lu)\r\n", id);

  memset(imx296_if, 0, sizeof(*imx296_if));
  imx296_if->Init                = CMW_IMX296_Init;
  imx296_if->Start               = CMW_IMX296_Start;
  imx296_if->DeInit              = CMW_IMX296_DeInit;
  imx296_if->Run                 = CMW_IMX296_Run;
  imx296_if->VsyncEventCallback  = CMW_IMX296_VsyncEventCallback;
  imx296_if->FrameEventCallback  = CMW_IMX296_FrameEventCallback;
  imx296_if->ReadID              = CMW_IMX296_ReadID;
  imx296_if->SetGain             = CMW_IMX296_SetGain;
  imx296_if->SetExposure         = CMW_IMX296_SetExposure;
  imx296_if->SetWBRefMode        = CMW_IMX296_SetWBRefMode;
  imx296_if->ListWBRefModes      = CMW_IMX296_ListWBRefModes;
  imx296_if->SetFrequency        = CMW_IMX296_SetFrequency;
  imx296_if->SetFramerate        = CMW_IMX296_SetFramerate;
  imx296_if->SetMirrorFlip       = CMW_IMX296_SetMirrorFlip;
  imx296_if->GetSensorInfo       = CMW_IMX296_GetSensorInfo;
  imx296_if->SetTestPattern      = CMW_IMX296_SetTestPattern;

  return ret;
}
