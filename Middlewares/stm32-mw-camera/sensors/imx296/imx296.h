/**
  ******************************************************************************
  * @file    imx296.h
  * @brief   IMX296 Global Shutter CMOS sensor driver header
  *          (Sony IMX296LQR color / IMX296LLR mono)
  ******************************************************************************
  */

#ifndef IMX296_H
#define IMX296_H

#ifdef __cplusplus
extern "C" {
#endif

#include "imx296_reg.h"
#include <stddef.h>

/* ---- Return codes ---- */
#define IMX296_OK       ( 0)
#define IMX296_ERROR    (-1)

/* ---- Chip ID ---- */
#define IMX296_CHIP_ID_COLOR    0xC1U   /* IMX296LQR color */
#define IMX296_CHIP_ID_MONO     0xD1U   /* IMX296LLR mono  */

/* ---- Resolution ---- */
#define IMX296_R1456_1088    0U

/* ---- Pixel format ---- */
#define IMX296_RAW_RGGB10   10U

/* ---- Input clock ---- */
#define IMX296_INCK_37MHZ    0U   /* 37.125 MHz – RPi GS Camera default */
#define IMX296_INCK_54MHZ    1U
#define IMX296_INCK_74MHZ    2U   /* 74.25 MHz */

/* ---- Mirror / Flip ---- */
#define IMX296_MIRROR_FLIP_NONE   0x00U
#define IMX296_FLIP               0x01U
#define IMX296_MIRROR             0x02U
#define IMX296_MIRROR_FLIP        0x03U

/* ---- IO function pointer types ---- */
typedef int32_t (*IMX296_Init_Func)    (void);
typedef int32_t (*IMX296_DeInit_Func)  (void);
typedef int32_t (*IMX296_GetTick_Func) (void);
typedef int32_t (*IMX296_WriteReg_Func)(uint16_t, uint16_t, uint8_t *, uint16_t);
typedef int32_t (*IMX296_ReadReg_Func) (uint16_t, uint16_t, uint8_t *, uint16_t);

typedef struct
{
  IMX296_Init_Func      Init;
  IMX296_DeInit_Func    DeInit;
  uint16_t              Address;
  IMX296_WriteReg_Func  WriteReg;
  IMX296_ReadReg_Func   ReadReg;
  IMX296_GetTick_Func   GetTick;
} IMX296_IO_t;

typedef struct
{
  IMX296_IO_t   IO;
  imx296_ctx_t  Ctx;
  uint8_t       IsInitialized;
} IMX296_Object_t;

typedef struct
{
  uint32_t Config_Resolution;
  uint32_t Config_LightMode;
  uint32_t Config_SpecialEffect;
  uint32_t Config_Brightness;
  uint32_t Config_Saturation;
  uint32_t Config_Contrast;
  uint32_t Config_HueDegree;
  uint32_t Config_Gain;
  uint32_t Config_Exposure;
  uint32_t Config_MirrorFlip;
  uint32_t Config_Zoom;
  uint32_t Config_NightMode;
  uint32_t Config_ExposureMode;
  uint32_t Config_SensorInfo;
  uint32_t Config_TestPattern;
} IMX296_Capabilities_t;

/* ---- Public API ---- */
int32_t IMX296_RegisterBusIO   (IMX296_Object_t *pObj, IMX296_IO_t *pIO);
int32_t IMX296_Init            (IMX296_Object_t *pObj, uint32_t Resolution, uint32_t PixelFormat);
int32_t IMX296_Start           (IMX296_Object_t *pObj);
int32_t IMX296_DeInit          (IMX296_Object_t *pObj);
int32_t IMX296_ReadID          (IMX296_Object_t *pObj, uint32_t *Id);
int32_t IMX296_GetCapabilities (IMX296_Object_t *pObj, IMX296_Capabilities_t *Capabilities);
int32_t IMX296_SetGain         (IMX296_Object_t *pObj, int32_t gain);
int32_t IMX296_SetExposure     (IMX296_Object_t *pObj, int32_t exposure);
int32_t IMX296_SetFrequency    (IMX296_Object_t *pObj, int32_t frequency);
int32_t IMX296_SetFramerate    (IMX296_Object_t *pObj, int32_t framerate);
int32_t IMX296_MirrorFlipConfig(IMX296_Object_t *pObj, uint32_t Config);
int32_t IMX296_SetTestPattern  (IMX296_Object_t *pObj, int32_t mode);

#ifdef __cplusplus
}
#endif

#endif /* IMX296_H */
