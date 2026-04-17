/**
  ******************************************************************************
  * @file    imx296_reg.c
  * @brief   IMX296 register read/write primitives
  ******************************************************************************
  */

#include "imx296_reg.h"

int32_t imx296_read_reg(imx296_ctx_t *ctx, uint16_t reg, uint8_t *pdata, uint16_t length)
{
  return ctx->ReadReg(ctx->handle, reg, pdata, length);
}

int32_t imx296_write_reg(imx296_ctx_t *ctx, uint16_t reg, uint8_t *data, uint16_t length)
{
  return ctx->WriteReg(ctx->handle, reg, data, length);
}
