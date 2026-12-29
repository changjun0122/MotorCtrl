#include "motor_control.h"

#define KP 1
#define KI 4
#define DUTY_STEP 20
#define MAX_RPM 300
#define NO_FEEDBACK_MS 500

/* Both keys must first be released. Three equal samples qualify an edge. */
static int pressed(uint8_t *history, int down)
{
  if (*history >= 3) {
    if (down) *history = 3;
    else if (++*history == 6) *history = 0;
    return 0;
  }
  if (!down) *history = 0;
  else if (++*history == 3) return 1;
  return 0;
}

void Motor_Init(Motor *m, uint16_t cnt, uint32_t now)
{
  *m = (Motor){.last_cnt = cnt, .last_ms = now, .target = 200,
               .start_key = 3, .speed_key = 3};
}

static void stop(Motor *m, MotorState state)
{
  m->state = state;
  m->integral = 0;
  m->quiet_ms = 0;
  m->duty = 0;
}

static void regulate(Motor *m, int32_t dt)
{
  int32_t error = m->target - m->rpm;
  int32_t upper = m->duty + DUTY_STEP;
  if (upper > DUTY_LIMIT) upper = DUTY_LIMIT;

  /* Integral in 0.001 per mille. Freeze outward integration at limits. */
  int32_t output = KP * error + m->integral / 1000;
  if ((error > 0 && output < upper) || (error < 0 && output > 0)) {
    m->integral += KI * error * dt;
    if (m->integral < 0) m->integral = 0;
    if (m->integral > DUTY_LIMIT * 1000) m->integral = DUTY_LIMIT * 1000;
    output = KP * error + m->integral / 1000;
  }
  if (output < 0) output = 0;
  m->duty = output > upper ? upper : output;
}

void Motor_Step(Motor *m, uint16_t cnt, uint32_t now, int start, int speed)
{
  uint32_t dt = now - m->last_ms;
  int32_t delta = (uint16_t)(cnt - m->last_cnt);
  if (delta >= 32768) delta -= 65536;
  delta *= ENCODER_SIGN;
  m->last_cnt = cnt;
  m->last_ms = now;

  if (dt == 0 || dt > 2 * CONTROL_MS) {
    if (m->state == MOTOR_RUN) stop(m, FAULT_TIMING);
    m->start_key = m->speed_key = 3;
    for (int i = 0; i < SPEED_SAMPLES; ++i) {
      m->counts[i] = 0;
      m->intervals[i] = 0;
    }
    m->rpm = 0;
    return;
  }

  m->counts[m->index] = delta;
  m->intervals[m->index] = dt;
  m->index = (m->index + 1) % SPEED_SAMPLES;
  int32_t total = 0, elapsed = 0;
  for (int i = 0; i < SPEED_SAMPLES; ++i) {
    total += m->counts[i];
    elapsed += (int32_t)m->intervals[i];
  }
  m->rpm = (int32_t)((int64_t)total * 60000 / (ENCODER_CPR * elapsed));

  int toggle = pressed(&m->start_key, start);
  int change = pressed(&m->speed_key, speed);
  if (toggle) {
    if (m->state != MOTOR_OFF) {
      stop(m, MOTOR_OFF);
      return;
    }
    m->state = MOTOR_RUN;
  } else if (change && m->state <= MOTOR_RUN) {
    m->target = m->target == 200 ? 100 : m->target + 50;
  }

  if (m->state != MOTOR_RUN) return;
  if (total <= -3) {
    stop(m, FAULT_REVERSE);
    return;
  }
  if (m->rpm > MAX_RPM) {
    stop(m, FAULT_OVERSPEED);
    return;
  }
  if (delta > 0 || m->duty == 0) m->quiet_ms = 0;
  else m->quiet_ms += dt;
  if (m->quiet_ms >= NO_FEEDBACK_MS) {
    stop(m, FAULT_NO_FEEDBACK);
    return;
  }
  regulate(m, (int32_t)dt);
}
