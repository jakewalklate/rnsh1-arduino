#ifndef APP_SENSORS_H
#define APP_SENSORS_H

#include "main.h"
#include <stdbool.h>

/* Pressure sensor A (airway pressure)   -> PA0 / header A0 / ADC1_IN0, rank 1
 * Pressure sensor B (flow differential) -> PA1 / header A1 / ADC1_IN1, rank 2
 * (On the Arduino these were A1 and A2; Nucleo A2 is the DAC output.)
 *
 * Sampling (all set up in the .ioc, no software timing):
 *  - Every TIM6 tick - the same tick that steps the speaker DAC - starts one
 *    ADC scan: IN0, then IN1 about 2.9 us later (79.5-cycle sampling at a
 *    32 MHz ADC clock). That gap is 0.005 deg at 5 Hz, 0.02 deg at 19 Hz.
 *  - DMA stores the pairs in a circular buffer holding exactly one cycle, so
 *    buffer position = position in the speaker cycle.
 *  - Each of the 70 rows per cycle is the average of the N/70 readings
 *    centred on its point in the cycle (26-30 readings), which lowers the
 *    noise about 5x and keeps the Arduino's meaning of idx. */

#define SENSOR_ADC_MAX  4095.0f   /* 12-bit ADC (Arduino R4 used 14-bit: 16383) */

/* Sensor wiring: Honeywell HSC ...AA5 (5 V parts) powered from the Nucleo 5V
 * pin, each output scaled into the 3.3 V ADC by a divider (12k top, 22k to GND).
 *
 * The 10%..90% transfer function is a fraction of the SENSOR's supply, while the
 * ADC measures a fraction of VDDA, so counts are converted with
 *   fraction_of_sensor_supply = counts/4095 * VDDA / (VSUPPLY * k)
 * For 3.3 V-powered sensors with no divider, set VSUPPLY = VDDA and the
 * resistors to 0 / 1 (k = 1) and the ratio becomes 1.0. */
/* Measured on this board (2026-11-26): the ST-LINK reads VDD = 3.22 V, and with
 * both sensors open to air (true 0 cmH2O) the zeros put the 5V rail at 5.07 V.
 * Both sensors gave the same 1.9 % error with nominal 5.0 / 3.3, i.e. a shared
 * supply/reference ratio, not sensor offset. Re-measure if the board or the USB
 * supply changes (or measure them live: VREFINT + a 5V divider on A3). */
#define SENSOR_SUPPLY_V        5.07f     /* sensor supply (Nucleo 5V rail)      */
#define SENSOR_ADC_VDDA_V      3.22f     /* ADC reference (Nucleo VDD/VDDA)     */
#define SENSOR_DIV_TOP_OHM     12000.0f  /* sensor output -> ADC pin            */
#define SENSOR_DIV_BOTTOM_OHM  22000.0f  /* ADC pin -> GND                      */
#define SENSOR_DIVIDER_K \
  (SENSOR_DIV_BOTTOM_OHM / (SENSOR_DIV_TOP_OHM + SENSOR_DIV_BOTTOM_OHM))
#define SENSOR_ADC_TO_SUPPLY_RATIO \
  (SENSOR_ADC_VDDA_V / (SENSOR_SUPPLY_V * SENSOR_DIVIDER_K))   /* = 0.982 */

typedef struct
{
  uint32_t idx;        /* position in the speaker cycle, 0..69 */
  float    a_counts;   /* averaged ADC counts, sensor A (IN0) */
  float    b_counts;   /* averaged ADC counts, sensor B (IN1) */
} sensor_row_t;

/* Calibrate ADC1. Call once after MX_ADC1_Init(), before Wave_Start(). */
HAL_StatusTypeDef Sensors_Init(ADC_HandleTypeDef *hadc);

/* Restart hook for Wave_Start(): (re)arms the ADC + DMA for one cycle of
 * samples_per_cycle readings, in step with the DAC. */
void Sensors_Restart(uint32_t samples_per_cycle);

int Sensors_Available(void);

/* Returns true and fills *row when the next row is complete. Call often;
 * rows not collected within about half a cycle are skipped. */
bool Sensors_PollRow(sensor_row_t *row);

/* Convert (averaged) counts to cmH2O for a sensor with +/- full_scale range. */
float Sensors_ToCmH2O(float counts, float full_scale);

#endif /* APP_SENSORS_H */
