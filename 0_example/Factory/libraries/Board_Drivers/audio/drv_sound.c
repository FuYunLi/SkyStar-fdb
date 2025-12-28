/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Date           Author       Notes
 * 2019-07-31     Zero-Free    first implementation
 * 2025-12-12     lckfb-yzh      Align I2S2 to 16B_EXTENDED, disable full duplex, minor cleanups
 */

#include <board.h>

#include "drv_sound.h"
#include "drv_es8388.h"
#include <rtdevice.h>

#define DBG_TAG              "drv.sound"
#define DBG_LVL              DBG_LOG
#include <rtdbg.h>

#define TX_FIFO_SIZE         (2048)

struct sound_device
{
    struct rt_audio_device audio;
    struct rt_audio_configure replay_config;
    rt_uint8_t *tx_fifo;
    rt_uint8_t volume;
};

static struct sound_device snd_dev = {0};
static I2S_HandleTypeDef I2S2_Handler = {0};
static DMA_HandleTypeDef I2S2_TXDMA_Handler = {0};
I2S_HandleTypeDef hi2s2;


/**
* @brief I2S MSP Initialization
* This function configures the hardware resources used in this example
* @param hi2s: I2S handle pointer
* @retval None
*/
void HAL_I2S_MspInit(I2S_HandleTypeDef* hi2s)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};
  if(hi2s->Instance==SPI2)
  {
  /* USER CODE BEGIN SPI2_MspInit 0 */

  /* USER CODE END SPI2_MspInit 0 */

  /** Initializes the peripherals clock
  */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_I2S;
    PeriphClkInitStruct.PLLI2S.PLLI2SN = 50;
    PeriphClkInitStruct.PLLI2S.PLLI2SR = 2;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
      // Error_Handler();
    }

    /* Peripheral clock enable */
    __HAL_RCC_SPI2_CLK_ENABLE();

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    /**I2S2 GPIO Configuration
    PC2     ------> I2S2_ext_SD
    PC3     ------> I2S2_SD
    PB10     ------> I2S2_CK
    PC6     ------> I2S2_MCK
    PB9     ------> I2S2_WS
    */
    GPIO_InitStruct.Pin = GPIO_PIN_2;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF6_I2S2ext;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_3|GPIO_PIN_6;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI2;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_10|GPIO_PIN_9;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI2;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN SPI2_MspInit 1 */

  /* USER CODE END SPI2_MspInit 1 */
  }

}

/**
* @brief I2S MSP De-Initialization
* This function freeze the hardware resources used in this example
* @param hi2s: I2S handle pointer
* @retval None
*/
void HAL_I2S_MspDeInit(I2S_HandleTypeDef* hi2s)
{
  if(hi2s->Instance==SPI2)
  {
  /* USER CODE BEGIN SPI2_MspDeInit 0 */

  /* USER CODE END SPI2_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_SPI2_CLK_DISABLE();

    /**I2S2 GPIO Configuration
    PC2     ------> I2S2_ext_SD
    PC3     ------> I2S2_SD
    PB10     ------> I2S2_CK
    PC6     ------> I2S2_MCK
    PB9     ------> I2S2_WS
    */
    HAL_GPIO_DeInit(GPIOC, GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_6);

    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_10|GPIO_PIN_9);

  /* USER CODE BEGIN SPI2_MspDeInit 1 */

  /* USER CODE END SPI2_MspDeInit 1 */
  }

}

void I2S2_Init(void)
{
    // SPI_HandleTypeDef hspi_temp;
    //
    // hspi_temp.Instance = SPI2;
    //
    // /* 2. 调用 HAL DeInit
    //  * 这会执行：
    //  * - 关闭 SPI2 时钟
    //  * - 将 SPI2 寄存器恢复默认值
    //  * - 调用 HAL_SPI_MspDeInit (如果未定义则不做引脚复位，但这不重要，因为后面会被 I2S 覆盖)
    //  */
    // if (HAL_SPI_GetState(&hspi_temp) != HAL_SPI_STATE_RESET)
    // {
    //     HAL_SPI_DeInit(&hspi_temp);
    //     LOG_W("SPI2 Hardware De-Initialized (Forcefully).");
    // }

    /* I2S clock tree */
    RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_I2S;
    PeriphClkInitStruct.PLLI2S.PLLI2SN = 192;
    PeriphClkInitStruct.PLLI2S.PLLI2SR = 2;
    (void)HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct);

    HAL_I2S_DeInit(&I2S2_Handler);

    hi2s2.Instance = SPI2;
    hi2s2.Init.Mode = I2S_MODE_MASTER_TX;
    hi2s2.Init.Standard = I2S_STANDARD_PHILIPS;
    hi2s2.Init.DataFormat = I2S_DATAFORMAT_16B;
    hi2s2.Init.MCLKOutput = I2S_MCLKOUTPUT_ENABLE;
    hi2s2.Init.AudioFreq = I2S_AUDIOFREQ_8K;
    hi2s2.Init.CPOL = I2S_CPOL_LOW;
    hi2s2.Init.ClockSource = I2S_CLOCK_PLL;
    hi2s2.Init.FullDuplexMode = I2S_FULLDUPLEXMODE_ENABLE;
    if (HAL_I2S_Init(&hi2s2) != HAL_OK)
    {
        // Error_Handler();
    }

    I2S2_Handler.Instance = SPI2;
    I2S2_Handler.Init.Mode = I2S_MODE_MASTER_TX;
    I2S2_Handler.Init.Standard = I2S_STANDARD_PHILIPS;
    I2S2_Handler.Init.DataFormat = I2S_DATAFORMAT_16B_EXTENDED; /* align with mic side, 64fs */
    I2S2_Handler.Init.MCLKOutput = I2S_MCLKOUTPUT_ENABLE;
    I2S2_Handler.Init.AudioFreq = I2S_AUDIOFREQ_44K;
    I2S2_Handler.Init.CPOL = I2S_CPOL_LOW;
    I2S2_Handler.Init.ClockSource = I2S_CLOCK_PLL;
    I2S2_Handler.Init.FullDuplexMode = I2S_FULLDUPLEXMODE_DISABLE; /* avoid reconfiguring I2S2ext unintentionally */
    (void)HAL_I2S_Init(&I2S2_Handler);

    /* Configure DMA used for I2S2 TX */
    __HAL_RCC_DMA1_CLK_ENABLE();
    I2S2_TXDMA_Handler.Instance = DMA1_Stream4;
    I2S2_TXDMA_Handler.Init.Channel = DMA_CHANNEL_0;
    I2S2_TXDMA_Handler.Init.Direction = DMA_MEMORY_TO_PERIPH;
    I2S2_TXDMA_Handler.Init.PeriphInc = DMA_PINC_DISABLE;
    I2S2_TXDMA_Handler.Init.MemInc = DMA_MINC_ENABLE;
    I2S2_TXDMA_Handler.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    I2S2_TXDMA_Handler.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    I2S2_TXDMA_Handler.Init.Mode = DMA_CIRCULAR;
    I2S2_TXDMA_Handler.Init.Priority = DMA_PRIORITY_HIGH;
    I2S2_TXDMA_Handler.Init.FIFOMode = DMA_FIFOMODE_DISABLE;

    __HAL_LINKDMA(&I2S2_Handler, hdmatx, I2S2_TXDMA_Handler);
    HAL_DMA_DeInit(&I2S2_TXDMA_Handler);
    HAL_DMA_Init(&I2S2_TXDMA_Handler);

    __HAL_DMA_DISABLE(&I2S2_TXDMA_Handler);
    __HAL_DMA_ENABLE_IT(&I2S2_TXDMA_Handler, DMA_IT_TC);
    __HAL_DMA_CLEAR_FLAG(&I2S2_TXDMA_Handler, DMA_FLAG_TCIF0_4);

    HAL_NVIC_SetPriority(DMA1_Stream4_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(DMA1_Stream4_IRQn);
}

void DMA1_Stream4_IRQHandler(void)
{
    rt_audio_tx_complete(&snd_dev.audio);
    HAL_DMA_IRQHandler(&I2S2_TXDMA_Handler);
}

static void I2S_Frequency_Set(uint32_t samplerate)
{
    /* Optional: Implement if you really need runtime rate switch.
       Current implementation keeps 44.1k to stay aligned with mic side defaults. */
    (void)samplerate;
}

/**
 * RT-Thread Audio Device Driver Interface
 */
static rt_err_t sound_getcaps(struct rt_audio_device *audio, struct rt_audio_caps *caps)
{
    rt_err_t result = RT_EOK;
    struct sound_device *dev;

    RT_ASSERT(audio != RT_NULL);
    dev = (struct sound_device *)audio->parent.user_data;

    switch (caps->main_type)
    {
    case AUDIO_TYPE_QUERY:
        if (caps->sub_type == AUDIO_TYPE_QUERY)
            caps->udata.mask = AUDIO_TYPE_OUTPUT | AUDIO_TYPE_MIXER;
        else result = -RT_ERROR;
        break;

    case AUDIO_TYPE_OUTPUT:
        switch (caps->sub_type)
        {
        case AUDIO_DSP_PARAM:
            caps->udata.config.samplerate = dev->replay_config.samplerate;
            caps->udata.config.channels   = dev->replay_config.channels;
            caps->udata.config.samplebits = dev->replay_config.samplebits;
            break;
        case AUDIO_DSP_SAMPLERATE:
            caps->udata.config.samplerate = dev->replay_config.samplerate; break;
        case AUDIO_DSP_CHANNELS:
            caps->udata.config.channels   = dev->replay_config.channels; break;
        case AUDIO_DSP_SAMPLEBITS:
            caps->udata.config.samplebits = dev->replay_config.samplebits; break;
        default:
            result = -RT_ERROR; break;
        }
        break;

    case AUDIO_TYPE_MIXER:
        switch (caps->sub_type)
        {
        case AUDIO_MIXER_QUERY:  caps->udata.mask = AUDIO_MIXER_VOLUME; break;
        case AUDIO_MIXER_VOLUME: caps->udata.value = es8388_volume_get(); break;
        default: result = -RT_ERROR; break;
        }
        break;

    default:
        result = -RT_ERROR; break;
    }

    return result;
}

static rt_err_t sound_configure(struct rt_audio_device *audio, struct rt_audio_caps *caps)
{
    rt_err_t result = RT_EOK;
    struct sound_device *dev;

    RT_ASSERT(audio != RT_NULL);
    dev = (struct sound_device *)audio->parent.user_data;

    switch (caps->main_type)
    {
    case AUDIO_TYPE_MIXER:
        if (caps->sub_type == AUDIO_MIXER_VOLUME)
        {
            rt_uint8_t volume = caps->udata.value;
            es8388_volume_set(volume);
            dev->volume = volume;
            LOG_D("set volume %d", volume);
        }
        else result = -RT_ERROR;
        break;

    case AUDIO_TYPE_OUTPUT:
        switch (caps->sub_type)
        {
        case AUDIO_DSP_PARAM:
            I2S_Frequency_Set(caps->udata.config.samplerate);
            /* save configs */
            dev->replay_config.samplerate = caps->udata.config.samplerate;
            dev->replay_config.channels   = caps->udata.config.channels;
            dev->replay_config.samplebits = caps->udata.config.samplebits;
            LOG_D("set samplerate %d", dev->replay_config.samplerate);
            LOG_D("set channels %d",   dev->replay_config.channels);
            LOG_D("set samplebits %d", dev->replay_config.samplebits);
            break;

        case AUDIO_DSP_SAMPLERATE:
            I2S_Frequency_Set(caps->udata.config.samplerate);
            dev->replay_config.samplerate = caps->udata.config.samplerate;
            LOG_D("set samplerate %d", dev->replay_config.samplerate);
            break;

        case AUDIO_DSP_CHANNELS:
            dev->replay_config.channels = caps->udata.config.channels;
            LOG_D("set channels %d", dev->replay_config.channels);
            break;

        case AUDIO_DSP_SAMPLEBITS:
            dev->replay_config.samplebits = caps->udata.config.samplebits;
            LOG_D("set samplebits %d", dev->replay_config.samplebits);
            break;

        default:
            result = -RT_ERROR; break;
        }
        break;

    default:
        break;
    }

    return result;
}

static rt_err_t sound_init(struct rt_audio_device *audio)
{
    RT_ASSERT(audio != RT_NULL);

    es8388_init("i2c1", RT_NULL);
    I2S2_Init();
    LOG_I("sound init ok.");

    /* set default params */
    I2S_Frequency_Set(snd_dev.replay_config.samplerate);

    return RT_EOK;
}

static rt_err_t sound_start(struct rt_audio_device *audio, int stream)
{
    struct sound_device *dev;

    RT_ASSERT(audio != RT_NULL);
    dev = (struct sound_device *)audio->parent.user_data;

    if (stream == AUDIO_STREAM_REPLAY)
    {
        LOG_D("sound start.");
        es8388_start(ES_MODE_DAC);
        HAL_I2S_Transmit_DMA(&I2S2_Handler, (uint16_t*)dev->tx_fifo, TX_FIFO_SIZE / 2);
    }

    return RT_EOK;
}

static rt_err_t sound_stop(struct rt_audio_device *audio, int stream)
{
    RT_ASSERT(audio != RT_NULL);

    if (stream == AUDIO_STREAM_REPLAY)
    {
        HAL_I2S_DMAStop(&I2S2_Handler);
        es8388_stop(ES_MODE_DAC);
        LOG_D("sound stop.");
    }

    return RT_EOK;
}

static void sound_buffer_info(struct rt_audio_device *audio, struct rt_audio_buf_info *info)
{
    struct sound_device *dev;

    RT_ASSERT(audio != RT_NULL);
    dev = (struct sound_device *)audio->parent.user_data;

    info->buffer      = dev->tx_fifo;
    info->total_size  = TX_FIFO_SIZE;
    info->block_size  = TX_FIFO_SIZE / 2;
    info->block_count = 2;
}

static struct rt_audio_ops snd_ops =
{
    .getcaps     = sound_getcaps,
    .configure   = sound_configure,
    .init        = sound_init,
    .start       = sound_start,
    .stop        = sound_stop,
    .transmit    = RT_NULL,
    .buffer_info = sound_buffer_info,
};

int rt_hw_sound_init(void)
{
    rt_uint8_t *tx_fifo;

    if (snd_dev.tx_fifo)
        return RT_EOK;

    tx_fifo = rt_malloc(TX_FIFO_SIZE);
    if (tx_fifo == RT_NULL)
        return -RT_ENOMEM;
    rt_memset(tx_fifo, 0, TX_FIFO_SIZE);
    snd_dev.tx_fifo = tx_fifo;

    /* init default configuration */
    snd_dev.replay_config.samplerate = 44100;
    snd_dev.replay_config.channels   = 2;
    snd_dev.replay_config.samplebits = 16;
    snd_dev.volume                   = 55;

    /* register sound device */
    snd_dev.audio.ops = &snd_ops;
    rt_audio_register(&snd_dev.audio, "sound0", RT_DEVICE_FLAG_WRONLY, &snd_dev);

    return RT_EOK;
}
INIT_DEVICE_EXPORT(rt_hw_sound_init);