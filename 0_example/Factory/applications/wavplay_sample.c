/**
 * @file drv_wav_player.c
 * @author LCKFB-YZH
 * @brief  WAV Audio Player Function for RT-Thread
 * @date   2025-12-13
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <dfs_file.h>
#include <unistd.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <drv_es8388.h>

#define BUFSZ                1024        /* 适当增大缓冲区可以减少中断/上下文切换频率 */
#define SOUND_DEVICE_NAME    "sound0"    /* Audio 设备名称 */

/* WAV 格式相关结构体定义 */
struct RIFF_HEADER_DEF
{
    char riff_id[4];     // 'R','I','F','F'
    uint32_t riff_size;
    char riff_format[4]; // 'W','A','V','E'
};

struct WAVE_FORMAT_DEF
{
    uint16_t FormatTag;
    uint16_t Channels;
    uint32_t SamplesPerSec;
    uint32_t AvgBytesPerSec;
    uint16_t BlockAlign;
    uint16_t BitsPerSample;
};

struct FMT_BLOCK_DEF
{
    char fmt_id[4];    // 'f','m','t',' '
    uint32_t fmt_size;
    struct WAVE_FORMAT_DEF wav_format;
};

struct DATA_BLOCK_DEF
{
    char data_id[4];     // 'd','a','t','a' 
    uint32_t data_size;
};

struct wav_info
{
    struct RIFF_HEADER_DEF header;
    struct FMT_BLOCK_DEF   fmt_block;
    struct DATA_BLOCK_DEF  data_block;
};

/**
 * @brief 播放指定路径的 WAV 文件
 * 
 * @param filename WAV 文件在文件系统中的绝对路径
 * @param volume   播放音量 (0-100)
 * @return int     0: 成功, <0: 失败错误码
 */
int wav_play(const char *filename, int volume)
{
    int fd = -1;
    int ret = 0;
    uint8_t *buffer = NULL;
    struct wav_info *info = NULL;
    struct rt_audio_caps caps = {0};
    rt_device_t snd_dev = RT_NULL;
    int length;

    /* 参数检查 */
    if (filename == RT_NULL)
    {
        rt_kprintf("[LCKFB-YZH] Error: Filename is NULL\n");
        return -RT_EINVAL;
    }

    /* 设置音量 (如果硬件支持 ES8388) */
    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;
    es8388_volume_set(volume);

    /* 打开文件 */
    fd = open(filename, O_RDONLY);
    if (fd < 0)
    {
        rt_kprintf("[LCKFB-YZH] Error: Open file %s failed!\n", filename);
        ret = -RT_EIO;
        goto __exit;
    }

    /* 申请缓冲区内存 */
    buffer = rt_malloc(BUFSZ);
    if (buffer == RT_NULL)
    {
        rt_kprintf("[LCKFB-YZH] Error: Buffer malloc failed!\n");
        ret = -RT_ENOMEM;
        goto __exit;
    }

    /* 申请文件头解析内存 */
    info = (struct wav_info *) rt_malloc(sizeof(struct wav_info));
    if (info == RT_NULL)
    {
        rt_kprintf("[LCKFB-YZH] Error: Info malloc failed!\n");
        ret = -RT_ENOMEM;
        goto __exit;
    }

    /* 读取并解析 WAV 头部信息 
     * 注意：标准WAV头部解析其实比较复杂，可能包含 'LIST' 等其他块。
     * 这里的代码假设是标准的 RIFF->FMT->DATA 紧凑排列。
     * 生产环境建议增加对非标准头的跳过逻辑。
     */
    if (read(fd, &(info->header), sizeof(struct RIFF_HEADER_DEF)) <= 0)
    {
        ret = -RT_ERROR; goto __exit;
    }
    
    // 简单校验 RIFF 头
    if (info->header.riff_id[0] != 'R' || info->header.riff_id[1] != 'I' || 
        info->header.riff_id[2] != 'F' || info->header.riff_id[3] != 'F')
    {
        rt_kprintf("[LCKFB-YZH] Error: Not a valid RIFF file.\n");
        ret = -RT_ERROR; goto __exit;
    }

    if (read(fd, &(info->fmt_block), sizeof(struct FMT_BLOCK_DEF)) <= 0)
    {
        ret = -RT_ERROR; goto __exit;
    }

    if (read(fd, &(info->data_block), sizeof(struct DATA_BLOCK_DEF)) <= 0)
    {
        ret = -RT_ERROR; goto __exit;
    }

    /* 调试信息打印 (可选，生产环境可注释掉) */
    // rt_kprintf("[LCKFB-YZH] Playing: %s\n", filename);
    // rt_kprintf("  Samplerate: %d\n", info->fmt_block.wav_format.SamplesPerSec);
    // rt_kprintf("  Channels: %d\n", info->fmt_block.wav_format.Channels);

    /* 查找音频设备 */
    snd_dev = rt_device_find(SOUND_DEVICE_NAME);
    if (snd_dev == RT_NULL)
    {
        rt_kprintf("[LCKFB-YZH] Error: Sound device not found!\n");
        ret = -RT_ENOSYS;
        goto __exit;
    }

    /* 以只写方式打开设备 */
    ret = rt_device_open(snd_dev, RT_DEVICE_OFLAG_WRONLY);
    if (ret != RT_EOK)
    {
        rt_kprintf("[LCKFB-YZH] Error: Open sound device failed!\n");
        goto __exit;
    }

    /* 配置音频参数 */
    caps.main_type               = AUDIO_TYPE_OUTPUT;
    caps.sub_type                = AUDIO_DSP_PARAM;
    caps.udata.config.samplerate = info->fmt_block.wav_format.SamplesPerSec;
    caps.udata.config.channels   = info->fmt_block.wav_format.Channels;
    caps.udata.config.samplebits = 16; /* 这里通常 WAV 也是 16bit，如果不是需要做转换 */
    
    rt_device_control(snd_dev, AUDIO_CTL_CONFIGURE, &caps);

    /* 播放循环 */
    while (1)
    {
        length = read(fd, buffer, BUFSZ);

        if (length <= 0)
            break;

        /* 写入音频设备，注意：这里是阻塞写入，直到 buffer 中的数据被消耗完 */
        if (rt_device_write(snd_dev, 0, buffer, length) != length)
        {
            rt_kprintf("[LCKFB-YZH] Warning: Audio write mismatch or error.\n");
            break; 
        }
    }

    /* 播放完成，关闭设备 */
    rt_device_close(snd_dev);

__exit:
    /* 统一资源清理 */
    if (fd >= 0)
        close(fd);

    if (buffer)
        rt_free(buffer);

    if (info)
        rt_free(info);

    return ret;
}

/**
 * @brief 保留 MSH 命令行功能，内部直接调用封装好的函数
 */
static int wavplay_sample(int argc, char **argv)
{
    if (argc != 2)
    {
        rt_kprintf("Usage:\n");
        rt_kprintf("wavplay_sample /sdcard/song.wav\n");
        return -1;
    }
    
    /* 默认音量设置为 70 */
    return wav_play(argv[1], 70);
}
MSH_CMD_EXPORT(wavplay_sample, Play wav file by LCKFB-YZH);