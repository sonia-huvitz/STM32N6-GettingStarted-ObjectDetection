/**
  ******************************************************************************
  * @file    imx296_reg.h
  * @brief   IMX296 register definitions
  *
  *  Source: Linux kernel drivers/media/i2c/imx296.c (GPL-2.0, Laurent Pinchart)
  ******************************************************************************
  */

#ifndef IMX296_REG_H
#define IMX296_REG_H

#include <cmsis_compiler.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Mode control ---- */
#define IMX296_REG_CTRL00         0x3000
#define IMX296_MODE_OPERATING       0x00
#define IMX296_MODE_STANDBY         0x01

#define IMX296_REG_CTRL08         0x3008   /* bit0: register hold          */
#define IMX296_REG_CTRL0A         0x300A   /* bit0: XMSTA (master stop)    */
#define IMX296_REG_CTRL0D         0x300D   /* window / binning mode        */
#define IMX296_REG_CTRL0E         0x300E   /* bit0:VREVERSE  bit1:HREVERSE */

/* ---- Timing ---- */
#define IMX296_REG_VMAX           0x3010   /* 3-byte, LSB first */
#define IMX296_REG_HMAX           0x3014   /* 2-byte, LSB first */

/* ---- Shutter ---- */
#define IMX296_REG_SHS1           0x308D   /* 3-byte, LSB first */

/* ---- Clock select ---- */
#define IMX296_REG_INCKSEL0       0x3089
#define IMX296_REG_INCKSEL1       0x308A
#define IMX296_REG_INCKSEL2       0x308B
#define IMX296_REG_INCKSEL3       0x308C

/* ---- Gain ---- */
#define IMX296_REG_GAINCTRL       0x3200   /* 0x01 = normal WD gain mode   */
#define IMX296_REG_GAIN           0x3204   /* 2-byte, 0..480 (0.1dB/step)  */
#define IMX296_REG_GAINDLY        0x3212   /* 0x08 = no delay              */

/* ---- Test pattern ---- */
#define IMX296_REG_PGCTRL         0x3238
#define IMX296_PGCTRL_REGEN         (1U << 0)
#define IMX296_PGCTRL_THRU          (1U << 1)
#define IMX296_PGCTRL_CLKEN         (1U << 2)
#define IMX296_PGCTRL_MODE(n)       ((uint8_t)((n) << 3))
#define IMX296_REG_PGHPOS         0x3239   /* 2-byte */
#define IMX296_REG_PGVPOS         0x323C   /* 2-byte */
#define IMX296_REG_PGHPSTEP       0x323E
#define IMX296_REG_PGVPSTEP       0x323F
#define IMX296_REG_PGHPNUM        0x3240
#define IMX296_REG_PGVPNUM        0x3241
#define IMX296_REG_PGDATA1        0x3244   /* 2-byte */
#define IMX296_REG_PGDATA2        0x3246   /* 2-byte */
#define IMX296_REG_PGHGSTEP       0x3249

/* ---- Black level ---- */
#define IMX296_REG_BLKLEVEL       0x3254   /* 2-byte */
#define IMX296_REG_BLKLEVELAUTO   0x3022
#define IMX296_BLKLEVELAUTO_ON      0x01
#define IMX296_BLKLEVELAUTO_OFF     0xF0

/* ---- Sensor info ---- */
#define IMX296_REG_SENSOR_INFO    0x3148   /* 2-byte */
#define IMX296_SENSOR_INFO_MONO     (1U << 15)
#define IMX296_SENSOR_INFO_IMX296LQ 0x4A00U  /* color */
#define IMX296_SENSOR_INFO_IMX296LL 0xCA00U  /* mono  */

/* ---- Misc ---- */
#define IMX296_REG_CTRL418C       0x418C
#define IMX296_REG_GTTABLENUM     0x4114

/* ---- Sensor geometry ---- */
#define IMX296_WIDTH              1456U
#define IMX296_HEIGHT             1088U

/* ---- Gain limits (mdB, upper layer units) ---- */
#define IMX296_GAIN_MIN           0            /*  0 dB */
#define IMX296_GAIN_MAX           (48  * 1000) /* 48 dB */
#define IMX296_AGAIN_MAX          (48  * 1000)
#define IMX296_GAIN_DEFAULT       0
#define IMX296_GAIN_UNIT_MDB      100          /* 0.1dB/step = 100 mdB */

/* ---- Exposure ---- */
/* HMAX=1100, internal clock=74.25MHz → 1H ≈ 14.815 us */
#define IMX296_1H_PERIOD_USEC     (1100.0F / 74250000.0F * 1000000.0F)
#define IMX296_SHS_MIN            4U
#define IMX296_EXPOSURE_MIN       15
#define IMX296_EXPOSURE_MAX       33000
#define IMX296_EXPOSURE_DEFAULT   10000

/* ---- Sensor name / ISP info ---- */
#define IMX296_NAME               "IMX296"
#define IMX296_BAYER_PATTERN      0    /* RGGB */
#define IMX296_COLOR_DEPTH        10   /* bits */

/************** I/O abstraction *******************/
typedef int32_t (*IMX296_Write_Func)(void *, uint16_t, uint8_t *, uint16_t);
typedef int32_t (*IMX296_Read_Func) (void *, uint16_t, uint8_t *, uint16_t);

typedef struct
{
  IMX296_Write_Func  WriteReg;
  IMX296_Read_Func   ReadReg;
  void              *handle;
} imx296_ctx_t;

int32_t imx296_write_reg(imx296_ctx_t *ctx, uint16_t reg, uint8_t *pdata, uint16_t length);
int32_t imx296_read_reg (imx296_ctx_t *ctx, uint16_t reg, uint8_t *pdata, uint16_t length);

#ifdef __cplusplus
}
#endif

#endif /* IMX296_REG_H */
