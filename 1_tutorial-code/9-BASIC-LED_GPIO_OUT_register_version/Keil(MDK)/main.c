
/* 定义一个全局变量，用于在调试时观察
 volatile 关键字告诉编译器，这个变量的值随时可能在程序逻辑之外被改变
 (比如在中断里，或被调试器修改)，因此不要对它进行优化，每次都从内存中读取。  */
static volatile unsigned int lckfb_count = 0;

/* 函数声明：告诉编译器后面会定义这些函数 */
void SystemInit(void);
static void delay_simple(unsigned int cycles);

/**
  * @brief  程序主函数
  * @param  无
  * @retval 无
  */
int main(void)
{
    /* 嵌入式系统的主循环，程序会永远在while(1)里面运行*/
    while (1)
    {
        lckfb_count++; /* 每次循环，让计数器加1*/
        delay_simple(500000); /* 调用一个简单的延时，减慢循环速度*/
    }
}

/**
  * @brief  系统初始化函数
  * @note   此函数在启动代码 startup_stm32f407xx.s 中被调用
  *         我们暂时将其留空，系统将使用默认的内部时钟(HSI)运行
  * @param  无
  * @retval 无
  */
void SystemInit(void)
{
    /* 此处留空 */
}

/**
  * @brief  一个简单的软件延时函数
  * @note   这是一个不精确的阻塞延时，仅用于演示。
  *         它通过执行空操作指令来消耗时间。
  * @param  cycles: 循环次数，值越大延时越长
  * @retval 无
  */
static void delay_simple(unsigned int cycles)
{
    while (cycles--)
    {
        /* __asm("nop") 是一条汇编指令，意思是 "No Operation" (无操作)
         CPU执行它只消耗一个时钟周期，不做任何事。
         volatile 确保编译器不会把这个循环优化掉。*/
        __asm volatile ("nop");
    }
}
