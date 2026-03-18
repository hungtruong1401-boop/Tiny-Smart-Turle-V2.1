#ifndef sensor_H
#define sensor_H
#include "stm32f1xx_hal.h"
#include "stdint.h"
#include "stdbool.h"
#define NUM_SENSOR 4

void Get_Sensor_Value(void);
float update_wall_sensor(void);
extern volatile float wall_state;
extern volatile bool g_steering_enabled;
#endif
