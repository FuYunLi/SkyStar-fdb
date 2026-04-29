#include "w25q128.h"

#define W25Q128_CMD_WRITE_ENABLE   0x06U
#define W25Q128_CMD_READ_STATUS1   0x05U
#define W25Q128_CMD_PAGE_PROGRAM   0x02U
#define W25Q128_CMD_READ_DATA      0x03U
#define W25Q128_CMD_SECTOR_ERASE   0x20U
#define W25Q128_CMD_JEDEC_ID       0x9FU
#define W25Q128_CMD_RELEASE_POWER_DOWN 0xABU

#define W25Q128_STATUS1_BUSY       0x01U
#define W25Q128_STATUS1_WEL        0x02U

#define W25Q128_DEFAULT_TIMEOUT_MS  1000U
#define W25Q128_ERASE_TIMEOUT_MS    5000U
#define W25Q128_PROGRAM_TIMEOUT_MS  1000U

static W25Q128_StatusTypeDef w25q128_from_hal(HAL_StatusTypeDef status)
{
    if (status == HAL_OK)
    {
        return W25Q128_OK;
    }

    if (status == HAL_TIMEOUT)
    {
        return W25Q128_TIMEOUT;
    }

    return W25Q128_ERROR;
}

static void w25q128_select(W25Q128_HandleTypeDef *flash)
{
    HAL_GPIO_WritePin(flash->cs_port, flash->cs_pin, GPIO_PIN_RESET);
}

static void w25q128_deselect(W25Q128_HandleTypeDef *flash)
{
    HAL_GPIO_WritePin(flash->cs_port, flash->cs_pin, GPIO_PIN_SET);
}

static W25Q128_StatusTypeDef w25q128_send_command(W25Q128_HandleTypeDef *flash, uint8_t command)
{
    HAL_StatusTypeDef hal_status;

    if (flash == NULL || flash->hspi == NULL)
    {
        return W25Q128_INVALID_ARG;
    }

    w25q128_select(flash);
    hal_status = HAL_SPI_Transmit(flash->hspi, &command, 1U, flash->timeout_ms);
    w25q128_deselect(flash);

    return w25q128_from_hal(hal_status);
}

static W25Q128_StatusTypeDef w25q128_write_enable(W25Q128_HandleTypeDef *flash)
{
    W25Q128_StatusTypeDef status;
    uint8_t status_reg1 = 0U;

    status = w25q128_send_command(flash, W25Q128_CMD_WRITE_ENABLE);
    if (status != W25Q128_OK)
    {
        return status;
    }

    status = W25Q128_ReadStatus(flash, &status_reg1);
    if (status != W25Q128_OK)
    {
        return status;
    }

    return ((status_reg1 & W25Q128_STATUS1_WEL) != 0U) ? W25Q128_OK : W25Q128_ERROR;
}

static W25Q128_StatusTypeDef w25q128_send_address_command(W25Q128_HandleTypeDef *flash,
                                                          uint8_t command,
                                                          uint32_t address)
{
    uint8_t buffer[4];

    buffer[0] = command;
    buffer[1] = (uint8_t)(address >> 16);
    buffer[2] = (uint8_t)(address >> 8);
    buffer[3] = (uint8_t)address;

    return w25q128_from_hal(HAL_SPI_Transmit(flash->hspi, buffer, sizeof(buffer), flash->timeout_ms));
}

static W25Q128_StatusTypeDef w25q128_page_program(W25Q128_HandleTypeDef *flash,
                                                  uint32_t address,
                                                  const uint8_t *data,
                                                  size_t length)
{
    W25Q128_StatusTypeDef status;

    status = W25Q128_WaitReady(flash, flash->timeout_ms);
    if (status != W25Q128_OK)
    {
        return status;
    }

    status = w25q128_write_enable(flash);
    if (status != W25Q128_OK)
    {
        return status;
    }

    w25q128_select(flash);

    status = w25q128_send_address_command(flash, W25Q128_CMD_PAGE_PROGRAM, address);
    if (status == W25Q128_OK)
    {
        status = w25q128_from_hal(HAL_SPI_Transmit(flash->hspi,
                                                   (uint8_t *)data,
                                                   (uint16_t)length,
                                                   flash->timeout_ms));
    }

    w25q128_deselect(flash);

    if (status != W25Q128_OK)
    {
        return status;
    }

    return W25Q128_WaitReady(flash, W25Q128_PROGRAM_TIMEOUT_MS);
}

void W25Q128_Init(W25Q128_HandleTypeDef *flash,
                  SPI_HandleTypeDef *hspi,
                  GPIO_TypeDef *cs_port,
                  uint16_t cs_pin)
{
    if (flash == NULL)
    {
        return;
    }

    flash->hspi = hspi;
    flash->cs_port = cs_port;
    flash->cs_pin = cs_pin;
    flash->timeout_ms = W25Q128_DEFAULT_TIMEOUT_MS;

    if (cs_port != NULL)
    {
        HAL_GPIO_WritePin(cs_port, cs_pin, GPIO_PIN_SET);
    }

    (void)w25q128_send_command(flash, W25Q128_CMD_RELEASE_POWER_DOWN);
    HAL_Delay(1U);
}

W25Q128_StatusTypeDef W25Q128_ReadJedecId(W25Q128_HandleTypeDef *flash, uint32_t *jedec_id)
{
    uint8_t command = W25Q128_CMD_JEDEC_ID;
    uint8_t id[3] = {0U, 0U, 0U};
    HAL_StatusTypeDef hal_status;

    if (flash == NULL || flash->hspi == NULL || jedec_id == NULL)
    {
        return W25Q128_INVALID_ARG;
    }

    w25q128_select(flash);
    hal_status = HAL_SPI_Transmit(flash->hspi, &command, 1U, flash->timeout_ms);
    if (hal_status == HAL_OK)
    {
        hal_status = HAL_SPI_Receive(flash->hspi, id, sizeof(id), flash->timeout_ms);
    }
    w25q128_deselect(flash);

    if (hal_status != HAL_OK)
    {
        return w25q128_from_hal(hal_status);
    }

    *jedec_id = ((uint32_t)id[0] << 16) | ((uint32_t)id[1] << 8) | id[2];
    return W25Q128_OK;
}

W25Q128_StatusTypeDef W25Q128_ReadStatus(W25Q128_HandleTypeDef *flash, uint8_t *status_reg1)
{
    uint8_t command = W25Q128_CMD_READ_STATUS1;
    HAL_StatusTypeDef hal_status;

    if (flash == NULL || flash->hspi == NULL || status_reg1 == NULL)
    {
        return W25Q128_INVALID_ARG;
    }

    w25q128_select(flash);
    hal_status = HAL_SPI_Transmit(flash->hspi, &command, 1U, flash->timeout_ms);
    if (hal_status == HAL_OK)
    {
        hal_status = HAL_SPI_Receive(flash->hspi, status_reg1, 1U, flash->timeout_ms);
    }
    w25q128_deselect(flash);

    return w25q128_from_hal(hal_status);
}

W25Q128_StatusTypeDef W25Q128_WaitReady(W25Q128_HandleTypeDef *flash, uint32_t timeout_ms)
{
    uint32_t start_tick;
    uint8_t status_reg1;
    W25Q128_StatusTypeDef status;

    if (flash == NULL || flash->hspi == NULL)
    {
        return W25Q128_INVALID_ARG;
    }

    start_tick = HAL_GetTick();
    do
    {
        status = W25Q128_ReadStatus(flash, &status_reg1);
        if (status != W25Q128_OK)
        {
            return status;
        }

        if ((status_reg1 & W25Q128_STATUS1_BUSY) == 0U)
        {
            return W25Q128_OK;
        }
    } while ((HAL_GetTick() - start_tick) < timeout_ms);

    return W25Q128_TIMEOUT;
}

W25Q128_StatusTypeDef W25Q128_EraseSector(W25Q128_HandleTypeDef *flash, uint32_t address)
{
    W25Q128_StatusTypeDef status;
    uint32_t sector_address;

    if (flash == NULL || flash->hspi == NULL || address >= W25Q128_FLASH_SIZE)
    {
        return W25Q128_INVALID_ARG;
    }

    sector_address = address & ~(W25Q128_SECTOR_SIZE - 1U);

    status = W25Q128_WaitReady(flash, flash->timeout_ms);
    if (status != W25Q128_OK)
    {
        return status;
    }

    status = w25q128_write_enable(flash);
    if (status != W25Q128_OK)
    {
        return status;
    }

    w25q128_select(flash);
    status = w25q128_send_address_command(flash, W25Q128_CMD_SECTOR_ERASE, sector_address);
    w25q128_deselect(flash);
    if (status != W25Q128_OK)
    {
        return status;
    }

    return W25Q128_WaitReady(flash, W25Q128_ERASE_TIMEOUT_MS);
}

W25Q128_StatusTypeDef W25Q128_Read(W25Q128_HandleTypeDef *flash,
                                   uint32_t address,
                                   uint8_t *data,
                                   size_t length)
{
    W25Q128_StatusTypeDef status;

    if (flash == NULL || flash->hspi == NULL || (data == NULL && length > 0U))
    {
        return W25Q128_INVALID_ARG;
    }

    if (length == 0U)
    {
        return W25Q128_OK;
    }

    if (address >= W25Q128_FLASH_SIZE || length > (size_t)(W25Q128_FLASH_SIZE - address))
    {
        return W25Q128_INVALID_ARG;
    }

    status = W25Q128_WaitReady(flash, flash->timeout_ms);
    if (status != W25Q128_OK)
    {
        return status;
    }

    w25q128_select(flash);
    status = w25q128_send_address_command(flash, W25Q128_CMD_READ_DATA, address);
    while (status == W25Q128_OK && length > 0U)
    {
        uint16_t chunk = (length > 0xFFFFU) ? 0xFFFFU : (uint16_t)length;
        status = w25q128_from_hal(HAL_SPI_Receive(flash->hspi, data, chunk, flash->timeout_ms));
        data += chunk;
        length -= chunk;
    }
    w25q128_deselect(flash);

    return status;
}

W25Q128_StatusTypeDef W25Q128_Write(W25Q128_HandleTypeDef *flash,
                                    uint32_t address,
                                    const uint8_t *data,
                                    size_t length)
{
    if (flash == NULL || flash->hspi == NULL || (data == NULL && length > 0U))
    {
        return W25Q128_INVALID_ARG;
    }

    if (length == 0U)
    {
        return W25Q128_OK;
    }

    if (address >= W25Q128_FLASH_SIZE || length > (size_t)(W25Q128_FLASH_SIZE - address))
    {
        return W25Q128_INVALID_ARG;
    }

    while (length > 0U)
    {
        size_t page_remaining = W25Q128_PAGE_SIZE - (address % W25Q128_PAGE_SIZE);
        size_t chunk = (length < page_remaining) ? length : page_remaining;
        W25Q128_StatusTypeDef status = w25q128_page_program(flash, address, data, chunk);

        if (status != W25Q128_OK)
        {
            return status;
        }

        address += (uint32_t)chunk;
        data += chunk;
        length -= chunk;
    }

    return W25Q128_OK;
}

const char *W25Q128_StatusString(W25Q128_StatusTypeDef status)
{
    switch (status)
    {
    case W25Q128_OK:
        return "OK";
    case W25Q128_ERROR:
        return "ERROR";
    case W25Q128_TIMEOUT:
        return "TIMEOUT";
    case W25Q128_INVALID_ARG:
        return "INVALID_ARG";
    default:
        return "UNKNOWN";
    }
}
