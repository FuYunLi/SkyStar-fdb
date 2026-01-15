/* 定义一个全局变量，用于在调试时观察
 volatile 关键字告诉编译器，这个变量的值随时可能在程序逻辑之外被改变
 (比如在中断里，或被调试器修改)，因此不要对它进行优化，每次都从内存中读取。  */
static volatile unsigned int lckfb_count = 0;

/* 函数声明：告诉编译器后面会定义这些函数 */
void SystemInit(void);
static void delay_simple(unsigned int cycles);

// 基地址定义 (参考芯片手册 Memory Map)
#define PERIPH_BASE           ((unsigned int)0x40000000)
#define AHB1PERIPH_BASE       (PERIPH_BASE + 0x00020000)

// RCC 时钟控制相关
#define RCC_BASE              (AHB1PERIPH_BASE + 0x3800)
#define RCC_AHB1ENR           *(volatile unsigned int *)(RCC_BASE + 0x30)

// GPIOB 相关
#define GPIOB_BASE            (AHB1PERIPH_BASE + 0x0400)
#define GPIOB_MODER           *(volatile unsigned int *)(GPIOB_BASE + 0x00)
#define GPIOB_ODR             *(volatile unsigned int *)(GPIOB_BASE + 0x14)

#define GPIOB_BSRR            *(volatile unsigned int *)(GPIOB_BASE + 0x18)
	
/**
  * @brief  程序主函数
  * @param  无
  * @retval 无
  */
int main(void) {
    
    // STEP 1: 开启 GPIOB 时钟 (安全版本)
    // 只操作 Bit 1，不影响其他外设时钟
    RCC_AHB1ENR |= (1 << 1);

    // STEP 2: 配置 PB2 为输出模式 (通用推挽输出 01)
    // 先把 PB2 对应的两个位 (Bit 5, Bit 4) 清零
    GPIOB_MODER &= ~(3 << (2 * 2)); 
    // 再把 Bit 4 置为 1
    GPIOB_MODER |= (1 << (2 * 2));

    while (1) {
        /*
         * 使用 BSRR 点亮 LED
         * 向 BSRR 的低 16 位中的第 2 位写 1 -> PB2 输出高
         * 注意：这里直接赋值，不需要 |=，因为写 0 的位不起作用
         */
        GPIOB_BSRR = (1 << 2); 
        delay_simple(500000);

        /*
         * 使用 BSRR 熄灭 LED
         * 向 BSRR 的高 16 位中的第 2 位 (即 Bit 18) 写 1 -> PB2 输出低
         * 16 + 2 = 18
         */
        GPIOB_BSRR = (1 << (16 + 2));
        delay_simple(500000);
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
