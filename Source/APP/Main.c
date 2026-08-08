/*
@ link : http://wit-motion.cn

@ Function: 格斗小车角度控制 - 纯陀螺仪积分Yaw + 上电归零 + 死区过滤 + 比例校准

USB-TTL                   STM32Core              		JY901s
VCC          -----           VCC        ----        	 VCC
TX           -----           RX1  (GPIOA_10)   
RX           -----           TX1  (GPIOA_9)
GND          -----           GND    ----       			 GND
                             RX2  (GPIOA_3)  ----        TX
							 TX2  (GPIOA_2)  ----        RX
------------------------------------
*/

#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "stm32f10x.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_rcc.h"
#include "misc.h"
#include "wit_c_sdk.h"
#include "UART1.h"
#include "UART2.h"
#include "delay.h"

#define ANGLE_UPDATE	0x04
#define ANGLE_DEADZONE	1.5f	// 角度变化死区1.5°

static volatile char s_cDataUpdate = 0;
static volatile char s_cCmd = 0xff;
const uint32_t c_uiBaud[10] = {0, 4800, 9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600};

// 命令解析相关
char g_sCmdBuf[20] = {0};
uint8_t g_ucCmdLen = 0;

// 比例校准系数
float g_fYawScale = 1.0f;		// 默认1.0

// 上一次输出的角度（用于死区判断）
float g_fLastRoll = 0.0f;
float g_fLastPitch = 0.0f;
float g_fLastYaw = 0.0f;
int g_iFirstData = 1;			// 首次数据标志

// ========== 纯陀螺仪积分相关 ==========
float g_fGyroYaw = 0.0f;			// 陀螺仪积分角度
float g_fGyroBiasZ = 0.0f;			// Z轴角速度零偏
float g_fGyroZ = 0.0f;				// 当前Z轴角速度
uint32_t g_uiLastTime = 0;			// 上一次积分时间
int g_iCalibCount = 0;				// 校准计数器
int g_iCalibDone = 0;				// 校准完成标志

extern uint8_t ucRegIndex;
extern uint16_t usRegDataBuff[4];
extern uint32_t uiRegDataLen;
extern volatile uint32_t g_uiSysTick;	// SysTick计数

static void CmdProcess(void);
static void AutoScanSensor(void);
static void SensorUartSend(uint8_t *p_data, uint32_t uiSize);
static void SensorDataUpdata(uint32_t uiReg, uint32_t uiRegNum);
static void Delayms(uint16_t ucMs);
static void ShowHelp(void);
void SetZero(void);

int main(void)
{
	float fAngle[3];
	int i;
	
	SysTick_Init();
	Usart1Init(921600);
	Usart2Init(921600);
	WitInit(WIT_PROTOCOL_NORMAL, 0x50);
	WitSerialWriteRegister(SensorUartSend);
	WitRegisterCallBack(SensorDataUpdata);
	WitDelayMsRegister(Delayms);
	
	printf("\r\n********************** JY901P Gyro Yaw ************************\r\n");
	AutoScanSensor();
	
	printf("\r\nCalibrating gyro... Keep STILL!\r\n");
	
	g_uiLastTime = g_uiSysTick;
	
	while (1)
	{
		CmdProcess();
		
		if(uiRegDataLen > 0)
		{
			CopeWitData(ucRegIndex, usRegDataBuff, uiRegDataLen);
			uiRegDataLen = 0;
		}
		
		if(s_cDataUpdate & ANGLE_UPDATE)
		{
			// 读取原始角度
			for(i = 0; i < 3; i++)
			{
				fAngle[i] = sReg[Roll+i] / 32768.0f * 180.0f;
			}
			
			// 读取角速度
			g_fGyroZ = sReg[GZ] / 32768.0f * 2000.0f;
			
			// ========== 自动零偏校准（前200次数据） ==========
			if(g_iCalibCount < 200)
			{
				g_fGyroBiasZ += g_fGyroZ;
				g_iCalibCount++;
				
				if(g_iCalibCount == 200)
				{
					g_fGyroBiasZ /= 200.0f;
					g_iCalibDone = 1;
					g_fGyroYaw = 0.0f;
					printf("Gyro bias: %.3f °/s\r\n", g_fGyroBiasZ);
					printf("Calibration done! Gyro Yaw = 0°\r\n\r\n");
					ShowHelp();
				}
			}
			else
			{
				// ========== 陀螺仪积分 ==========
				uint32_t now = g_uiSysTick;
				float dt = (now - g_uiLastTime) / 1000.0f;
				g_uiLastTime = now;
				
				// 减去零偏，并设死区（小于0.05°/s忽略）
				float realGyro = g_fGyroZ - g_fGyroBiasZ;
				if(fabs(realGyro) < 0.05f) realGyro = 0.0f;
				
				if(dt > 0.001f && dt < 0.1f)
				{
					g_fGyroYaw += realGyro * dt;
				}
				
				// 比例校准
				float calibratedYaw = g_fGyroYaw * g_fYawScale;
				
				// 归一化到 -180° ~ +180°
				while(calibratedYaw > 180.0f)  calibratedYaw -= 360.0f;
				while(calibratedYaw < -180.0f) calibratedYaw += 360.0f;
				
				// Roll 和 Pitch 直接用原始值
				float roll = fAngle[0];
				float pitch = fAngle[1];
				
				// ========== 死区过滤 ==========
				if(g_iFirstData)
				{
					g_fLastRoll  = roll;
					g_fLastPitch = pitch;
					g_fLastYaw   = calibratedYaw;
					g_iFirstData = 0;
					
					printf("%.2f,%.2f,%.2f\n", roll, pitch, calibratedYaw);
				}
				else
				{
					float diffRoll  = roll - g_fLastRoll;
					float diffPitch = pitch - g_fLastPitch;
					float diffYaw   = calibratedYaw - g_fLastYaw;
					
					if(diffYaw > 180.0f)  diffYaw -= 360.0f;
					if(diffYaw < -180.0f) diffYaw += 360.0f;
					
					if(fabs(diffRoll) >= ANGLE_DEADZONE || 
					   fabs(diffPitch) >= ANGLE_DEADZONE || 
					   fabs(diffYaw) >= ANGLE_DEADZONE)
					{
						g_fLastRoll  = roll;
						g_fLastPitch = pitch;
						g_fLastYaw   = calibratedYaw;
						
						printf("%.2f,%.2f,%.2f\n", roll, pitch, calibratedYaw);
					}
				}
			}
			
			s_cDataUpdate &= ~ANGLE_UPDATE;
		}
	}
}

void SetZero(void)
{
	g_fGyroYaw = 0.0f;
	g_fLastYaw = 0.0f;
	printf("Gyro Yaw reset to 0°\r\n");
}

void CopeCmdData(unsigned char ucData)
{
	if(ucData == '\r' || ucData == '\n')
	{
		if(g_ucCmdLen > 0)
		{
			g_sCmdBuf[g_ucCmdLen] = '\0';
			if(g_ucCmdLen == 1)
				s_cCmd = g_sCmdBuf[0];
			else
				s_cCmd = 'K';
			g_ucCmdLen = 0;
		}
	}
	else
	{
		if(g_ucCmdLen < sizeof(g_sCmdBuf)-1)
			g_sCmdBuf[g_ucCmdLen++] = ucData;
	}
}

static void ShowHelp(void)
{
	printf("\r\n********************* GYRO YAW MODE *********************\r\n");
	printf("Output: Roll, Pitch, GyroYaw (no magnetometer pullback!)\r\n");
	printf("Commands:\r\n");
	printf("  Z\\r\\n        - Reset Gyro Yaw to 0°\r\n");
	printf("  K<value>\\r\\n - Set Yaw scale (e.g. K0.947)\r\n");
	printf("  h\\r\\n        - Help\r\n");
	printf("Current Yaw Scale: %.3f\r\n", g_fYawScale);
	printf("Deadzone: 1.5°\r\n");
	printf("**********************************************************\r\n");
}

static void CmdProcess(void)
{
	switch(s_cCmd)
	{
		case 'Z':
		case 'z':
			SetZero();
			break;
			
		case 'K':
		{
			float newScale = (float)atof(&g_sCmdBuf[1]);
			if(newScale > 0.5f && newScale < 1.5f)
			{
				g_fYawScale = newScale;
				printf("\r\nYaw scale set to: %.3f\r\n", g_fYawScale);
			}
			else
			{
				printf("\r\nInvalid scale! Use 0.5~1.5\r\n");
			}
			break;
		}
		case 'h':
		case 'H':
			ShowHelp();
			break;
		default:
			break;
	}
	s_cCmd = 0xff;
}

static void SensorUartSend(uint8_t *p_data, uint32_t uiSize)
{
	Uart2Send(p_data, uiSize);
}

static void Delayms(uint16_t ucMs)
{
	delay_ms(ucMs);
}

static void SensorDataUpdata(uint32_t uiReg, uint32_t uiRegNum)
{
	int i;
	for(i = 0; i < uiRegNum; i++)
	{
		if(uiReg >= Roll && uiReg <= Yaw)
		{
			s_cDataUpdate |= ANGLE_UPDATE;
		}
		uiReg++;
	}
}

static void AutoScanSensor(void)
{
	int i, iRetry;
	
	for(i = 1; i < 10; i++)
	{
		Usart2Init(c_uiBaud[i]);
		iRetry = 2;
		do
		{
			s_cDataUpdate = 0;
			WitReadReg(AX, 3);
			delay_ms(100);
			if(s_cDataUpdate != 0)
			{
				printf("%d baud find sensor\r\n\r\n", (int)c_uiBaud[i]);
				return;
			}
			iRetry--;
		} while(iRetry);		
	}
	printf("can not find sensor\r\n");
	printf("please check your connection\r\n");
}
