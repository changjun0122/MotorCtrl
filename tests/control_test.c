#include "motor_control.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static Motor m;

static void step(int delta, int start, int speed)
{
  Motor_Step(&m, (uint16_t)(m.last_cnt + delta), m.last_ms + CONTROL_MS, start, speed);
  assert(m.duty >= 0 && m.duty <= DUTY_LIMIT);
  if (m.state != MOTOR_RUN) assert(m.duty == 0 && m.integral == 0);
}

static void keys(int start, int speed)
{
  for (int i = 0; i < 3; ++i) step(0, start, speed);
}

static void run(void)
{
  Motor_Init(&m, 0, 0);
  keys(0, 0);
  keys(1, 0);
  assert(m.state == MOTOR_RUN && m.duty == 20);
}

static void faults(void)
{
  run();
  for (int i = 0; i < 49; ++i) step(0, 1, 0);
  assert(m.state == MOTOR_RUN);
  step(0, 1, 0);
  assert(m.state == FAULT_NO_FEEDBACK);
  keys(1, 0);
  assert(m.state == FAULT_NO_FEEDBACK);
  keys(0, 0);
  keys(1, 0);
  assert(m.state == MOTOR_OFF);
  keys(0, 0);
  keys(1, 0);
  assert(m.state == MOTOR_RUN);
  step(-3, 0, 0);
  assert(m.state == FAULT_REVERSE);

  run();
  step(21, 0, 0);
  assert(m.state == FAULT_OVERSPEED);
  run();
  Motor_Step(&m, 12, m.last_ms + 30, 0, 0);
  assert(m.state == FAULT_TIMING && !m.duty);
  run();
  for (int i = 0; i < 500; ++i) step(1, 0, 0);
  assert(m.duty == DUTY_LIMIT && m.integral <= DUTY_LIMIT * 1000);
  for (int i = 0; i < 5; ++i) step(4, 0, 0);
  assert(m.duty < DUTY_LIMIT);
  keys(1, 0);
  assert(m.state == MOTOR_OFF);
}

static void inputs(void)
{
  Motor_Init(&m, 65534, UINT32_MAX - 5);
  step(4, 1, 0);
  assert(m.rpm == 300);
  step(-4, 1, 0);
  assert(m.rpm == 0);
  Motor_Init(&m, 1, 0);
  Motor_Step(&m, 65533, 15, 0, 0);
  assert(m.rpm == -200);
  Motor_Init(&m, 0, 0);
  for (int i = 0; i < 100; ++i) step(0, 1, 1);
  assert(m.state == MOTOR_OFF && m.target == 200);
  keys(0, 0);
  for (int i = 0; i < 20; ++i) step(0, i % 2, 0);
  assert(m.state == MOTOR_OFF);
  keys(0, 0);
  keys(1, 0);
  for (int i = 0; i < 100; ++i) step(2, 1, 0);
  assert(m.state == MOTOR_RUN && m.rpm == 150);
  keys(0, 0);
  keys(1, 1);
  assert(m.state == MOTOR_OFF && m.target == 200);
}

/* First-order plant. Only the quantized encoder reaches the controller. */
static void plant(double gain, double tau)
{
  run();
  double rpm = 0, position = 0, baseline = 0, minimum = 1000;
  printf("gain=%.2f tau=%.2f\n", gain, tau);
  for (int phase = 0; phase < 6; ++phase) {
    double load = phase == 1 ? 60 : 0;
    double average = 0, duty = 0;
    const int targets[] = {200, 200, 200, 100, 150, 200};
    for (int i = 0; i < 600; ++i) {
      double steady = gain * m.duty - load;
      if (steady < 0) steady = 0;
      rpm += (steady - rpm) * 0.01 / tau;
      position += rpm * ENCODER_CPR / 6000;
      int ticks = (int)position;
      position -= ticks;
      step(ticks, 0, phase >= 3 && i < 10);
      assert(m.state == MOTOR_RUN);
      if (phase == 1 && rpm < minimum) minimum = rpm;
      if (i >= 500) {
        average += rpm / 100;
        duty += m.duty / 100.0;
      }
    }
    printf("target=%ld load=%.0f mean=%.2f duty=%.1f\n",
           (long)m.target, load, average, duty);
    assert(m.target == targets[phase] && fabs(average - m.target) < 3);
    if (phase == 0) baseline = duty;
    if (phase == 1) assert(minimum < 190 && duty > baseline + 30);
    if (phase == 2) assert(fabs(duty - baseline) < 5);
  }
  keys(1, 0);
  assert(m.state == MOTOR_OFF);
}

int main(void)
{
  inputs();
  faults();
  plant(0.8, 0.15);
  plant(0.5, 0.3);
  plant(1.2, 0.08);
  puts("PASS");
}
