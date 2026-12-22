#include "bsp_adc.h"
#include "stm32f1xx.h"
#include "system_clock.h"

static volatile uint16_t g_adc_dma[2];

static float g_zero_mv = ACS712_ZERO_MV;

void bsp_adc_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    GPIOA->CRL &= ~(0xFFu << 0);        /* PA0 / PA1 清成模拟输入 */

    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    RCC->AHBENR  |= RCC_AHBENR_DMA1EN;

    DMA1_Channel1->CCR = 0;             /* 先关掉再配 */
    DMA1_Channel1->CPAR = (uint32_t)&ADC1->DR;
    DMA1_Channel1->CMAR = (uint32_t)g_adc_dma;
    DMA1_Channel1->CNDTR = 2;
    DMA1_Channel1->CCR = DMA_CCR_MINC          /* 内存地址自增 */
                       | DMA_CCR_MSIZE_0       /* 16 位 */
                       | DMA_CCR_PSIZE_0       /* 16 位 */
                       | DMA_CCR_CIRC          /* 循环模式 */
                       | DMA_CCR_PL_1;         /* 高优先级 */
    DMA1_Channel1->CCR |= DMA_CCR_EN;

    ADC1->CR1 = ADC_CR1_SCAN;
    ADC1->CR2 = ADC_CR2_CONT | ADC_CR2_DMA | ADC_CR2_ADON;

    ADC1->SMPR2 = (0x5u << 0) | (0x5u << 3);

    /* 通道 0, 通道 1 */
    ADC1->SQR1 = 0;                     /* 先设 1 个转换 */
    ADC1->SQR1 = (1u << 20);            /* 2 个转换 */
    ADC1->SQR3 = (0u << 0) | (1u << 5);

    /* 上电校准 */
    ADC1->CR2 |= ADC_CR2_RSTCAL;
    while (0 != (ADC1->CR2 & ADC_CR2_RSTCAL))
    {
    }

    ADC1->CR2 |= ADC_CR2_CAL;
    while (0 != (ADC1->CR2 & ADC_CR2_CAL))
    {
    }

    ADC1->CR2 |= ADC_CR2_ADON;

    delay_ms(5);
}

uint16_t bsp_adc_raw_current(void)
{
    return g_adc_dma[0];
}

uint16_t bsp_adc_raw_volt(void)
{
    return g_adc_dma[1];
}

void bsp_adc_set_zero_mv(float mv)
{
    g_zero_mv = mv;
}

void bsp_adc_calibrate_zero(void)
{
    uint32_t sum = 0;
    uint8_t  i;

    delay_ms(20);

    for (i = 0; i < 32; i++)
    {
        sum += g_adc_dma[0];
        delay_ms(2);
    }

    g_zero_mv = ((float)sum / 32.0f) * ADC_VREF_MV / ADC_FULL_SCALE;
}

float bsp_adc_read_current_a(uint8_t samples)
{
    uint32_t sum = 0;
    uint8_t  i;
    float    mv;

    if (0 == samples)
    {
        samples = 1;
    }

    for (i = 0; i < samples; i++)
    {
        sum += g_adc_dma[0];
    }

    mv = ((float)sum / (float)samples) * ADC_VREF_MV / ADC_FULL_SCALE;

    /* 正为充电 */
    return (mv - g_zero_mv) / ACS712_SENS_MV_A;
}

float bsp_adc_read_bus_volt_v(uint8_t samples)
{
    uint32_t sum = 0;
    uint8_t  i;
    float    mv;

    if (0 == samples)
    {
        samples = 1;
    }

    for (i = 0; i < samples; i++)
    {
        sum += g_adc_dma[1];
    }

    mv = ((float)sum / (float)samples) * ADC_VREF_MV / ADC_FULL_SCALE;

    return mv * VOLT_DIV_RATIO / 1000.0f;
}
