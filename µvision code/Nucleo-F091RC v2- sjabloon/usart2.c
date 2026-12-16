#include "stm32f091xc.h"
#include "usart2.h"
#include "stdio.h"
#include "stdbool.h"

void InitUsart2(uint32_t baudRate)
{
	// Clock voor GPIOA inschakelen.
	RCC->AHBENR = RCC->AHBENR | RCC_AHBENR_GPIOAEN;
	
	// Pinnen van de USART2 instellen als alternate function.	
	// PA2 => TX-pin
	GPIOA->MODER = (GPIOA->MODER & ~GPIO_MODER_MODER2) | GPIO_MODER_MODER2_1;
	GPIOA->AFR[0] |= 0x00000100;

	// PA3 => RX-pin
	GPIOA->MODER = (GPIOA->MODER & ~GPIO_MODER_MODER3) | GPIO_MODER_MODER3_1;
	GPIOA->AFR[0] |= 0x00001000;
		
	// Usart module van een klok voorzien
	RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
	
	// Baudrate zetten
	USART2->BRR = 48000000/baudRate;
	
	// Reception overrun disable.
	USART2->CR3 |= USART_CR3_OVRDIS;
	
	// USART inschakelen
	USART2->CR1 |= USART_CR1_UE;
	
	// Transmitter én Receiver inschakelen (zodat WPF ook commando's kan sturen)
	USART2->CR1 |= USART_CR1_TE | USART_CR1_RE;
}

bool Usart2CharAvailable(void)
{
	return ((USART2->ISR & USART_ISR_RXNE) == USART_ISR_RXNE);
}

char Usart2GetChar(void)
{
	return (char)(USART2->RDR);
}

// Eerste manier om tekst over USART2 te versturen.
void StringToUsart2(char* string)
{
	uint8_t indexer = 0;
	
	while(string[indexer] != 0)
	{
		USART2->TDR = (uint8_t)string[indexer++];
		while((USART2->ISR & USART_ISR_TC) != USART_ISR_TC);
	}
}

// Tweede manier om tekst over USART2 te versturen.
int fputc(int ch, FILE *f)
{
	USART2->TDR = (uint8_t)ch;
	while((USART2->ISR & USART_ISR_TC) != USART_ISR_TC)
	;		
  
	return ch;
}