// Basiscode voor het starten van eender welk project op een Nucleo-F091RC met Nucleo Extension Shield V2.
//
// OPM:
//	- via 'Project -> Manage -> Select software packs' kies je bij Keil::STM32F0xx_DFP voor versie 2.0.0.
//	- via 'Options for Target -> C/C++' zet je de compiler op C11, optimizations op O0 en warnings op AC5-like.
// 
// Versie: 20260129

#include "stm32f091xc.h"
#include "stdio.h"
#include "stdbool.h"
#include "stdlib.h"
#include "string.h"
#include "leds.h"
#include "buttons.h"
#include "usart2.h"
#include "ad.h"
#include "main.h"

#define GRENS_SNEL_MS   220
#define GRENS_MATIG_MS  350

// Variabelen aanmaken. 
// OPM: het keyword 'static', zorgt ervoor dat de variabele enkel binnen dit bestand gebruikt kan worden.
static volatile uint32_t ticks = 0;
static char rxBuffer[32];
static uint8_t rxIndex = 0;

static bool KnopIngedrukt(void);
static void WachtOpLoslaten(void);
static void AllesUit(void);
static char LeesSerieelCommando(void);

// Entry point.
int main(void)
{
	char tekstBuffer[64];
	uint32_t startTijd = 0;
	uint32_t reactieTijd = 0;
	uint32_t willekeurigeWacht = 0;
	bool valseStart = false;
	bool afgebroken = false;

	// Initialisaties.
	SystemClock_Config();
	InitButtons();
	InitLeds();
	InitUsart2(9600);
	InitAd();

	// LED's testen.
	for (uint8_t i = 1; i <= 8; i++)
	{
		SetLed(i);
		WaitForMs(80);
	}
	WaitForMs(250);
	AllesUit();

	srand(GetAdValue() + ticks);
	StringToUsart2("BOOT\r\n");

	// Oneindige lus starten.
	while (1)
	{
		StringToUsart2("READY\r\n");

		bool gestartViaKnop = false;
		bool gestartViaPc = false;

		while (!gestartViaKnop && !gestartViaPc)
		{
			srand(ticks ^ GetAdValue());

			if (KnopIngedrukt())
			{
				gestartViaKnop = true;
			}
			else
			{
				char cmd = LeesSerieelCommando();
				if (cmd == 'S')
				{
					gestartViaPc = true;
				}
				else if (cmd == 'P')
				{
					ByteToLeds(0xFF);
					StringToUsart2("CHECK_WAIT\r\n");

					while (!KnopIngedrukt())
					{
						if (LeesSerieelCommando() == 'R')
						{
							AllesUit();
							StringToUsart2("ABORTED\r\n");
							break;
						}
					}

					if (KnopIngedrukt())
					{
						WaitForMs(20);
						WachtOpLoslaten();
						AllesUit();
						StringToUsart2("CHECK_OK\r\n");
					}
				}
				else if (cmd == 'R')
				{
					AllesUit();
					StringToUsart2("READY\r\n");
				}
			}
		}

		if (gestartViaKnop)
		{
			WaitForMs(20);
			WachtOpLoslaten();
		}

		AllesUit();
		valseStart = false;
		afgebroken = false;

		StringToUsart2("ARMED\r\n");
		WaitForMs(500);

		for (uint8_t licht = 1; licht <= 5; licht++)
		{
			SetLed(licht);
			sprintf(tekstBuffer, "LIGHT:%u\r\n", licht);
			StringToUsart2(tekstBuffer);

			uint32_t stapStart = ticks;
			while ((ticks - stapStart) < 1000)
			{
				if (KnopIngedrukt())
				{
					valseStart = true;
					break;
				}
				if (LeesSerieelCommando() == 'R')
				{
					afgebroken = true;
					break;
				}
			}

			if (valseStart || afgebroken)
				break;
		}

		if (!valseStart && !afgebroken)
		{
			willekeurigeWacht = 1000 + (rand() % 2501);
			uint32_t wachtStart = ticks;

			while ((ticks - wachtStart) < willekeurigeWacht)
			{
				if (KnopIngedrukt())
				{
					valseStart = true;
					break;
				}
				if (LeesSerieelCommando() == 'R')
				{
					afgebroken = true;
					break;
				}
			}
		}

		if (afgebroken)
		{
			AllesUit();
			StringToUsart2("ABORTED\r\n");
		}
		else if (valseStart)
		{
			AllesUit();
			StringToUsart2("FALSE_START\r\n");

			for (uint8_t k = 0; k < 3; k++)
			{
				SetLed(6);
				WaitForMs(150);
				ClearLed(6);
				WaitForMs(150);
			}

			WachtOpLoslaten();
		}
		else
		{
			for (uint8_t licht = 1; licht <= 5; licht++)
			{
				ClearLed(licht);
			}
			startTijd = ticks;
			StringToUsart2("OUT\r\n");

			while (!KnopIngedrukt())
			{
				if (LeesSerieelCommando() == 'R')
				{
					afgebroken = true;
					break;
				}
			}

			if (afgebroken)
			{
				AllesUit();
				StringToUsart2("ABORTED\r\n");
			}
			else
			{
				reactieTijd = ticks - startTijd;
				WaitForMs(20);

				if (reactieTijd < GRENS_SNEL_MS)
				{
					SetLed(8);
					sprintf(tekstBuffer, "RESULT:%lu:SNEL\r\n", reactieTijd);
				}
				else if (reactieTijd <= GRENS_MATIG_MS)
				{
					SetLed(7);
					sprintf(tekstBuffer, "RESULT:%lu:MATIG\r\n", reactieTijd);
				}
				else
				{
					SetLed(6);
					sprintf(tekstBuffer, "RESULT:%lu:TRAAG\r\n", reactieTijd);
				}

				StringToUsart2(tekstBuffer);
				WachtOpLoslaten();
			}
		}
	}

	// Terugkeren zonder fouten... (unreachable).
	return 0;
}

static char LeesSerieelCommando(void)
{
	while (Usart2CharAvailable())
	{
		char c = Usart2GetChar();

		if (c == '\r' || c == '\n')
		{
			if (rxIndex > 0)
			{
				rxBuffer[rxIndex] = '\0';
				rxIndex = 0;

				if (strcmp(rxBuffer, "TEST") == 0 || strcmp(rxBuffer, "T") == 0)
					return 'S';
				if (strcmp(rxBuffer, "RESET") == 0 || strcmp(rxBuffer, "R") == 0)
					return 'R';
				if (strcmp(rxBuffer, "CHECK") == 0 || strcmp(rxBuffer, "C") == 0)
					return 'P';
			}
		}
		else if (rxIndex < (sizeof(rxBuffer) - 1))
		{
			rxBuffer[rxIndex++] = c;
		}
	}
	return 0;
}

static bool KnopIngedrukt(void)
{
	return (SW1Active() || UserButtonActive());
}

static void WachtOpLoslaten(void)
{
	while (KnopIngedrukt());
	WaitForMs(20);
}

static void AllesUit(void)
{
	ByteToLeds(0);
}

// Handler die iedere 1ms afloopt. Ingesteld met SystemCoreClockUpdate() en SysTick_Config().
void SysTick_Handler(void)
{
	ticks++;
}

// Wachtfunctie via de SysTick.
void WaitForMs(uint32_t timespan)
{
	uint32_t startTime = ticks;
	while ((ticks - startTime) < timespan);
}

// Klokken instellen. Deze functie niet wijzigen, tenzij je goed weet wat je doet.
void SystemClock_Config(void)
{
	RCC->CR |= RCC_CR_HSITRIM_4;														// HSITRIM op 16 zetten, dit is standaard (ook na reset).
	RCC->CR  |= RCC_CR_HSION;																// Internal high speed oscillator enable (8MHz)
	while((RCC->CR & RCC_CR_HSIRDY) == 0);									// Wacht tot HSI zeker ingeschakeld is
	
	RCC->CFGR &= ~RCC_CFGR_SW;															// System clock op HSI zetten (SWS is status geupdatet door hardware)	
	while((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI);	// Wachten to effectief HSI in actie is getreden
	
	RCC->CR &= ~RCC_CR_PLLON;																// Eerst PLL uitschakelen
	while((RCC->CR & RCC_CR_PLLRDY) != 0);									// Wacht tot PLL zeker uitgeschakeld is
	
	RCC->CFGR |= RCC_CFGR_PLLSRC_HSI_PREDIV;								// 01: HSI/PREDIV selected as PLL input clock
	RCC->CFGR2 |= RCC_CFGR2_PREDIV_DIV2;										// prediv = /2		=> 4MHz
	RCC->CFGR |= RCC_CFGR_PLLMUL12;													// PLL multiplied by 12 => 48MHz
	
	FLASH->ACR |= FLASH_ACR_LATENCY;												//  meer dan 24 MHz, dus latency op 1 (p 67)
	
	RCC->CR |= RCC_CR_PLLON;																// PLL inschakelen
	while((RCC->CR & RCC_CR_PLLRDY) == 0);									// Wacht tot PLL zeker ingeschakeld is

	RCC->CFGR |= RCC_CFGR_SW_PLL; 													// PLLCLK selecteren als SYSCLK (48MHz)
	while((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL);	// Wait until the PLL is switched on
		
	RCC->CFGR |= RCC_CFGR_HPRE_DIV1;												// SYSCLK niet meer delen, dus HCLK = 48MHz
	RCC->CFGR |= RCC_CFGR_PPRE_DIV1;												// HCLK niet meer delen, dus PCLK = 48MHz	
	
	SystemCoreClockUpdate();																// Nieuwe waarde van de core frequentie opslaan in SystemCoreClock variabele
	SysTick_Config(48000);																	// Interrupt genereren. Zie core_cm0.h, om na ieder 1ms een interrupt 
																													// te hebben op SysTick_Handler()
}