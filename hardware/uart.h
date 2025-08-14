#ifndef _UART_H
#define _UART_H

#include "stm32f10x.h"
#include <stdio.h>
#include "include.h"

void USART_Config(void);










void Usart_SendArray( USART_TypeDef * pUSARTx, uint8_t *array, uint16_t num);



#endif





