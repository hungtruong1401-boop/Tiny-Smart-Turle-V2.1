#include "motion.h"
#include "motor.h"
#include "profile.h"
#include "sensor.h"
#include "gyro_6500.h"
#include "encoder.h"
#include "debug_serial.h"
#include <stdint.h>
#include <stm32f1xx_hal.h>

extern volatile uint16_t FR, SR, SL, FL;
extern volatile float angle_z;
extern volatile bool g_left_wall_present;
extern volatile bool g_front_wall_present;
extern volatile bool g_right_wall_present;
extern volatile float g_rot_output;

void spin_right(void)
{
    g_steering_enabled = false;
 //   Reset_Forward(&forward, 0);
    Reset_Rotation(&rotation, 0);
    Start(&rotation, -87.775f, 300, 0, 350);
    while (!is_finished(&rotation));
    reset_motor_controller();
    Motor_Stop();
}

void spin_left(void)
{
    g_steering_enabled = false;
  //  Reset_Forward(&forward, 0);
    Reset_Rotation(&rotation, 0);
    Start(&rotation, 88, 300, 0, 350);
    while (!is_finished(&rotation));
    reset_motor_controller();
    Motor_Stop();
}

void spin_180(void)
{
    g_steering_enabled = false;
    Reset_Forward(&forward,0);
    Reset_Rotation(&rotation,0); 
    Start(&rotation, -88.8f, 300, 0, 350);
    while(!is_finished(&rotation));
    LOG_DATA("FR=%u,SR=%u,SL=%u,FL=%u", FR, SR, SL, FL);
    reset_motor_controller();
    Motor_Stop();
    Reset_Forward(&forward,0);
    Reset_Rotation(&rotation,0);
    Start(&rotation, -86.5f, 300, 0, 350);
    while(!is_finished(&rotation));
    LOG_DATA("FR=%u,SR=%u,SL=%u,FL=%u", FR, SR, SL, FL);
    reset_motor_controller();
    Motor_Stop();
                     // CHO DEN KHI XONG
}


void move_forward(float distance, float top_speed, float end_speed)
{
    g_steering_enabled = true;
    //Reset_Forward(&forward,0);
	Reset_Rotation(&rotation,0);                                   // Giu thang
    Start(&forward, distance, top_speed, end_speed, 600);
    
    while(!is_finished(&forward))
    {
        // Neu FR hoac FL > 12 thi ket thuc move_forward
        if(FL > 27 && FR > 27)
        {
            set_state(&forward, FINISHED);  // Giam toc do 0
            break;  // Thoat khoi while loop
        }
    }
    
    //LOG_DATA("rot=%d", (int32_t)g_rot_output);
    // LOG_DATA("FR=%u,SR=%u,SL=%u,FL=%u", FR, SR, SL, FL);
   // LOG_STATE("LW=%d,FW=%d,RW=%d", g_left_wall_present, g_front_wall_present, g_right_wall_present);

    //    Motor_Stop();

	reset_motor_controller();
}

void turn_R_smooth(void)
{
    g_steering_enabled = false;
    Reset_Forward(&forward,217);
	Reset_Rotation(&rotation,0);

    Start(&rotation, -86.5f,500, 0, 795);
	
    while(!is_finished(&rotation));                      // CHO DEN KHI XONG

   /* LOG_DATA("FR=%u,SR=%u,SL=%u,FL=%u", FR, SR, SL, FL);
    LOG_STATE("LW=%d,FW=%d,RW=%d", g_left_wall_present, g_front_wall_present, g_right_wall_present);*/
  //  set_speed(&forward,0);
    reset_motor_controller();

    move_forward(20 ,700,0);
   // HAL_Delay(20);
}

void turn_L_smooth(void)
{ 
		g_steering_enabled = false;
		Reset_Forward(&forward,210 );
	  Reset_Rotation(&rotation,0);

    Start(&rotation, 85.5f, 500, 0, 730);
		
    while(!is_finished(&rotation));                      // CHO DEN KHI XONG

    /*LOG_DATA("FR=%u,SR=%u,SL=%u,FL=%u", FR, SR, SL, FL);
    LOG_STATE("LW=%d,FW=%d,RW=%d", g_left_wall_present, g_front_wall_present, g_right_wall_present);*/
   // set_speed(&forward,0);
    reset_motor_controller();

    move_forward(40,700,0);

   // HAL_Delay(20);
}

