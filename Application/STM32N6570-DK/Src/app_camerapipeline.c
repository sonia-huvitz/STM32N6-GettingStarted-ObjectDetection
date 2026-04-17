/**
 ******************************************************************************
 * @file    app_camerapipeline.c
 * @author  GPM Application Team
 *
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2023 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */

#include <assert.h>
#include <stdio.h>
#include "cmw_camera.h"
#include "app_camerapipeline.h"
#include "app_config.h"
#include "crop_img.h"
#include "stai_network.h"
#include "stm32n6xx_hal.h"


/* Leave the driver use the default resolution */
#define CAMERA_WIDTH 1456
#define CAMERA_HEIGHT 1088
#define CAMERA_FPS 60

extern int32_t cameraFrameReceived;


/* ============================================================
 *  IMX296 INCK Clock Output (PD2 = TIM1_CH3 PWM)
 *
 *  STM32N6570-DK + Raspberry Pi GS Camera 조합 전용.
 *  RPi GS Camera는 호스트로부터 INCK 공급이 필요한데, CN14 Pin 18 (PD2)이
 *  RPi 핀맵 상 CAM_IO1 (Clock 입력)에 매핑되므로 여기서 클럭을 출력한다.
 *
 *  현재: TIM1 kernel clock = APB2 PCLK = 200MHz, ARR=3 → 50MHz
 *  IMX296 정식 INCK 옵션(54MHz)에 가장 가까운 값으로 검증용 사용.
 * ============================================================ */
static TIM_HandleTypeDef htim_imx296_inck;

static int IMX296_InckClock_Init(void)
{
  GPIO_InitTypeDef gpio = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

  /* 1. 클럭 활성화 */
  __HAL_RCC_TIM1_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /* ↓↓↓ 추가 ↓↓↓ */
  extern uint32_t HAL_RCC_GetPCLK2Freq(void);
  uint32_t pclk2 = HAL_RCC_GetPCLK2Freq();
  printf("[CLK] PCLK2 = %lu Hz\r\n", pclk2);
  printf("[CLK] PCLK2 x2 = %lu Hz\r\n", pclk2 * 2);
  /* ↑↑↑ 추가 ↑↑↑ */

  /* ↓↓↓ 새로 추가 ↓↓↓ */
  extern uint32_t HAL_RCCEx_GetTIMGFreq(void);
  uint32_t timg = HAL_RCCEx_GetTIMGFreq();
  printf("[CLK] TIMG = %lu Hz\r\n", timg);
  /* ↑↑↑ 새로 추가 ↑↑↑ */

  /* 2. PD2 → AF1 (TIM1_CH3) */
  gpio.Pin       = GPIO_PIN_2;
  gpio.Mode      = GPIO_MODE_AF_PP;
  gpio.Pull      = GPIO_NOPULL;
  gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
  gpio.Alternate = GPIO_AF1_TIM1;
  HAL_GPIO_Init(GPIOD, &gpio);

  /* 3. TIM1 PWM: 200MHz / 4 = 50MHz, duty 50% */
  htim_imx296_inck.Instance               = TIM1;
  htim_imx296_inck.Init.Prescaler         = 0;
  htim_imx296_inck.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim_imx296_inck.Init.Period            = 10;       /* ARR */
  htim_imx296_inck.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim_imx296_inck.Init.RepetitionCounter = 0;
  htim_imx296_inck.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim_imx296_inck) != HAL_OK) {
    printf("[IMX296_INCK] HAL_TIM_PWM_Init FAIL\r\n");
    return -1;
  }

  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
  HAL_TIMEx_MasterConfigSynchronization(&htim_imx296_inck, &sMasterConfig);

  sConfigOC.OCMode      = TIM_OCMODE_PWM1;
  sConfigOC.Pulse       = 5;                          /* 50% duty: (ARR+1)/2 = 10/2 = 5 */
  sConfigOC.OCPolarity  = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  sConfigOC.OCFastMode  = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState= TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim_imx296_inck, &sConfigOC, TIM_CHANNEL_3) != HAL_OK) {
    printf("[IMX296_INCK] HAL_TIM_PWM_ConfigChannel FAIL\r\n");
    return -1;
  }

  /* TIM1은 advanced timer라 BDTR enable 필요 */
  sBreakDeadTimeConfig.OffStateRunMode  = TIM_OSSR_DISABLE;
  sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
  sBreakDeadTimeConfig.LockLevel        = TIM_LOCKLEVEL_OFF;
  sBreakDeadTimeConfig.DeadTime         = 0;
  sBreakDeadTimeConfig.BreakState       = TIM_BREAK_DISABLE;
  sBreakDeadTimeConfig.BreakPolarity    = TIM_BREAKPOLARITY_HIGH;
  sBreakDeadTimeConfig.AutomaticOutput  = TIM_AUTOMATICOUTPUT_ENABLE;
  HAL_TIMEx_ConfigBreakDeadTime(&htim_imx296_inck, &sBreakDeadTimeConfig);

  /* 4. PWM 시작 */
  if (HAL_TIM_PWM_Start(&htim_imx296_inck, TIM_CHANNEL_3) != HAL_OK) {
    printf("[IMX296_INCK] HAL_TIM_PWM_Start FAIL\r\n");
    return -1;
  }

  printf("[IMX296_INCK] PD2 PWM started @ ARR=%lu\r\n", htim_imx296_inck.Init.Period);

#if 0
  /* ↓↓↓ 여기에 추가 ↓↓↓ */
  printf("[DBG] CR1   =0x%08lX\r\n", TIM1->CR1);
  printf("[DBG] BDTR  =0x%08lX\r\n", TIM1->BDTR);
  printf("[DBG] CCER  =0x%08lX\r\n", TIM1->CCER);
  printf("[DBG] CCMR2 =0x%08lX\r\n", TIM1->CCMR2);
  printf("[DBG] CNT_a =%lu\r\n", TIM1->CNT);
  HAL_Delay(1);
  printf("[DBG] CNT_b =%lu\r\n", TIM1->CNT);
  printf("[DBG] MODER =0x%08lX\r\n", GPIOD->MODER);
  printf("[DBG] AFRL  =0x%08lX\r\n", GPIOD->AFR[0]);
  /* ↑↑↑ 여기까지 ↑↑↑ */
#endif
  return 0;
}


/* ============================================================
 *  I2C Bus Scanner - IMX296 주소 확인용 임시 디버그 코드
 *  사용 후 반드시 제거할 것
 * ============================================================ */
static void I2C_BusScan_Debug(void)
{
  extern I2C_HandleTypeDef hbus_i2c1;
  extern I2C_HandleTypeDef hbus_i2c2;
  HAL_StatusTypeDef status;
  uint8_t found_count;

  /* ===== I2C1 스캔 ===== */
  printf("\r\n========== I2C1 (hbus_i2c1) Bus Scan ==========\r\n");
  found_count = 0;
  for (uint8_t addr = 0x00; addr < 0x80; addr++)
  {
    uint16_t addr_8bit = (uint16_t)(addr << 1);
    status = HAL_I2C_IsDeviceReady(&hbus_i2c1, addr_8bit, 2, 10);
    if (status == HAL_OK)
    {
      printf("  [I2C1 FOUND] 7-bit = 0x%02X (8-bit = 0x%02X)\r\n",
             addr, addr_8bit);
      found_count++;
    }
  }
  printf("I2C1 scan complete. Found: %d\r\n", found_count);

  /* ===== I2C2 스캔 ===== */
  printf("\r\n========== I2C2 (hbus_i2c2) Bus Scan ==========\r\n");
  found_count = 0;
  for (uint8_t addr = 0x00; addr < 0x80; addr++)
  {
    uint16_t addr_8bit = (uint16_t)(addr << 1);
    status = HAL_I2C_IsDeviceReady(&hbus_i2c2, addr_8bit, 2, 10);
    if (status == HAL_OK)
    {
      printf("  [I2C2 FOUND] 7-bit = 0x%02X (8-bit = 0x%02X)\r\n",
             addr, addr_8bit);
      found_count++;
    }
  }
  printf("I2C2 scan complete. Found: %d\r\n", found_count);
  printf("================================================\r\n\r\n");
}

static void Scan_0x64_Registers(void)
{
  extern I2C_HandleTypeDef hbus_i2c1;
  uint8_t val;
  HAL_StatusTypeDef status;

  printf("\r\n========== 0x64 Register Dump ==========\r\n");
  for (uint8_t reg = 0x00; reg < 0x10; reg++)
  {
    status = HAL_I2C_Mem_Read(&hbus_i2c1, 0xC8, reg, 1, &val, 1, 100);
    printf("  Reg 0x%02X = 0x%02X  %s\r\n",
           reg, val, (status == HAL_OK) ? "OK" : "FAIL");
  }
  printf("========================================\r\n\r\n");
}

static void DCMIPP_PipeInitDisplay(CMW_CameraInit_t *camConf, uint32_t *bg_width, uint32_t *bg_height)
{
  CMW_Aspect_Ratio_Mode_t aspect_ratio;
  CMW_DCMIPP_Conf_t dcmipp_conf = {0};
  int ret;

  if (ASPECT_RATIO_MODE == ASPECT_RATIO_CROP)
  {
    aspect_ratio = CMW_Aspect_ratio_crop;
  }
  else if (ASPECT_RATIO_MODE == ASPECT_RATIO_FIT)
  {
    aspect_ratio = CMW_Aspect_ratio_fit;
  }
  else if (ASPECT_RATIO_MODE == ASPECT_RATIO_FULLSCREEN)
  {
    aspect_ratio = CMW_Aspect_ratio_fullscreen;
  }

  int lcd_bg_width;
  int lcd_bg_height;

  lcd_bg_height = (camConf->height <= SCREEN_HEIGHT) ? camConf->height : SCREEN_HEIGHT;

#if ASPECT_RATIO_MODE == ASPECT_RATIO_FULLSCREEN
  lcd_bg_width = (((camConf->width*lcd_bg_height)/camConf->height) - ((camConf->width*lcd_bg_height)/camConf->height) % 16);
#else
  lcd_bg_width = (camConf->height <= SCREEN_HEIGHT) ? camConf->height : SCREEN_HEIGHT;
#endif

  *bg_width = lcd_bg_width;
  *bg_height = lcd_bg_height;

  dcmipp_conf.output_width = lcd_bg_width;
  dcmipp_conf.output_height = lcd_bg_height;
  dcmipp_conf.output_format = DCMIPP_PIXEL_PACKER_FORMAT_RGB565_1;
  dcmipp_conf.output_bpp = 2;
  dcmipp_conf.mode = aspect_ratio;
  dcmipp_conf.enable_gamma_conversion = 0;
  uint32_t pitch;
  ret = CMW_CAMERA_SetPipeConfig(DCMIPP_PIPE1, &dcmipp_conf, &pitch);
  assert(ret == HAL_OK);
  assert(dcmipp_conf.output_width * dcmipp_conf.output_bpp == pitch);
}

static void DCMIPP_PipeInitNn(uint32_t *pitch)
{
  CMW_Aspect_Ratio_Mode_t aspect_ratio;
  CMW_DCMIPP_Conf_t dcmipp_conf;
  int ret;

  if (ASPECT_RATIO_MODE == ASPECT_RATIO_CROP)
  {
    aspect_ratio = CMW_Aspect_ratio_crop;
  }
  else if (ASPECT_RATIO_MODE == ASPECT_RATIO_FIT)
  {
    aspect_ratio = CMW_Aspect_ratio_fit;
  }
  else if (ASPECT_RATIO_MODE == ASPECT_RATIO_FULLSCREEN)
  {
    aspect_ratio = CMW_Aspect_ratio_fit;
  }

  dcmipp_conf.output_width = STAI_NETWORK_IN_1_WIDTH;
  dcmipp_conf.output_height = STAI_NETWORK_IN_1_HEIGHT;
  dcmipp_conf.output_format = DCMIPP_PIXEL_PACKER_FORMAT_RGB888_YUV444_1;
  dcmipp_conf.output_bpp = STAI_NETWORK_IN_1_CHANNEL;
  dcmipp_conf.mode = aspect_ratio;
  dcmipp_conf.enable_swap = COLOR_MODE;
  dcmipp_conf.enable_gamma_conversion = 0;
  ret = CMW_CAMERA_SetPipeConfig(DCMIPP_PIPE2, &dcmipp_conf, pitch);
  assert(ret == HAL_OK);
}

/**
* @brief Init the camera and the 2 DCMIPP pipes
* @param lcd_bg_width display width
* @param lcd_bg_height display height
* @param pitch_nn output pitch computed by the CMW
*/
void CameraPipeline_Init(uint32_t *lcd_bg_width, uint32_t *lcd_bg_height, uint32_t *pitch_nn)
{
  int ret;
  CMW_CameraInit_t cam_conf;

  /* ↓↓↓ IMX296 INCK 클럭 출력 시작 (CMW_CAMERA_Init 전에 필수) ↓↓↓ */
  IMX296_InckClock_Init();
  HAL_Delay(10);  /* 클럭 안정화 */
  /* ↑↑↑ */

  cam_conf.width = CAMERA_WIDTH;
  cam_conf.height = CAMERA_HEIGHT;
  cam_conf.fps = CAMERA_FPS;
  cam_conf.mirror_flip = CAMERA_FLIP;

  ret = CMW_CAMERA_Init(&cam_conf, NULL);

  /* ↓↓↓ assert 전에 스캔 (I2C가 초기화된 상태에서) ↓↓↓ */
  printf("\r\n[DEBUG] CMW_CAMERA_Init returned: %d\r\n", ret);
  //I2C_BusScan_Debug();
  //Scan_0x64_Registers();
  /* ↑↑↑ */

  assert(ret == CMW_ERROR_NONE);
  DCMIPP_PipeInitDisplay(&cam_conf, lcd_bg_width, lcd_bg_height);
  DCMIPP_PipeInitNn(pitch_nn);
}

void CameraPipeline_DeInit(void)
{
  int ret;
  ret = CMW_CAMERA_DeInit();
  assert(ret == CMW_ERROR_NONE);
}

void CameraPipeline_DisplayPipe_Start(uint8_t *display_pipe_dst, uint32_t cam_mode)
{
  int ret;
  ret = CMW_CAMERA_Start(DCMIPP_PIPE1, display_pipe_dst, cam_mode);
  printf("[CameraPipeline] DisplayPipe_Start ret=%d\r\n", ret);   /* 추가 */
  assert(ret == CMW_ERROR_NONE);
}

void CameraPipeline_NNPipe_Start(uint8_t *nn_pipe_dst, uint32_t cam_mode)
{
  int ret;

  ret = CMW_CAMERA_Start(DCMIPP_PIPE2, nn_pipe_dst, cam_mode);
  assert(ret == CMW_ERROR_NONE);
}

void CameraPipeline_DisplayPipe_Stop()
{
  int ret;
  ret = CMW_CAMERA_Suspend(DCMIPP_PIPE1);
  assert(ret == CMW_ERROR_NONE);
}

void CameraPipeline_IspUpdate(void)
{
  int ret = CMW_ERROR_NONE;
  ret = CMW_CAMERA_Run();
  assert(ret == CMW_ERROR_NONE);
}

/**
  * @brief  Frame event callback
  * @param  hdcmipp pointer to the DCMIPP handle
  * @retval None
  */
#if 0
int CMW_CAMERA_PIPE_FrameEventCallback(uint32_t pipe)
{
  static uint32_t pipe1_count = 0;
  static uint32_t pipe2_count = 0;
  
  switch (pipe)
  {
    case DCMIPP_PIPE1 :
      pipe1_count++;
      if ((pipe1_count % 30) == 1) {
        printf("[FRAME] PIPE1 count=%lu\r\n", pipe1_count);
      }
      break;
    case DCMIPP_PIPE2 :
      pipe2_count++;
      cameraFrameReceived++;
      break;
  }
  return 0;
}
#endif
int CMW_CAMERA_PIPE_FrameEventCallback(uint32_t pipe)
{
  switch (pipe)
  {
    case DCMIPP_PIPE2 :
      cameraFrameReceived++;
      break;
  }
  return 0;
}

void CMW_CAMERA_PIPE_ErrorCallback(uint32_t pipe)
{
  static uint32_t err_count = 0;
  err_count++;
  if ((err_count % 100) == 1) {
    printf("[DCMIPP_ERR] pipe=%lu count=%lu\r\n", pipe, err_count);
  }
}

void CameraPipeline_DebugFrameCount(void)
{
  static uint32_t last_print_tick = 0;
  static int32_t last_count = 0;

  if (HAL_GetTick() - last_print_tick > 1000) {
    int32_t cur_count = cameraFrameReceived;
    #if 0
    printf("[FRAME] cameraFrameReceived = %ld (delta=%ld)\r\n", cur_count, cur_count - last_count);
    #endif
    last_count = cur_count;
    last_print_tick = HAL_GetTick();
  }
}