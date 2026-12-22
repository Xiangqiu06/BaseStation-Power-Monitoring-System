#include "soc.h"
#include "app_cfg.h"

#include <stddef.h>

static float    g_soc        = 100.0f;
static float    g_charged_ah  = 0.0f;    /* 累计充电 Ah */
static float    g_discharged_ah = 0.0f;  /* 累计放电 Ah */

static const float g_ocv_v[11] =
{
    3.000f, 3.150f, 3.220f, 3.260f, 3.290f,
    3.310f, 3.320f, 3.330f, 3.350f, 3.400f, 3.450f
};

static const float g_ocv_soc[11] =
{
    0.0f,  5.0f,  10.0f, 20.0f, 35.0f,
    50.0f, 60.0f, 70.0f, 85.0f, 95.0f, 100.0f
};

void soc_init(float init_soc)
{
    if (init_soc < 0.0f)
    {
        init_soc = 0.0f;
    }
    if (init_soc > 100.0f)
    {
        init_soc = 100.0f;
    }

    g_soc = init_soc;
}

void soc_integrate(float curr_a, float dt_s)
{
    float delta_ah;

    if (dt_s <= 0.0f)
    {
        return;
    }

    /* 正充电 负放电 */
    delta_ah = curr_a * dt_s / 3600.0f;

    if (delta_ah > 0.0f)
    {
        g_charged_ah += delta_ah;
    }
    else
    {
        g_discharged_ah += -delta_ah;
    }

    {
        float eff = (delta_ah > 0.0f) ? 0.98f : 1.0f;

        g_soc += (delta_ah * eff / BAT_CAPACITY_AH) * 100.0f;
    }

    if (g_soc > 100.0f)
    {
        g_soc = 100.0f;
    }
    if (g_soc < 0.0f)
    {
        g_soc = 0.0f;
    }
}

void soc_ocv_correct(float pack_volt)
{
    float cell_v;
    float ocv_soc = 0.0f;
    float diff;

    cell_v = pack_volt / (float)BAT_CELL_SERIES;

    if (cell_v <= g_ocv_v[0])
    {
        ocv_soc = 0.0f;
    }
    else if (cell_v >= g_ocv_v[10])
    {
        ocv_soc = 100.0f;
    }
    else
    {
        for (uint8_t i = 0; i < 10; i++)
        {
            if (cell_v >= g_ocv_v[i] && cell_v < g_ocv_v[i + 1])
            {
                float ratio = (cell_v - g_ocv_v[i]) / (g_ocv_v[i + 1] - g_ocv_v[i]);

                ocv_soc = g_ocv_soc[i] + ratio * (g_ocv_soc[i + 1] - g_ocv_soc[i]);
                break;
            }
        }
    }

    diff = ocv_soc - g_soc;

    /* 校准 5%, 差值 <2% 跳过 */
    if (diff > 2.0f || diff < -2.0f)
    {
        g_soc += diff * 0.05f;

        if (g_soc > 100.0f)
        {
            g_soc = 100.0f;
        }
        if (g_soc < 0.0f)
        {
            g_soc = 0.0f;
        }
    }
}

float soc_get(void)
{
    return g_soc;
}

uint16_t soc_get_10(void)
{
    return (uint16_t)(g_soc * 10.0f + 0.5f);
}

uint16_t soh_get_10(void)
{
    float cycles;
    float soh;

    cycles = (g_charged_ah + g_discharged_ah) / (2.0f * BAT_CAPACITY_AH);

    if (cycles < 1.0f)
    {
        cycles = 1.0f;
    }

    /* 线性估算 SOH */
    soh = 100.0f - (cycles / 3000.0f) * 20.0f;

    if (soh < 80.0f)
    {
        soh = 80.0f;
    }

    return (uint16_t)(soh * 10.0f + 0.5f);
}
