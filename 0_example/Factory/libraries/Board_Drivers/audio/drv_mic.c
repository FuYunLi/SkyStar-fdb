/*
 * Copyright (c) 2006-2025, RT-Thread
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Date           Author       Notes
 * 2019-07-31     Zero-Free    first implementation
 * 2025-09-11     Copilot      Fixes: I2S2 Master-TX clock + I2S2ext RX, 16B_EXTENDED, start order, IRQs
 */

#include <board.h>
#include "drv_es8388.h"
#include <rtdevice.h>
#include <stm32f4xx_hal_i2s.h>

#define DBG_TAG "drv.mic"
#define DBG_LVL DBG_INFO
#include <rtdbg.h>

#define RX_FIFO_SIZE (1024) /* bytes, ping-pong: 512+512 */

struct mic_device
{
    struct rt_audio_device audio;
    struct rt_audio_configure record_config;
    rt_uint8_t *rx_fifo;
    rt_uint8_t volume;
};

static struct mic_device mic_dev = {0};

/* I2S2: SPI2 master TX generates clock; I2S2ext: slave RX receives data
 * Common pin map (STM32F407, please check your BSP mux):
 *  - I2S2_WS:  PB12
 *  - I2S2_CK:  PB13
 *  - I2S2_SD:  PB15 (or PC3)
 *  - I2S2ext_SD: PC2
 *  - I2S2_MCK: PC6
 */
static I2S_HandleTypeDef I2S2_TxHandle = {0}; /* SPI2 Master-TX */
static I2S_HandleTypeDef I2S2_RxHandle = {0}; /* I2S2ext Slave-RX */

static DMA_HandleTypeDef I2S2_TXDMA_Handle = {0}; /* DMA1 Stream4 Channel0 (SPI2_TX) */
static DMA_HandleTypeDef I2S2_RXDMA_Handle = {0}; /* DMA1 Stream3 Channel3 (I2S2ext_RX) */

/* Continuous zeros to generate clocks */
static uint16_t i2s_clk_zero[512] = {0};

static uint32_t audiofreq_from_sr(uint32_t sr)
{
    switch (sr)
    {
    case 8000:   return I2S_AUDIOFREQ_8K;
    case 11025:  return I2S_AUDIOFREQ_11K;
    case 16000:  return I2S_AUDIOFREQ_16K;
    case 22050:  return I2S_AUDIOFREQ_22K;
    case 32000:  return I2S_AUDIOFREQ_32K;
    case 44100:  return I2S_AUDIOFREQ_44K;
    case 48000:  return I2S_AUDIOFREQ_48K;
    default:     return I2S_AUDIOFREQ_48K;
    }
}

/* Configure PLLI2S and both I2S blocks (SPI2 Master-TX, I2S2ext Slave-RX) */
static void I2S2_ReInit(uint32_t samplerate)
{
    uint32_t freq = audiofreq_from_sr(samplerate);

    /* I2S clock: PLLI2S -> ensure a valid I2S clock tree */
    RCC_PeriphCLKInitTypeDef clk = {0};
    clk.PeriphClockSelection = RCC_PERIPHCLK_I2S;
    clk.PLLI2S.PLLI2SN = 192;
    clk.PLLI2S.PLLI2SR = 2;
    (void)HAL_RCCEx_PeriphCLKConfig(&clk);

    /* Deinit before reconfig */
    HAL_I2S_DeInit(&I2S2_TxHandle);
    HAL_I2S_DeInit(&I2S2_RxHandle);

    /* SPI2 Master TX: Philips, 16B_EXTENDED (16-bit data, 32-bit channel length), MCLK enable */
    I2S2_TxHandle.Instance = SPI2;
    I2S2_TxHandle.Init.Mode = I2S_MODE_MASTER_TX;
    I2S2_TxHandle.Init.Standard = I2S_STANDARD_PHILIPS;
    I2S2_TxHandle.Init.DataFormat = I2S_DATAFORMAT_16B_EXTENDED; /* ensure 64fs BCLK */
    I2S2_TxHandle.Init.MCLKOutput = I2S_MCLKOUTPUT_ENABLE;       /* PC6 */
    I2S2_TxHandle.Init.AudioFreq = freq;
    I2S2_TxHandle.Init.CPOL = I2S_CPOL_LOW;
    I2S2_TxHandle.Init.ClockSource = I2S_CLOCK_PLL;
    I2S2_TxHandle.Init.FullDuplexMode = I2S_FULLDUPLEXMODE_DISABLE;
    (void)HAL_I2S_Init(&I2S2_TxHandle);

    /* I2S2ext Slave RX: Philips, 16B_EXTENDED */
    I2S2_RxHandle.Instance = I2S2ext;
    I2S2_RxHandle.Init.Mode = I2S_MODE_SLAVE_RX;
    I2S2_RxHandle.Init.Standard = I2S_STANDARD_PHILIPS;
    I2S2_RxHandle.Init.DataFormat = I2S_DATAFORMAT_16B_EXTENDED;
    I2S2_RxHandle.Init.MCLKOutput = I2S_MCLKOUTPUT_DISABLE;
    I2S2_RxHandle.Init.AudioFreq = I2S_AUDIOFREQ_DEFAULT; /* ignored in slave */
    I2S2_RxHandle.Init.CPOL = I2S_CPOL_LOW;
    I2S2_RxHandle.Init.ClockSource = I2S_CLOCK_PLL;
    I2S2_RxHandle.Init.FullDuplexMode = I2S_FULLDUPLEXMODE_DISABLE;
    (void)HAL_I2S_Init(&I2S2_RxHandle);

    /* DMA clocks */
    __HAL_RCC_DMA1_CLK_ENABLE();

    /* Configure RX DMA: DMA1 Stream3 Channel3 */
    I2S2_RXDMA_Handle.Instance = DMA1_Stream3;
    I2S2_RXDMA_Handle.Init.Channel = DMA_CHANNEL_3;
    I2S2_RXDMA_Handle.Init.Direction = DMA_PERIPH_TO_MEMORY;
    I2S2_RXDMA_Handle.Init.PeriphInc = DMA_PINC_DISABLE;
    I2S2_RXDMA_Handle.Init.MemInc = DMA_MINC_ENABLE;
    I2S2_RXDMA_Handle.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    I2S2_RXDMA_Handle.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    I2S2_RXDMA_Handle.Init.Mode = DMA_CIRCULAR;
    I2S2_RXDMA_Handle.Init.Priority = DMA_PRIORITY_HIGH;
    I2S2_RXDMA_Handle.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    __HAL_LINKDMA(&I2S2_RxHandle, hdmarx, I2S2_RXDMA_Handle);
    HAL_DMA_DeInit(&I2S2_RXDMA_Handle);
    HAL_DMA_Init(&I2S2_RXDMA_Handle);

    /* Configure TX DMA: DMA1 Stream4 Channel0 (no IRQ needed) */
    I2S2_TXDMA_Handle.Instance = DMA1_Stream4;
    I2S2_TXDMA_Handle.Init.Channel = DMA_CHANNEL_0;
    I2S2_TXDMA_Handle.Init.Direction = DMA_MEMORY_TO_PERIPH;
    I2S2_TXDMA_Handle.Init.PeriphInc = DMA_PINC_DISABLE;
    I2S2_TXDMA_Handle.Init.MemInc = DMA_MINC_ENABLE;
    I2S2_TXDMA_Handle.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    I2S2_TXDMA_Handle.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    I2S2_TXDMA_Handle.Init.Mode = DMA_CIRCULAR;
    I2S2_TXDMA_Handle.Init.Priority = DMA_PRIORITY_LOW;
    I2S2_TXDMA_Handle.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    __HAL_LINKDMA(&I2S2_TxHandle, hdmatx, I2S2_TXDMA_Handle);
    HAL_DMA_DeInit(&I2S2_TXDMA_Handle);
    HAL_DMA_Init(&I2S2_TXDMA_Handle);

    /* NVIC for RX DMA */
    HAL_NVIC_SetPriority(DMA1_Stream3_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(DMA1_Stream3_IRQn);
}

/* RX DMA IRQ */
void DMA1_Stream3_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&I2S2_RXDMA_Handle);
}

/* HAL callbacks for RX half/full complete: push to RT-Thread Audio */
void HAL_I2S_RxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s == &I2S2_RxHandle)
    {
        rt_audio_rx_done(&mic_dev.audio, &mic_dev.rx_fifo[0], RX_FIFO_SIZE / 2);
    }
}
void HAL_I2S_RxCpltCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s == &I2S2_RxHandle)
    {
        rt_audio_rx_done(&mic_dev.audio, &mic_dev.rx_fifo[RX_FIFO_SIZE / 2], RX_FIFO_SIZE / 2);
    }
}

/* ---------- RT-Thread audio ops ---------- */
static rt_err_t mic_getcaps(struct rt_audio_device *audio, struct rt_audio_caps *caps)
{
    rt_err_t result = RT_EOK;
    struct mic_device *dev;
    RT_ASSERT(audio);
    dev = (struct mic_device *)audio->parent.user_data;

    switch (caps->main_type)
    {
    case AUDIO_TYPE_QUERY:
        if (caps->sub_type == AUDIO_TYPE_QUERY)
            caps->udata.mask = AUDIO_TYPE_INPUT | AUDIO_TYPE_MIXER;
        else result = -RT_ERROR;
        break;

    case AUDIO_TYPE_INPUT:
        switch (caps->sub_type)
        {
        case AUDIO_DSP_PARAM:
            caps->udata.config.samplerate = dev->record_config.samplerate;
            caps->udata.config.channels   = dev->record_config.channels;
            caps->udata.config.samplebits = dev->record_config.samplebits;
            break;
        case AUDIO_DSP_SAMPLERATE:
            caps->udata.config.samplerate = dev->record_config.samplerate; break;
        case AUDIO_DSP_CHANNELS:
            caps->udata.config.channels   = dev->record_config.channels; break;
        case AUDIO_DSP_SAMPLEBITS:
            caps->udata.config.samplebits = dev->record_config.samplebits; break;
        default:
            result = -RT_ERROR; break;
        }
        break;

    case AUDIO_TYPE_MIXER:
        switch (caps->sub_type)
        {
        case AUDIO_MIXER_QUERY:  caps->udata.mask = AUDIO_MIXER_VOLUME | AUDIO_MIXER_LINE; break;
        case AUDIO_MIXER_VOLUME: caps->udata.value = dev->volume; break;
        case AUDIO_MIXER_LINE:   break;
        default: result = -RT_ERROR; break;
        }
        break;

    default:
        result = -RT_ERROR; break;
    }
    return result;
}

static rt_err_t mic_configure(struct rt_audio_device *audio, struct rt_audio_caps *caps)
{
    rt_err_t result = RT_EOK;
    struct mic_device *dev;
    RT_ASSERT(audio);
    dev = (struct mic_device *)audio->parent.user_data;

    switch (caps->main_type)
    {
    case AUDIO_TYPE_MIXER:
        if (caps->sub_type == AUDIO_MIXER_VOLUME)
        {
            dev->volume = caps->udata.value;
            LOG_D("set volume %d", dev->volume);
        }
        else result = -RT_ERROR;
        break;

    case AUDIO_TYPE_INPUT:
        switch (caps->sub_type)
        {
        case AUDIO_DSP_PARAM:
        {
            /* Rebuild I2S per sample rate */
            I2S2_ReInit(caps->udata.config.samplerate);

            /* 1) Start master clock first (TX DMA circular zeros) */
            if (HAL_I2S_Transmit_DMA(&I2S2_TxHandle, i2s_clk_zero, (uint16_t)(sizeof(i2s_clk_zero) / 2)) != HAL_OK)
            {
                LOG_E("I2S2 TX DMA start failed");
                return -RT_ERROR;
            }
            /* This TX DMA only outputs clock; disable its IRQs */
            if (I2S2_TxHandle.hdmatx)
                __HAL_DMA_DISABLE_IT(I2S2_TxHandle.hdmatx, DMA_IT_TC | DMA_IT_HT | DMA_IT_TE | DMA_IT_DME | DMA_IT_FE);

            /* 2) small delay to ensure BCLK/LRCK stable, then power up ADC */
            rt_thread_mdelay(2);
            es8388_start(ES_MODE_ADC);

            /* 3) Start RX DMA capture (ping-pong) */
            if (HAL_I2S_Receive_DMA(&I2S2_RxHandle, (uint16_t *)dev->rx_fifo, RX_FIFO_SIZE / 2) != HAL_OK)
            {
                LOG_E("I2S2ext RX DMA start failed");
                return -RT_ERROR;
            }

            /* Save configs */
            dev->record_config.samplerate = caps->udata.config.samplerate;
            dev->record_config.channels   = caps->udata.config.channels;
            dev->record_config.samplebits = caps->udata.config.samplebits;

            LOG_D("set samplerate %d", dev->record_config.samplerate);
            LOG_D("set channels %d",   dev->record_config.channels);
            LOG_D("set samplebits %d", dev->record_config.samplebits);
            break;
        }
        case AUDIO_DSP_SAMPLERATE:
            dev->record_config.samplerate = caps->udata.config.samplerate;
            LOG_D("set samplerate %d", dev->record_config.samplerate);
            break;
        case AUDIO_DSP_CHANNELS:
            dev->record_config.channels = caps->udata.config.channels;
            LOG_D("set channels %d", dev->record_config.channels);
            break;
        case AUDIO_DSP_SAMPLEBITS:
            dev->record_config.samplebits = caps->udata.config.samplebits;
            LOG_D("set samplebits %d", dev->record_config.samplebits);
            break;
        default: break;
        }
        break;

    default: break;
    }
    return result;
}

static rt_err_t mic_init(struct rt_audio_device *audio)
{
    RT_ASSERT(audio);

    /* 初始化 ES8388（若在播放驱动里也初始化，不冲突） */
    es8388_init("i2c1", RT_NULL);

    /* 先以 48k 配一次 I2S，录音前会按需要重配 */
    I2S2_ReInit(48000);

    LOG_I("mic init ok.");
    return RT_EOK;
}

static rt_err_t mic_start(struct rt_audio_device *audio, int stream)
{
    RT_ASSERT(audio);

    if (stream == AUDIO_STREAM_RECORD)
    {
        /* Ensure clocks running */
        if (I2S2_TxHandle.State != HAL_I2S_STATE_BUSY_TX)
        {
            if (HAL_I2S_Transmit_DMA(&I2S2_TxHandle, i2s_clk_zero, (uint16_t)(sizeof(i2s_clk_zero) / 2)) == HAL_OK)
            {
                if (I2S2_TxHandle.hdmatx)
                    __HAL_DMA_DISABLE_IT(I2S2_TxHandle.hdmatx, DMA_IT_TC | DMA_IT_HT | DMA_IT_TE | DMA_IT_DME | DMA_IT_FE);
                rt_thread_mdelay(2);
            }
        }

        /* Power up ADC path fully (含 MICBIAS) */
        es8388_start(ES_MODE_ADC);

        /* Start RX if not already */
        if (I2S2_RxHandle.State != HAL_I2S_STATE_BUSY_RX)
        {
            HAL_I2S_Receive_DMA(&I2S2_RxHandle, (uint16_t *)mic_dev.rx_fifo, RX_FIFO_SIZE / 2);
        }

        LOG_D("mic start.");
    }
    return RT_EOK;
}

static rt_err_t mic_stop(struct rt_audio_device *audio, int stream)
{
    if (stream == AUDIO_STREAM_RECORD)
    {
        HAL_I2S_DMAStop(&I2S2_RxHandle);
        HAL_I2S_DMAStop(&I2S2_TxHandle);
        es8388_stop(ES_MODE_ADC);
        LOG_D("mic stop.");
    }
    return RT_EOK;
}

static struct rt_audio_ops mic_ops =
{
    .getcaps     = mic_getcaps,
    .configure   = mic_configure,
    .init        = mic_init,
    .start       = mic_start,
    .stop        = mic_stop,
    .transmit    = RT_NULL,
    .buffer_info = RT_NULL,
};

int rt_hw_mic_init(void)
{
    if (mic_dev.rx_fifo) return RT_EOK;

    mic_dev.rx_fifo = (rt_uint8_t *)rt_malloc(RX_FIFO_SIZE);
    if (!mic_dev.rx_fifo) return -RT_ENOMEM;
    rt_memset(mic_dev.rx_fifo, 0, RX_FIFO_SIZE);

    mic_dev.record_config.samplerate = 48000;
    mic_dev.record_config.channels   = 2;
    mic_dev.record_config.samplebits = 16;
    mic_dev.volume                   = 55;

    mic_dev.audio.ops = &mic_ops;
    rt_audio_register(&mic_dev.audio, "mic0", RT_DEVICE_FLAG_RDONLY, &mic_dev);

    return RT_EOK;
}
INIT_DEVICE_EXPORT(rt_hw_mic_init);