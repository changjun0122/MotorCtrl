#include "TB6612.h"
#include "tim.h"

void TB6612_Init(void)
{
  TB6612_Stop();
  if (HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_3) != HAL_OK) Error_Handler();
}

//滑行
void TB6612_Stop(void)
{
  HAL_GPIO_WritePin(STBY_GPIO_Port, STBY_Pin, GPIO_PIN_RESET);
  __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, 0);
  HAL_GPIO_WritePin(AIN1_GPIO_Port, AIN1_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(AIN2_GPIO_Port, AIN2_Pin, GPIO_PIN_RESET);
}

void TB6612_SetDuty(int16_t duty)
{
    uint16_t mag;

    if (duty > 1000){
        duty = 1000;
    }else if (duty < -1000){
        duty = -1000;
    }

    if (duty > 0){
        mag = duty;
        HAL_GPIO_WritePin(AIN1_GPIO_Port, AIN1_Pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(AIN2_GPIO_Port, AIN2_Pin, GPIO_PIN_RESET);
    }else if (duty < 0){
        mag = -duty;
        HAL_GPIO_WritePin(AIN1_GPIO_Port, AIN1_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(AIN2_GPIO_Port, AIN2_Pin, GPIO_PIN_SET);
    }else{
        TB6612_Stop();
        return;
    }
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, mag * (htim4.Instance->ARR + 1U) / 1000U);
    HAL_GPIO_WritePin(STBY_GPIO_Port, STBY_Pin, GPIO_PIN_SET);
}

//短路制动
void TB6612_Brake(void)
{
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, htim4.Instance->ARR + 1U);
    HAL_GPIO_WritePin(AIN1_GPIO_Port, AIN1_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(AIN2_GPIO_Port, AIN2_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(STBY_GPIO_Port, STBY_Pin, GPIO_PIN_SET);
}
