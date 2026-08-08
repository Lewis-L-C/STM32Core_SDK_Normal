#include "delay.h"
#include "misc.h"

volatile uint32_t g_uiSysTick = 0;

void SysTick_Init(void)
{
    // 配置 SysTick 产生 1ms 中断（使用 HCLK，不分频）
    if(SysTick_Config(SystemCoreClock / 1000))
    {
        while(1);  // 配置失败
    }
    // 关闭单次模式，自动重装载
    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;  // 先关闭
    SysTick->LOAD = SystemCoreClock / 1000 - 1;
    SysTick->VAL = 0;
    SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
}

void SysTick_Handler(void)
{
    g_uiSysTick++;
}

void delay_ms(uint16_t nms)
{
    uint32_t tickstart = g_uiSysTick;
    while((g_uiSysTick - tickstart) < nms);
}

void delay_us(uint16_t nus)
{
    uint32_t tickstart = g_uiSysTick;
    // 简单延时，精度不高
    while((g_uiSysTick - tickstart) * 1000 < nus);
}
