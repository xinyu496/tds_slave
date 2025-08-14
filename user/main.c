/**************************

modbus从机
************************/

#include "stm32f10x.h"
#include "cpu.h"
#include "stm32f10x_it.h"
#include "FreeRTOS.h"
#include "task.h"
#include "string.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>   // 用于获取时间种子
#include "queue.h"


u8 local_addr = 0x01;
 rx_struct rx_struct0;


f_u FU;
 /* 创建任务句柄 */
static TaskHandle_t AppTaskCreate_Handle = NULL;
/* LED1任务句柄 */
static TaskHandle_t LED1_Task_Handle = NULL;


static TaskHandle_t CPU_Task_Handle = NULL;



static TaskHandle_t readAdTask_Handle = NULL;
static TaskHandle_t modbusReceiveTask_Handle = NULL;

float regisiter[16];

QueueHandle_t modbusQueue =NULL;

#define  modbusQueueLen    1   /* 队列的长度，最大可包含多少个消息 */
#define  modbusQueueSize   4   /* 队列中每个消息大小（字节） */

/**********************************************************************
  * @ 函数名  ： LED_Task
  * @ 功能说明： LED_Task任务主体
  * @ 参数    ：   
  * @ 返回值  ： 无
  ********************************************************************/
static void LED1_Task(void* parameter)
{	
    while (1)
    {
				GPIO_ResetBits(GPIOB , GPIO_Pin_5);  
					
        vTaskDelay(500);   /* 延时500个tick */		 		
//        printf("LED1_Task Running,LED1_OFF\r\n");
			
        GPIO_SetBits(GPIOB , GPIO_Pin_5);
		
        vTaskDelay(500);   /* 延时500个tick */
//        printf("LED1_Task Running,LED1_ON\r\n");
    }
}





static void CPU_Task(void* parameter)
{	
  uint8_t CPU_RunInfo[400];		//保存任务运行时间信息
	
  while (1)
  {
    memset(CPU_RunInfo,0,400);				//信息缓冲区清零
    
    vTaskList((char *)&CPU_RunInfo);  //获取任务运行时间信息
    
    printf("---------------------------------------------\r\n");
		
    printf("任务名      任务状态 优先级   剩余栈 任务序号\r\n");
    printf("%s", CPU_RunInfo);
    printf("---------------------------------------------\r\n");
    
    memset(CPU_RunInfo,0,400);				//信息缓冲区清零
    
    vTaskGetRunTimeStats((char *)&CPU_RunInfo);
    
    printf("任务名       运行计数         利用率\r\n");
    printf("%s", CPU_RunInfo);
    printf("---------------------------------------------\r\n\n");
		
    vTaskDelay(1000);   /* 延时500个tick */		
  }
}


//读取adc任务  秒更新
static void readAdTask(void* parameter)
{	
	u16 temperture,adcvalue;
	float voltage ;
	
	while(1)
	{
		adcvalue = readAdc2Chennl();
		voltage = (float)adcvalue / 4096 *3.3 ;
		regisiter[13] = voltage;
//		printf("dac value is %fV\n",voltage);//打印dac值
		
		temperture = readAverageTempertureValue();
		regisiter[12] = (float)temperture;
			
//		printf("temp value is %3d ℃\n",temperture);//打印温度值
		
		vTaskDelay(1000);   /* 延时500个tick */		
	}
}


//modbus解析并返回 从机
//我们使用float寄存器 一个寄存器占两个地址
void modbusReceiveSlave(rx_struct *rx_structx)
{
	rx_struct *rx_struct_1;
	u16 i , crcsum;
	
	rx_struct_1 = rx_structx;
	
	rx_struct_1->cmd = rx_struct_1->r_buff[1];//取操作码
	rx_struct_1->slave_addr = rx_struct_1->r_buff[0];//取从机地址
	
	if(rx_struct_1->cmd == 0x03)
	{
		rx_struct_1->regisiter_head = (u16)(rx_struct_1->r_buff[2] << 8 | rx_struct_1->r_buff[3]);//寄存器头
		rx_struct_1->regisiter_head = rx_struct_1->regisiter_head / 2;//读的是寄存器地址 因正常的寄存器为u16,在此用float,所以除2
		rx_struct_1->regisiter_num = (u16)(rx_struct_1->r_buff[4] << 8 | rx_struct_1->r_buff[5]);//寄存器数量
		rx_struct_1->regisiter_num = rx_struct_1->regisiter_num / 2;//寄存器为float 会读2*寄存器的个数 因此要除4
			
		if(rx_struct_1->len < 8)
		{
			return;
		}
		if(rx_struct_1->slave_addr == local_addr) 
		{
			for(i = 0 ; i < rx_struct_1->regisiter_num ; i++)
			{
				FU.f = regisiter[rx_struct_1->regisiter_head + i];
				rx_struct_1->t_buff[3+i*4] = FU.u[3];
				rx_struct_1->t_buff[4+i*4] = FU.u[2];
				rx_struct_1->t_buff[5+i*4] = FU.u[1];
				rx_struct_1->t_buff[6+i*4] = FU.u[0];
			}
			
			rx_struct_1->t_buff[0] = 0x01;
			rx_struct_1->t_buff[1] = 0x03;
			rx_struct_1->t_buff[2] = rx_struct_1->regisiter_num * 4;
			
			crcsum = CRC16_LSB(rx_struct_1->t_buff , (rx_struct_1->regisiter_num*4 + 3));
			rx_struct_1->t_buff[rx_struct_1->regisiter_num*4 + 3] = (u8)(crcsum >> 8) ;
			rx_struct_1->t_buff[rx_struct_1->regisiter_num*4 + 4] = (u8)(crcsum & 0x00ff) ;
			
			Usart_SendArray(UART4 , rx_struct_1->t_buff , rx_struct_1->regisiter_num*4 + 5 );
		}
	}
	else if(rx_struct_1->cmd == 0x10)
	{
		if(rx_struct_1->len < rx_struct_1->regisiter_num * 4 + 9)
		{
			return;
		}
		if(rx_struct_1->slave_addr == local_addr) 
		{
			for(i = 0 ; i < rx_struct_1->regisiter_num ; i++)
			{
				FU.u[3]	=	rx_struct_1->r_buff[7+i*4];
				FU.u[2]	=	rx_struct_1->r_buff[8+i*4];
				FU.u[1]	=	rx_struct_1->r_buff[9+i*4];
				FU.u[0]	=	rx_struct_1->r_buff[10+i*4];
				regisiter[rx_struct_1->regisiter_head + i] = FU.f;
			}
		
			rx_struct_1->t_buff[0] = 0x01;
			rx_struct_1->t_buff[1] = 0x10;
			memcpy(rx_struct_1->t_buff + 2 , rx_struct_1->r_buff + 2 , 4);
			
			crcsum = CRC16_LSB(rx_struct_1->t_buff , 6);
			rx_struct_1->t_buff[6] = (u8)(crcsum >> 8) ;
			rx_struct_1->t_buff[7] = (u8)(crcsum & 0x00ff) ;
			
			Usart_SendArray(UART4 , rx_struct_1->t_buff , 8);
		}
	}
}
//modbus通信任务 接收 
//接收modbus协议帧
static void modbusReceiveTask(void* parameter)
{	
//	rx_struct *rx_struct1;
	u32 u;
//	u16 i , crcsum;
	rx_struct *rx_struct1 ;
	BaseType_t xReturn = pdTRUE;/* 定义一个创建信息返回值，默认为pdTRUE */

  while (1)
  {
    xReturn = xQueueReceive( modbusQueue,    /* 消息队列的句柄 */
                             &u,      /* 发送的消息内容 */
                             portMAX_DELAY); /* 等待时间 一直等 */
    if(pdTRUE == xReturn)
		{
			modbusReceiveSlave((rx_struct*)u);//modbus解析并返回
			u = 1;
		}
    else
    {
			rx_struct1->flag = 0;
		}
  }
}



/***********************************************************************
  * @ 函数名  ： AppTaskCreate
  * @ 功能说明： 为了方便管理，所有的任务创建函数都放在这个函数里面
  * @ 参数    ： 无  
  * @ 返回值  ： 无
  **********************************************************************/
static void AppTaskCreate(void)
{
  BaseType_t xReturn = pdPASS;/* 定义一个创建信息返回值，默认为pdPASS */
  
  taskENTER_CRITICAL();           //进入临界区
	
	  /* 创建modbusQueue */
  modbusQueue = xQueueCreate((UBaseType_t ) modbusQueueLen,          /* 消息队列的长度 */
                            (UBaseType_t )  modbusQueueSize);     /* 消息的大小 */
  if(NULL != modbusQueue)
    printf("创建Test_Queue消息队列成功!\r\n");
  
  /* 创建LED_Task任务 */
  xReturn = xTaskCreate((TaskFunction_t )LED1_Task, /* 任务入口函数 */
                        (const char*    )"LED1_Task",/* 任务名字 */
                        (uint16_t       )256,   /* 任务栈大小 */
                        (void*          )NULL,	/* 任务入口函数参数 */
                        (UBaseType_t    )2,	    /* 任务的优先级 */
                        (TaskHandle_t*  )&LED1_Task_Handle);/* 任务控制块指针 */
  if(pdPASS == xReturn)
    printf("创建LED1_Task任务成功!\r\n");
  

	

	
	/* 创建CPU_Task任务 */
  xReturn = xTaskCreate((TaskFunction_t )CPU_Task, /* 任务入口函数 */
                        (const char*    )"CPU_Task",/* 任务名字 */
                        (uint16_t       )256,   /* 任务栈大小 */
                        (void*          )NULL,	/* 任务入口函数参数 */
                        (UBaseType_t    )4,	    /* 任务的优先级 */
                        (TaskHandle_t*  )&CPU_Task_Handle);/* 任务控制块指针 */
  if(pdPASS == xReturn)
    printf("创建CPU_Task任务成功!\r\n");
	

	
	/* 创建readAdTask任务 */
  xReturn = xTaskCreate((TaskFunction_t )readAdTask, /* 任务入口函数 */
                        (const char*    )"readAdTask",/* 任务名字 */
                        (uint16_t       )256,   /* 任务栈大小 */
                        (void*          )NULL,	/* 任务入口函数参数 */
                        (UBaseType_t    )4,	    /* 任务的优先级 */
                        (TaskHandle_t*  )&readAdTask_Handle);/* 任务控制块指针 */
  if(pdPASS == xReturn)
    printf("创建readAdTask任务成功!\r\n");
	
	/* 创建modbusTask任务 */
  xReturn = xTaskCreate((TaskFunction_t )modbusReceiveTask, /* 任务入口函数 */
                        (const char*    )"modbusReceiveTask",/* 任务名字 */
                        (uint16_t       )256,   /* 任务栈大小 */
                        (void*          )NULL,	/* 任务入口函数参数 */
                        (UBaseType_t    )4,	    /* 任务的优先级 */
                        (TaskHandle_t*  )&modbusReceiveTask_Handle);/* 任务控制块指针 */
  if(pdPASS == xReturn)
    printf("创建modbusReceiveTask任务成功!\r\n");
  
  vTaskDelete(AppTaskCreate_Handle); //删除AppTaskCreate任务
  
  taskEXIT_CRITICAL();            //退出临界区
}



u8 data[10],data1[10],flag;


int main(void)
{
	double xReturn = pdPASS;/* 定义一个创建信息返回值，默认为pdPASS */
	
	initCpu();
	
//	iic1Read(data , 0 , 10);
	
//	while(1)
//	{
//		if(flag == 1)
//		{
////			iic1Write(data1 , 0, 10);
//			flag = 0;
//		}
//	}
	
	 /* 创建AppTaskCreate任务 */
  xReturn = xTaskCreate((TaskFunction_t )AppTaskCreate,  /* 任务入口函数 */
                        (const char*    )"AppTaskCreate",/* 任务名字 */
                        (uint16_t       )512,  /* 任务栈大小 */
                        (void*          )NULL,/* 任务入口函数参数 */
                        (UBaseType_t    )1, /* 任务的优先级 */
                        (TaskHandle_t*  )&AppTaskCreate_Handle);/* 任务控制块指针 */ 
												
	  /* 启动任务调度 */           
  if(pdPASS == xReturn)
    vTaskStartScheduler();   /* 启动任务，开启调度 */
  else
    return -1; 											
	

	while (1) {
			
	}
}



