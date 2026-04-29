#ifndef __W25Q128_H__
#define __W25Q128_H__

#include "stm32f4xx_hal.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define W25Q128_PAGE_SIZE       256U
#define W25Q128_SECTOR_SIZE     4096U
#define W25Q128_FLASH_SIZE      (16U * 1024U * 1024U)
#define W25Q128_JEDEC_ID_WINBOND 0xEF4018UL

typedef enum
{
    W25Q128_OK = 0,
    W25Q128_ERROR = -1,
    W25Q128_TIMEOUT = -2,
    W25Q128_INVALID_ARG = -3
} W25Q128_StatusTypeDef;

typedef struct
{
    SPI_HandleTypeDef *hspi;
    GPIO_TypeDef *cs_port;
    uint16_t cs_pin;
    uint32_t timeout_ms;
} W25Q128_HandleTypeDef;

void W25Q128_Init(W25Q128_HandleTypeDef *flash,
                  SPI_HandleTypeDef *hspi,
                  GPIO_TypeDef *cs_port,
                  uint16_t cs_pin);
W25Q128_StatusTypeDef W25Q128_ReadJedecId(W25Q128_HandleTypeDef *flash, uint32_t *jedec_id);
W25Q128_StatusTypeDef W25Q128_ReadStatus(W25Q128_HandleTypeDef *flash, uint8_t *status_reg1);
W25Q128_StatusTypeDef W25Q128_WaitReady(W25Q128_HandleTypeDef *flash, uint32_t timeout_ms);
W25Q128_StatusTypeDef W25Q128_EraseSector(W25Q128_HandleTypeDef *flash, uint32_t address);
W25Q128_StatusTypeDef W25Q128_Read(W25Q128_HandleTypeDef *flash,
                                   uint32_t address,
                                   uint8_t *data,
                                   size_t length);
W25Q128_StatusTypeDef W25Q128_Write(W25Q128_HandleTypeDef *flash,
                                    uint32_t address,
                                    const uint8_t *data,
                                    size_t length);
const char *W25Q128_StatusString(W25Q128_StatusTypeDef status);

#ifdef __cplusplus
}
#endif

#endif /* __W25Q128_H__ */
