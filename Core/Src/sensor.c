#include "sensor.h"
#include "stm32f1xx_hal.h"
#include "stdint.h"
#include "main.h"
#include "stdbool.h"


#define FR_Sensor 1 //CH2  
#define SR_Sensor 2 //CH3 
#define SL_Sensor 3 //CH4
#define FL_Sensor 4 //CH5
#define STEERING_ADJUST_LIMIT 20
#define LEFT_THRESHOLD  3.0f//guong nhan biet tuong
#define FRONT_THRESHOLD 2.0f //Nguong nhan biet tuong
#define RIGHT_THRESHOLD 3.0f //Nguong nhan biet tuong
#define RIGHT_OK        9.0f//GHT MAX (nguong mong muon de di giua tuong)
#define LEFT_OK         9.0f //LEFT MAX
#define FRONT_DISABLE_STEERING_THRESHOLD 20.0f
#define WALL_ERROR_LIMIT 15.0f
#define USE_MEDIAN_SR 1
#define USE_MEDIAN_SL 1
#define USE_MEDIAN_FR 1
#define USE_MEDIAN_FL 1
#define SIDE_MEDIAN_WINDOW 5
#define FRONT_MEDIAN_WINDOW 5

static inline uint16_t median5_u16(uint16_t a, uint16_t b, uint16_t c, uint16_t d, uint16_t e)
{
    uint16_t t;

    if (a > b) { t = a; a = b; b = t; }
    if (d > e) { t = d; d = e; e = t; }
    if (c > e) { t = c; c = e; e = t; }
    if (c > d) { t = c; c = d; d = t; }
    if (b > e) { t = b; b = e; e = t; }
    if (a > d) { t = a; a = d; d = t; }
    if (a > c) { t = a; a = c; c = t; }
    if (b > d) { t = b; b = d; d = t; }
    if (b > c) { t = b; b = c; c = t; }

    return c;
}

static uint16_t sr_hist[SIDE_MEDIAN_WINDOW] = {0};
static uint16_t sl_hist[SIDE_MEDIAN_WINDOW] = {0};
static uint16_t fr_hist[FRONT_MEDIAN_WINDOW] = {0};
static uint16_t fl_hist[FRONT_MEDIAN_WINDOW] = {0};
static uint8_t side_idx = 0;
static uint8_t side_fill = 0;
static uint8_t front_idx = 0;
static uint8_t front_fill = 0;

extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim1;


static volatile uint16_t sensor_on[NUM_SENSOR];
static volatile uint16_t sensor_off[NUM_SENSOR];
static volatile uint16_t sensor_diff[NUM_SENSOR];
volatile float wall_error = 0; //sai so cam bien tuong dung cho pid

volatile bool g_left_wall_present; //nhan tuong trai
volatile bool g_front_wall_present;//nhan tuong truoc
volatile bool g_right_wall_present;//nhan tuong phai
volatile float wall_state;
volatile bool g_steering_enabled = false;

volatile uint16_t FR;
volatile uint16_t SR;
volatile uint16_t SL;
volatile uint16_t FL;

static void emitter_on(uint8_t emitter)
{
    switch (emitter)
		{   
        case 1:
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_SET);
            break;
				case 2:
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_SET);
            break;
				case 3:
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_9, GPIO_PIN_SET);
            break;
				case 4:
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);
            break;
        default:
            break;
    }
}

static void emitter_off(uint8_t emitter)
{
    switch (emitter) 
		{
        case 1:
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_RESET);
            break;
				case 2:
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_RESET);
            break;
				case 3:
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_9, GPIO_PIN_RESET);
            break;
				case 4:
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_RESET);
            break;
        default:
            break;
    }
}

 static void sm_emitter_adc(void)
{
    static uint8_t emitter_status = 1;
    static uint8_t sensor_index   = 0;

    switch (emitter_status)
    {
        case 1:
            HAL_ADCEx_InjectedStart(&hadc1);
            emitter_status = 2;
            break;

        case 2:            
            sensor_off[sensor_index] = HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1 + sensor_index);
            emitter_on(sensor_index+1);
            emitter_status = 3;
            break;

        case 3:
            HAL_ADCEx_InjectedStart(&hadc1);
            emitter_status = 4;
            break;

        case 4:
            sensor_on[sensor_index] = HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1 + sensor_index);
            emitter_off(sensor_index+1); 
            emitter_status = 1;
            if (sensor_index == (NUM_SENSOR - 1))
								sensor_index = 0;
						else
								sensor_index++;
						break;
				default:
						break;
    }
}



void Get_Sensor_Value(void)
{
	uint8_t i = 0;
  for(i = 0 ;i<NUM_SENSOR ;i++)
	{
		if(sensor_off[i] > sensor_on[i])
		{
			sensor_diff[i]=0;
		}
		else
		{
			sensor_diff[i] = sensor_on[i] - sensor_off[i];
		}
	}

    uint16_t fr_raw = sensor_diff[0];
    uint16_t sr_raw = sensor_diff[1];
    uint16_t sl_raw = sensor_diff[2];
    uint16_t fl_raw = sensor_diff[3];

    fr_hist[front_idx] = fr_raw;
    fl_hist[front_idx] = fl_raw;
    if (front_fill < FRONT_MEDIAN_WINDOW)
    {
        front_fill++;
    }
    front_idx++;
    if (front_idx >= FRONT_MEDIAN_WINDOW)
    {
        front_idx = 0;
    }

    sr_hist[side_idx] = sr_raw;
    sl_hist[side_idx] = sl_raw;
    if (side_fill < SIDE_MEDIAN_WINDOW)
    {
        side_fill++;
    }
    side_idx++;
    if (side_idx >= SIDE_MEDIAN_WINDOW)
    {
        side_idx = 0;
    }

    uint16_t fr_f = (front_fill < FRONT_MEDIAN_WINDOW)
        ? fr_raw
        : median5_u16(fr_hist[0], fr_hist[1], fr_hist[2], fr_hist[3], fr_hist[4]);
    uint16_t fl_f = (front_fill < FRONT_MEDIAN_WINDOW)
        ? fl_raw
        : median5_u16(fl_hist[0], fl_hist[1], fl_hist[2], fl_hist[3], fl_hist[4]);
    uint16_t sr_f = (side_fill < SIDE_MEDIAN_WINDOW)
        ? sr_raw
        : median5_u16(sr_hist[0], sr_hist[1], sr_hist[2], sr_hist[3], sr_hist[4]);
    uint16_t sl_f = (side_fill < SIDE_MEDIAN_WINDOW)
        ? sl_raw
        : median5_u16(sl_hist[0], sl_hist[1], sl_hist[2], sl_hist[3], sl_hist[4]);


 (USE_MEDIAN_FR ? fr_f : fr_raw) * 0.01f;
    SR = (USE_MEDIAN_SR ? sr_f : sr_raw) * 0.01f;
    SL = (USE_MEDIAN_SL ? sl_f : sl_raw) * 0.01f;
    FL = (USE_MEDIAN_FL ? fl_f : fl_raw) * 0.01f;
}

float update_wall_sensor()
{
  g_left_wall_present = (float)SL >= LEFT_THRESHOLD;
  g_right_wall_present = (float)SR >= RIGHT_THRESHOLD;
  g_front_wall_present = ((float)FR >= FRONT_THRESHOLD ||(float) FL >= FRONT_THRESHOLD);
	
	
  float right_error = SR - RIGHT_OK;
  float left_error = SL - LEFT_OK ;

  // CO HAI TUONG
  if (g_left_wall_present && g_right_wall_present)
	{
      wall_error = right_error * 0.4f - left_error * 0.6f;
	}

  // CHI CO 1 TRONG 2 TUONG
	else if (g_left_wall_present) 
	{
    wall_error = -3.0f *  left_error;
	}

	else if (g_right_wall_present) 
	{
    wall_error = 2.0 * right_error;
	}

  //KHONG CO TUONG
	else if(g_left_wall_present == 0 && g_right_wall_present == 0)
  {
    wall_error = 0;
  }  // the side sensors are not reliable close to a wall ahead.

  if (wall_error > WALL_ERROR_LIMIT)
    {
        wall_error = WALL_ERROR_LIMIT;
    }
    else if (wall_error < -WALL_ERROR_LIMIT)
    {
        wall_error = -WALL_ERROR_LIMIT;
    }

  if (FR > FRONT_DISABLE_STEERING_THRESHOLD && FL > FRONT_DISABLE_STEERING_THRESHOLD ) 
	{
    wall_error = 0;
    }
	return wall_error;
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if(htim->Instance == TIM1)
    {

    	sm_emitter_adc();

		Get_Sensor_Value();
		wall_state = update_wall_sensor();
    }
}
