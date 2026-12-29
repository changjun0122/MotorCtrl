#ifndef MOTOR_CONTROL_H
#define MOTOR_CONTROL_H

#include <stdint.h>

#define ENCODER_CPR 80  /* TIM3 counts per revolution of the controlled shaft */
#define ENCODER_SIGN 1
#define CONTROL_MS 10
#define SPEED_SAMPLES 5
#define DUTY_LIMIT 600  /* per mille */

typedef enum {
  MOTOR_OFF, MOTOR_RUN, FAULT_NO_FEEDBACK, FAULT_REVERSE,
  FAULT_OVERSPEED, FAULT_TIMING
} MotorState;

typedef struct {
  MotorState state;
  int32_t rpm, target, duty;
  int32_t integral, counts[SPEED_SAMPLES];
  uint32_t last_ms, intervals[SPEED_SAMPLES], quiet_ms;
  uint16_t last_cnt;
  uint8_t index, start_key, speed_key;
} Motor;

void Motor_Init(Motor *m, uint16_t cnt, uint32_t now);
void Motor_Step(Motor *m, uint16_t cnt, uint32_t now, int start, int speed);

#endif
