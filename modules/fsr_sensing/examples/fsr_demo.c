/**
 * @file  fsr_demo.c
 * @brief Reads 5 SYNTHETIC fingertip-force voltages through the real HAL code.
 *
 * Thumb/Index/Middle/Ring come from the ADS1115 (A0-A3), Pinky from the
 * on-chip ADC. The "contact" column is a comparison made in this demo with the
 * default threshold; the grip-force module itself is not written yet.
 * Exit code 0 = every step behaved as expected.
 */
#include <stdio.h>
#include "config/system_config.h"
#include "mock/mock_ads1115.h"
#include "mock/mock_adc_direct.h"

#define EXPECT(expr, want) do { int got_ = (int)(expr); \
    printf("%-52s -> %d %s\n", #expr, got_, got_ == (int)(want) ? "(expected)" : "(UNEXPECTED)"); \
    if (got_ != (int)(want)) return 1; } while (0)

static const char *const FINGER[FINGER_COUNT] = { "Thumb", "Index", "Middle", "Ring", "Pinky" };

int main(void) {
    /* SYNTHETIC voltages in mV: hand open, light touch, firm grip */
    static const char *const STEP[3] = { "open hand", "light touch", "firm grip" };
    static const float MV[3][FINGER_COUNT] = {
        {  60.0f,   55.0f,   62.0f,  58.0f,  50.0f },
        { 400.0f,  520.0f,   90.0f,  70.0f,  60.0f },
        { 1500.0f, 1750.0f, 1600.0f, 1200.0f, 900.0f }
    };
    system_config_t cfg;
    float mv = 0.0f;

    EXPECT(system_config_get_default(&cfg), HAL_OK);
    EXPECT(hal_ads1115_register_driver(mock_ads1115_get_interface()), HAL_OK);
    EXPECT(hal_adc_direct_register_driver(mock_adc_direct_get_interface()), HAL_OK);
    EXPECT(hal_ads1115_init(&cfg.ads1115), HAL_OK);
    EXPECT(hal_adc_direct_init(&cfg.direct_adc), HAL_OK);

    printf("\nSYNTHETIC force steps (contact threshold %.0f mV)\n", (double)cfg.fsr_calibration[0].contact_threshold_mv);
    printf("%-12s %-7s %-10s %8s  contact\n", "step", "finger", "source", "mV");
    for (int s = 0; s < 3; s++) {
        for (uint8_t f = 0; f < FINGER_COUNT; f++) {
            hal_status_t st;
            if (f < ADS1115_CHANNEL_COUNT) {
                mock_ads1115_set_channel_mv(f, MV[s][f]);
                st = hal_ads1115_read_channel_mv(f, &mv);
            } else {
                mock_adc_direct_set_voltage_mv(MV[s][f]);
                st = hal_adc_direct_read_voltage_mv(&mv);
            }
            if (st != HAL_OK || mv != MV[s][f]) { printf("UNEXPECTED reading\n"); return 1; }
            printf("%-12s %-7s %-10s %8.1f  %s\n", STEP[s], FINGER[f],
                   f < ADS1115_CHANNEL_COUNT ? "ADS1115" : "direct ADC", (double)mv,
                   mv >= cfg.fsr_calibration[f].contact_threshold_mv ? "yes" : "no");
        }
    }

    printf("\nFault cases\n");
    EXPECT(hal_ads1115_read_channel_mv(4, &mv), HAL_ERR_INVALID_ARG);
    mock_ads1115_simulate_i2c_nack(true);
    EXPECT(hal_ads1115_read_channel_mv(0, &mv), HAL_ERR_IO);
    mock_ads1115_simulate_i2c_nack(false);
    EXPECT(hal_ads1115_read_channel_mv(0, &mv), HAL_OK);
    EXPECT(hal_ads1115_deinit(), HAL_OK);
    EXPECT(hal_adc_direct_deinit(), HAL_OK);
    printf("DEMO RESULT: OK\n");
    return 0;
}
