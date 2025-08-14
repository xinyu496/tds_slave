#ifndef _DATACONFIG_H
#define _DATACONFIG_H

#include "stm32f10x.h"



//modbus结构体
typedef struct
{
	u8 r_buff[600];        //接收数据
	u8 t_buff[600];        //发送数据
	u16 len;				       //指令长度
	u16 crc;							 //校验
	u16 flag;							 //接收完成标志位 裸机用 
	u8 slave_addr;				 //从机地址
	u8 master_addr;        //主机地址
	u8 cmd;								 //操作码
	u16 regisiter_num;		 //寄存器数量
	u16 regisiter_head;		 //寄存器头指针
	u16 error_num;
}rx_struct;


typedef union 
{
	float f;
	u8 u[4];
}f_u;


#endif




