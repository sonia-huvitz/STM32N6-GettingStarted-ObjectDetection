/**
  ******************************************************************************
  * @file    imx296.c
  * @brief   IMX296 Global Shutter CMOS sensor driver
  *          (Sony IMX296LQR color / IMX296LLR mono)
  *
  *  Register sequences sourced from:
  *    Linux kernel drivers/media/i2c/imx296.c
  *    (GPL-2.0, Laurent Pinchart <laurent.pinchart@ideasonboard.com>)
  ******************************************************************************
  */

#include "imx296.h"
#include <string.h>
#include <stdio.h>

/* --------------------------------------------------------------------------
 * Verbose I2C trace control
 *
 *   By default, per-transaction I2C prints (Write8/Write16/Write24, init
 *   table, ReadID steps) are disabled — they flood UART during streaming
 *   because the ISP re-writes gain/exposure every frame.
 *
 *   Define IMX296_VERBOSE_I2C (e.g. via -DIMX296_VERBOSE_I2C at compile
 *   time, or by uncommenting the line below) to re-enable them for
 *   low-level bring-up debugging.
 * -------------------------------------------------------------------------- */
/* #define IMX296_VERBOSE_I2C */

#ifdef IMX296_VERBOSE_I2C
  #define IMX296_TRACE(...)  printf(__VA_ARGS__)
#else
  #define IMX296_TRACE(...)  do { } while (0)
#endif

#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

/* --------------------------------------------------------------------------
 * Register value table helpers
 * -------------------------------------------------------------------------- */
struct regval8  { uint16_t addr; uint8_t  val; };
struct regval16 { uint16_t addr; uint16_t val; };

/* --------------------------------------------------------------------------
 * Vendor init table
 * Extracted from Linux kernel imx296_init_table[].
 * First entry (0x3005=0xf0) activates CSI-2 output.
 * -------------------------------------------------------------------------- */
static const struct regval8 imx296_init_table[] = {
  { 0x3005, 0xf0 },
  { 0x309e, 0x04 },
  { 0x30a0, 0x04 },
  { 0x30a1, 0x3c },
  { 0x30a4, 0x5f },
  { 0x30a8, 0x91 },
  { 0x30ac, 0x28 },
  { 0x30af, 0x0b },
  { 0x30df, 0x00 },
  { 0x3165, 0x00 },
  { 0x3169, 0x10 },
  { 0x316a, 0x02 },
  { 0x31c8, 0xf3 },  /* exposure-related */
  { 0x31d0, 0xf4 },  /* exposure-related */
  { 0x321a, 0x00 },
  { 0x3226, 0x02 },
  { 0x3256, 0x01 },
  { 0x3541, 0x72 },
  { 0x3516, 0x77 },
  { 0x350b, 0x7f },
  { 0x3758, 0xa3 },
  { 0x3759, 0x00 },
  { 0x375a, 0x85 },
  { 0x375b, 0x00 },
  { 0x3832, 0xf5 },
  { 0x3833, 0x00 },
  { 0x38a2, 0xf6 },
  { 0x38a3, 0x00 },
  { 0x3a00, 0x80 },
  { 0x3d48, 0xa3 },
  { 0x3d49, 0x00 },
  { 0x3d4a, 0x85 },
  { 0x3d4b, 0x00 },
  { 0x400e, 0x58 },
  { 0x4014, 0x1c },
  { 0x4041, 0x2a },
  { 0x40a2, 0x06 },
  { 0x40c1, 0xf6 },
  { 0x40c7, 0x0f },
  { 0x40c8, 0x00 },
  { 0x4174, 0x00 },
};

/* --------------------------------------------------------------------------
 * Clock parameter table
 * { freq_Hz, incksel[0..3], ctrl418c }
 * From Linux kernel imx296_clk_params[].
 * -------------------------------------------------------------------------- */
typedef struct {
  uint32_t freq;
  uint8_t  incksel[4];
  uint8_t  ctrl418c;
} imx296_clk_params_t;

static const imx296_clk_params_t imx296_clk_table[] = {
  { 37125000U, { 0x80, 0x0b, 0x80, 0x08 }, 116 },  /* IMX296_INCK_37MHZ */
  { 54000000U, { 0xb0, 0x0f, 0xb0, 0x0c }, 168 },  /* IMX296_INCK_54MHZ */
  { 74250000U, { 0x80, 0x0f, 0x80, 0x0c }, 232 },  /* IMX296_INCK_74MHZ */
};

/* VMAX values for each framerate at 37.125MHz (HMAX=1100)
 * VMAX = total_lines = active + blanking
 * 60fps: 1132,  30fps: 2264,  15fps: 4528 */
typedef struct { int32_t fps; uint32_t vmax; } imx296_fps_t;

static const imx296_fps_t imx296_fps_table[] = {
  { 60, 1132U },
  { 30, 2264U },
  { 15, 4528U },
};

/* --------------------------------------------------------------------------
 * Private helpers
 * -------------------------------------------------------------------------- */
static int32_t IMX296_Write8(IMX296_Object_t *pObj, uint16_t reg, uint8_t val)
{
  int32_t ret = imx296_write_reg(&pObj->Ctx, reg, &val, 1);
  IMX296_TRACE("[IMX296] Write8 addr=0x%02X reg=0x%04X val=0x%02X ret=%ld\r\n",
               pObj->IO.Address, reg, val, ret);
  return ret;
}

static int32_t IMX296_WriteTable8(IMX296_Object_t *pObj,
                                   const struct regval8 *regs, uint32_t size) __attribute__((unused));
static int32_t IMX296_WriteTable8(IMX296_Object_t *pObj,
                                   const struct regval8 *regs, uint32_t size)
{
  uint32_t i;
  int32_t  ret = IMX296_OK;

  IMX296_TRACE("[IMX296] WriteTable8 start, size=%lu\r\n", size);
  for (i = 0; i < size; i++)
  {
    int32_t r = imx296_write_reg(&pObj->Ctx, regs[i].addr,
                                  (uint8_t *)&regs[i].val, 1);
    IMX296_TRACE("[IMX296] Table[%lu] reg=0x%04X val=0x%02X ret=%ld\r\n",
                 i, regs[i].addr, regs[i].val, r);
    if (r != IMX296_OK)
    {
      ret = IMX296_ERROR;
      break;
    }
  }
  IMX296_TRACE("[IMX296] WriteTable8 done, ret=%ld\r\n", ret);
  return ret;
}

static int32_t IMX296_Write16(IMX296_Object_t *pObj, uint16_t reg, uint16_t val)
{
  uint8_t buf[2] = { (uint8_t)(val & 0xFF), (uint8_t)(val >> 8) };
  int32_t ret = imx296_write_reg(&pObj->Ctx, reg, buf, 2);
  IMX296_TRACE("[IMX296] Write16 reg=0x%04X val=0x%04X ret=%ld\r\n", reg, val, ret);
  return ret;
}

static int32_t IMX296_Write24(IMX296_Object_t *pObj, uint16_t reg, uint32_t val)
{
  uint8_t buf[3] = {
    (uint8_t)( val        & 0xFF),
    (uint8_t)((val >>  8) & 0xFF),
    (uint8_t)((val >> 16) & 0xFF)
  };
  int32_t ret = imx296_write_reg(&pObj->Ctx, reg, buf, 3);
  IMX296_TRACE("[IMX296] Write24 reg=0x%04X val=0x%06lX ret=%ld\r\n", reg, val, ret);
  return ret;
}

static int32_t IMX296_Read16(IMX296_Object_t *pObj, uint16_t reg, uint16_t *val)
{
  uint8_t buf[2] = { 0, 0 };
  int32_t ret = imx296_read_reg(&pObj->Ctx, reg, buf, 2);
  if (ret == IMX296_OK)
  {
    *val = (uint16_t)(buf[0] | ((uint16_t)buf[1] << 8));
  }
  return ret;
}

static int32_t IMX296_Read24(IMX296_Object_t *pObj, uint16_t reg, uint32_t *val)
{
  uint8_t buf[3] = { 0, 0, 0 };
  int32_t ret = imx296_read_reg(&pObj->Ctx, reg, buf, 3);
  if (ret == IMX296_OK)
  {
    *val = (uint32_t)buf[0]
         | ((uint32_t)buf[1] << 8)
         | ((uint32_t)buf[2] << 16);
  }
  return ret;
}

static int32_t IMX296_Delay(IMX296_Object_t *pObj, uint32_t ms)
{
  uint32_t start = pObj->IO.GetTick();
  while ((pObj->IO.GetTick() - start) < ms) {}
  return IMX296_OK;
}

static int32_t IMX296_ReadRegWrap(void *handle, uint16_t Reg,
                                   uint8_t *pData, uint16_t Length)
{
  IMX296_Object_t *pObj = (IMX296_Object_t *)handle;
  return pObj->IO.ReadReg(pObj->IO.Address, Reg, pData, Length);
}

static int32_t IMX296_WriteRegWrap(void *handle, uint16_t Reg,
                                    uint8_t *pData, uint16_t Length)
{
  IMX296_Object_t *pObj = (IMX296_Object_t *)handle;
  return pObj->IO.WriteReg(pObj->IO.Address, Reg, pData, Length);
}

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

int32_t IMX296_RegisterBusIO(IMX296_Object_t *pObj, IMX296_IO_t *pIO)
{
  int32_t ret;

  if (pObj == NULL)
  {
    return IMX296_ERROR;
  }

  pObj->IO.Init     = pIO->Init;
  pObj->IO.DeInit   = pIO->DeInit;
  pObj->IO.Address  = pIO->Address;
  pObj->IO.WriteReg = pIO->WriteReg;
  pObj->IO.ReadReg  = pIO->ReadReg;
  pObj->IO.GetTick  = pIO->GetTick;

  pObj->Ctx.ReadReg  = IMX296_ReadRegWrap;
  pObj->Ctx.WriteReg = IMX296_WriteRegWrap;
  pObj->Ctx.handle   = pObj;

  if (pObj->IO.Init != NULL)
  {
    ret = pObj->IO.Init();
  }
  else
  {
    ret = IMX296_ERROR;
  }

  return ret;
}

/**
  * @brief  Initialize sensor: vendor init table + HMAX/VMAX + gain/blklevel
  *         Sensor must be in standby (CTRL00 bit0=1) before calling this.
  *         Call IMX296_SetFrequency() AFTER this to configure INCKSEL.
  */
int32_t IMX296_Init(IMX296_Object_t *pObj, uint32_t Resolution, uint32_t PixelFormat)
{
  int32_t ret = IMX296_OK;

  if (pObj->IsInitialized != 0U)
  {
    return IMX296_OK;
  }

  if (Resolution != IMX296_R1456_1088)
  {
    return IMX296_ERROR;
  }

  /* Standby */
  ret = IMX296_Write8(pObj, IMX296_REG_CTRL00, IMX296_MODE_STANDBY);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  IMX296_Delay(pObj, 1);

  /* Vendor init table */
  IMX296_TRACE("[IMX296] Vendor init table start, entries=%u\r\n",
               (unsigned)ARRAY_SIZE(imx296_init_table));
  for (uint32_t i = 0; i < ARRAY_SIZE(imx296_init_table); i++)
  {
    ret = IMX296_Write8(pObj, imx296_init_table[i].addr, imx296_init_table[i].val);
    if (ret != IMX296_OK)
    {
      printf("[IMX296] Vendor init table FAILED at idx=%lu\r\n", i);
      return IMX296_ERROR;
    }
  }
  IMX296_TRACE("[IMX296] Vendor init table done\r\n");

  /* ROI 비활성화 */
  ret = IMX296_Write8(pObj, 0x3300U, 0x00U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  /* (removed) 0x4182 write: not present in Linux imx296 driver.
   * Likely copied from IMX335 legacy code. Safer to leave Sony defaults.
   */

  /* 윈도우 모드 전체 */
  ret = IMX296_Write8(pObj, IMX296_REG_CTRL0D, 0x00U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  /* HMAX = 1100 */
  ret = IMX296_Write16(pObj, IMX296_REG_HMAX, 1100U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  /* VMAX = 1118 (1088 + 30 vblank) */
  ret = IMX296_Write24(pObj, IMX296_REG_VMAX, 1118U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  /* INCKSEL0~3 for 37.125MHz */
  ret = IMX296_Write8(pObj, IMX296_REG_INCKSEL0, 0x80U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  ret = IMX296_Write8(pObj, IMX296_REG_INCKSEL1, 0x0BU);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  ret = IMX296_Write8(pObj, IMX296_REG_INCKSEL2, 0x80U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  ret = IMX296_Write8(pObj, IMX296_REG_INCKSEL3, 0x08U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  /* GTTABLENUM */
  ret = IMX296_Write8(pObj, IMX296_REG_GTTABLENUM, 0xc5U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  /* CTRL418C for 37.125MHz = 116 (0x74) */
  ret = IMX296_Write8(pObj, IMX296_REG_CTRL418C, 116U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  /* Gain control */
  ret = IMX296_Write8(pObj, IMX296_REG_GAINCTRL, 0x01U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  /* GAINDLY = NONE (0x08). Matches Linux kernel imx296.c.
   * 1FRAME (0x09) would add a phase shift to gain application that confuses
   * the AEC feedback loop.
   */
  ret = IMX296_Write8(pObj, IMX296_REG_GAINDLY, 0x08U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  ret = IMX296_Write16(pObj, IMX296_REG_GAIN, 0U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  /* Black level: manual fixed value 0x3c, AUTO disabled.
   * Matches Linux kernel imx296.c. AUTO=ON would drift in bright scenes.
   */
  ret = IMX296_Write16(pObj, IMX296_REG_BLKLEVEL, 0x003cU);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  ret = IMX296_Write8(pObj, IMX296_REG_BLKLEVELAUTO, IMX296_BLKLEVELAUTO_OFF);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  pObj->IsInitialized = 1U;

#if 0
  /* === TEMP DEBUG: Force long exposure (test if data path works) === */
  {
    IMX296_Write8(pObj, 0x3008, 0x01);   /* register hold ON */
    IMX296_Write8(pObj, 0x308D, 0x04);   /* SHS1 byte 0 = 4 */
    IMX296_Write8(pObj, 0x308E, 0x00);   /* SHS1 byte 1 = 0 */
    IMX296_Write8(pObj, 0x308F, 0x00);   /* SHS1 byte 2 = 0 */
    IMX296_Write8(pObj, 0x3008, 0x00);   /* register hold OFF */
    IMX296_TRACE("[IMX296] *** EXPOSURE FORCED TO MAX (SHS1=4) ***\r\n");
  }
  /* === END TEMP === */
#endif

  return IMX296_OK;
}

/**
  * @brief  Start streaming
  *         Clears CTRL00 standby bit, waits 2ms, then clears XMSTA.
  */
int32_t IMX296_Start(IMX296_Object_t *pObj)
{
  int32_t ret;

  /* Exit standby */
  ret = IMX296_Write8(pObj, IMX296_REG_CTRL00, IMX296_MODE_OPERATING);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  IMX296_Delay(pObj, 50);

  /* Trigger mode off */
  ret = IMX296_Write8(pObj, 0x300BU, 0x00U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  ret = IMX296_Write8(pObj, 0x30AEU, 0x00U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  /* Clear master stop */
  ret = IMX296_Write8(pObj, IMX296_REG_CTRL0A, 0x00U);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  return IMX296_OK;
}

int32_t IMX296_DeInit(IMX296_Object_t *pObj)
{
  if (pObj->IsInitialized == 1U)
  {
    /* Stop streaming → standby */
    IMX296_Write8(pObj, IMX296_REG_CTRL0A, 0x01U); /* XMSTA */
    IMX296_Write8(pObj, IMX296_REG_CTRL00, IMX296_MODE_STANDBY);
    pObj->IsInitialized = 0U;
  }
  return IMX296_OK;
}

/**
  * @brief  Read sensor model info
  *         Returns IMX296_SENSOR_INFO_IMX296LQ (0x4A00) for color
  *                 IMX296_SENSOR_INFO_IMX296LL (0xCA00) for mono
  *         Sensor must be out of standby to read this register.
  */
int32_t IMX296_ReadID(IMX296_Object_t *pObj, uint32_t *Id)
{
  int32_t  ret;
  uint16_t info = 0;

  IMX296_TRACE("[IMX296] ReadID: writing CTRL00=0 (exit standby)\r\n");
  ret = IMX296_Write8(pObj, IMX296_REG_CTRL00, IMX296_MODE_OPERATING);
  if (ret != IMX296_OK)
  {
    printf("[IMX296] ReadID: CTRL00 write FAILED ret=%ld\r\n", ret);
    return IMX296_ERROR;
  }

  IMX296_Delay(pObj, 3);

  IMX296_TRACE("[IMX296] ReadID: reading SENSOR_INFO (0x3148)\r\n");
  ret = IMX296_Read16(pObj, IMX296_REG_SENSOR_INFO, &info);
  IMX296_TRACE("[IMX296] ReadID: SENSOR_INFO ret=%ld val=0x%04X\r\n", ret, info);

  IMX296_Write8(pObj, IMX296_REG_CTRL00, IMX296_MODE_STANDBY);

  if (ret != IMX296_OK)
  {
    printf("[IMX296] ReadID: SENSOR_INFO read FAILED ret=%ld\r\n", ret);
    return IMX296_ERROR;
  }

  *Id = (uint32_t)((info >> 6) & 0x1ffU);
  IMX296_TRACE("[IMX296] ReadID: model=%lu\r\n", *Id);

  return IMX296_OK;
}

int32_t IMX296_GetCapabilities(IMX296_Object_t *pObj, IMX296_Capabilities_t *Capabilities)
{
  if (pObj == NULL) { return IMX296_ERROR; }

  Capabilities->Config_Brightness    = 0;
  Capabilities->Config_Contrast      = 0;
  Capabilities->Config_HueDegree     = 0;
  Capabilities->Config_Gain          = 1;
  Capabilities->Config_Exposure      = 1;
  Capabilities->Config_ExposureMode  = 0;
  Capabilities->Config_LightMode     = 0;
  Capabilities->Config_MirrorFlip    = 1;
  Capabilities->Config_NightMode     = 0;
  Capabilities->Config_Resolution    = 0;
  Capabilities->Config_Saturation    = 0;
  Capabilities->Config_SpecialEffect = 0;
  Capabilities->Config_Zoom          = 0;
  Capabilities->Config_SensorInfo    = 0;
  Capabilities->Config_TestPattern   = 1;

  return IMX296_OK;
}
/**
  * @brief  Set analog gain
  * @param  gain  in mdB (0 .. 48000)
  *         IMX296 register: 0..480 steps of 0.1dB
  *
  * !!! CURRENTLY NEUTRALIZED !!!
  *
  * This function is intentionally stubbed to always return OK without
  * writing anything to the sensor. The real implementation is kept below
  * inside #if 0 for later re-activation.
  *
  * Reason:
  *   When the ISP's AEC algorithm is allowed to actually drive the sensor
  *   gain/exposure, the image exhibits a visible brightness pulsing
  *   ("flicker") that is especially strong when an object approaches the
  *   camera. Multiple attempts to tune this out (luxRef Lum scaling x2.0
  *   through x4.0, antiFlicker=60Hz, sensorDelay adjustments, BLKLEVELAUTO
  *   off, GAINDLY=NONE) did not eliminate the oscillation - it only
  *   changed frequency/strength slightly.
  *
  *   Neutralizing SetGain/SetExposure on the sensor side stops AEC from
  *   actuating the sensor at all; the image then uses the fixed exposure
  *   and gain set in IMX296_Init(), which is stable.
  *
  * Trade-off:
  *   The image does not auto-adapt to lighting changes. Acceptable for
  *   this project (fixed indoor lighting, object detection use case).
  *
  * TODO:
  *   - Investigate the AEC oscillation root cause properly.
  *   - Possible suspects:
  *       * ST AEC convergence parameters not exposed via IQParam
  *       * IMX296 gain-register response curve differs from IMX335
  *       * Interaction with IMX296-specific BLC/PLL behavior
  *   - Re-enable this function after verifying no oscillation in bright
  *     scenes with object-approach test.
  */
int32_t IMX296_SetGain(IMX296_Object_t *pObj, int32_t gain)
{
  (void)pObj;
  (void)gain;
  /* Stubbed to stop AEC from driving the sensor - see comment block above. */
  return IMX296_OK;
}

#if 0  /* Original SetGain - re-enable when AEC oscillation is fixed */
int32_t IMX296_SetGain(IMX296_Object_t *pObj, int32_t gain)
{
  uint16_t reg_val;
  uint8_t  hold = 1;
  int32_t  ret;

  if ((gain < IMX296_GAIN_MIN) || (gain > IMX296_GAIN_MAX))
  {
    return IMX296_ERROR;
  }

  /* mdB → 0.1dB steps */
  reg_val = (uint16_t)(gain / IMX296_GAIN_UNIT_MDB);

  ret = IMX296_Write8(pObj, IMX296_REG_CTRL08, hold);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  ret = IMX296_Write16(pObj, IMX296_REG_GAIN, reg_val);

  hold = 0;
  IMX296_Write8(pObj, IMX296_REG_CTRL08, hold);

  return ret;
}
#endif
/**
  * @brief  Set exposure time
  * @param  exposure  in microseconds
  *
  *  SHS1 = VMAX - lines_of_exposure
  *  lines = exposure_us / (HMAX / 74.25MHz)
  *
  * !!! CURRENTLY NEUTRALIZED !!!
  *
  * Same situation as IMX296_SetGain() above: stubbed to stop AEC from
  * actuating the sensor, which eliminates the brightness-pulsing flicker.
  * The image uses the fixed exposure set in IMX296_Init().
  * See IMX296_SetGain() for the full context and TODO.
  */
int32_t IMX296_SetExposure(IMX296_Object_t *pObj, int32_t exposure)
{
  (void)pObj;
  (void)exposure;
  /* Stubbed - see IMX296_SetGain() comment block for rationale. */
  return IMX296_OK;
}

#if 0  /* Original SetExposure - re-enable when AEC oscillation is fixed */
int32_t IMX296_SetExposure(IMX296_Object_t *pObj, int32_t exposure)
{
  uint32_t vmax   = 0;
  uint32_t lines;
  uint32_t shs1;
  uint8_t  hold   = 1;
  int32_t  ret;

  ret = IMX296_Read24(pObj, IMX296_REG_VMAX, &vmax);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  lines = (uint32_t)((float)exposure / IMX296_1H_PERIOD_USEC);
  if (lines == 0U) { lines = 1U; }

  if (lines > (vmax - IMX296_SHS_MIN))
  {
    lines = vmax - IMX296_SHS_MIN;
  }

  shs1 = vmax - lines;
  if (shs1 < IMX296_SHS_MIN) { shs1 = IMX296_SHS_MIN; }

  ret = IMX296_Write8(pObj, IMX296_REG_CTRL08, hold);
  if (ret != IMX296_OK) { return IMX296_ERROR; }

  ret = IMX296_Write24(pObj, IMX296_REG_SHS1, shs1);

  hold = 0;
  IMX296_Write8(pObj, IMX296_REG_CTRL08, hold);

  return ret;
}
#endif

/**
  * @brief  Configure INCKSEL[0..3] and CTRL418C for the chosen input clock
  *         Must be called after IMX296_Init().
  */
int32_t IMX296_SetFrequency(IMX296_Object_t *pObj, int32_t frequency)
{
  const imx296_clk_params_t *p;
  int32_t ret;

  if ((uint32_t)frequency >= ARRAY_SIZE(imx296_clk_table))
  {
    frequency = IMX296_INCK_37MHZ; /* default */
  }
  p = &imx296_clk_table[frequency];

  ret  = IMX296_Write8(pObj, IMX296_REG_INCKSEL0, p->incksel[0]);
  ret |= IMX296_Write8(pObj, IMX296_REG_INCKSEL1, p->incksel[1]);
  ret |= IMX296_Write8(pObj, IMX296_REG_INCKSEL2, p->incksel[2]);
  ret |= IMX296_Write8(pObj, IMX296_REG_INCKSEL3, p->incksel[3]);
  ret |= IMX296_Write8(pObj, IMX296_REG_CTRL418C,  p->ctrl418c);

  return (ret == IMX296_OK) ? IMX296_OK : IMX296_ERROR;
}

/**
  * @brief  Set framerate by adjusting VMAX
  * @param  framerate  15, 30 or 60
  */
int32_t IMX296_SetFramerate(IMX296_Object_t *pObj, int32_t framerate)
{
  uint32_t i;

  for (i = 0; i < ARRAY_SIZE(imx296_fps_table); i++)
  {
    if (imx296_fps_table[i].fps == framerate)
    {
      return IMX296_Write24(pObj, IMX296_REG_VMAX, imx296_fps_table[i].vmax);
    }
  }
  return IMX296_ERROR;
}

/**
  * @brief  Mirror / flip via CTRL0E register
  *         bit0 = VREVERSE, bit1 = HREVERSE
  */
int32_t IMX296_MirrorFlipConfig(IMX296_Object_t *pObj, uint32_t Config)
{
  uint8_t val = 0;

  switch (Config)
  {
    case IMX296_FLIP:
      val = 0x01U;  /* VREVERSE */
      break;
    case IMX296_MIRROR:
      val = 0x02U;  /* HREVERSE */
      break;
    case IMX296_MIRROR_FLIP:
      val = 0x03U;
      break;
    case IMX296_MIRROR_FLIP_NONE:
    default:
      val = 0x00U;
      break;
  }

  return IMX296_Write8(pObj, IMX296_REG_CTRL0E, val);
}

/**
  * @brief  Test pattern
  * @param  mode  -1: disable
  *               0..9: pattern index (maps to PGCTRL_MODE bits)
  */
int32_t IMX296_SetTestPattern(IMX296_Object_t *pObj, int32_t mode)
{
  int32_t ret = IMX296_OK;

  if (mode >= 0)
  {
    ret |= IMX296_Write16(pObj, IMX296_REG_PGHPOS,   8U);
    ret |= IMX296_Write16(pObj, IMX296_REG_PGVPOS,   8U);
    ret |= IMX296_Write8 (pObj, IMX296_REG_PGHPSTEP, 8U);
    ret |= IMX296_Write8 (pObj, IMX296_REG_PGVPSTEP, 8U);
    ret |= IMX296_Write8 (pObj, IMX296_REG_PGHPNUM,  100U);
    ret |= IMX296_Write8 (pObj, IMX296_REG_PGVPNUM,  100U);
    ret |= IMX296_Write16(pObj, IMX296_REG_PGDATA1,  0x0300U);
    ret |= IMX296_Write16(pObj, IMX296_REG_PGDATA2,  0x0100U);
    ret |= IMX296_Write8 (pObj, IMX296_REG_PGHGSTEP, 0U);
    ret |= IMX296_Write16(pObj, IMX296_REG_BLKLEVEL, 0U);
    ret |= IMX296_Write8 (pObj, IMX296_REG_BLKLEVELAUTO, IMX296_BLKLEVELAUTO_OFF);
    ret |= IMX296_Write8 (pObj, IMX296_REG_PGCTRL,
                          (uint8_t)(IMX296_PGCTRL_REGEN |
                                    IMX296_PGCTRL_CLKEN  |
                                    IMX296_PGCTRL_MODE((uint8_t)mode)));
  }
  else
  {
    /* Disable test pattern, restore normal black level (AUTO off per Linux). */
    ret |= IMX296_Write8 (pObj, IMX296_REG_PGCTRL, IMX296_PGCTRL_CLKEN);
    ret |= IMX296_Write16(pObj, IMX296_REG_BLKLEVEL, 0x003cU);
    ret |= IMX296_Write8 (pObj, IMX296_REG_BLKLEVELAUTO, IMX296_BLKLEVELAUTO_OFF);
  }

  return (ret == IMX296_OK) ? IMX296_OK : IMX296_ERROR;
}
