// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Variable CPU clock on the 144 MHz profile (STM32_CPU_DYNAMIC): 72 MHz while nothing needs more, 144 MHz while
// someone holds it (hal_cpu_hold: the M17 voice codec). Only the AHB prescaler moves. The PLL stays put, so USB
// (PLLQ 48 MHz) and the I2S audio (PLLI2S) never notice. The APB dividers move with it so PCLK1 stays 36 MHz and
// PCLK2 72 MHz at both speeds: UART, SPI and I2C keep their baud rates and the APB1 timers (TIM6: the sample tap)
// keep 72 MHz. The 144 profile's /4 and /2 at full speed become /2 and /1 at half speed, which is exactly the 72 MHz
// profile's bus layout (clock_math.h). What does follow the core clock is fixed up here: the SysTick reload (the
// FreeRTOS tick), the microsecond count (time.c folds the cycles at the old rate first) and the HR_C6000 bus delays
// (hrc_bus.c reads stm32_cpu_fast). No APB2 timer runs on the boards that build this.
#include "platform.h"
#if STM32_SYSCLK_MHZ == 144 && STM32_CPU_DYNAMIC
#include "hal_time.h"
#include "FreeRTOS.h"
#include "timers.h"

void stm32_time_rebase(void);	// time.c

volatile bool stm32_cpu_fast = true;	// start-up runs at the profile's 144 MHz
static volatile uint32_t hold_until;
static uint32_t switches;

static void apply(bool fast)
{
	uint32_t primask = __get_PRIMASK();
	__disable_irq();
	if (fast != stm32_cpu_fast) {
		stm32_time_rebase();	// the cycles so far count at the old rate
		uint32_t cfgr = RCC->CFGR;
		if (fast) {
			// Buses down first (HCLK still 72: PCLK1 18, PCLK2 36), then HCLK up: never above a bus limit
			cfgr = (cfgr & ~(RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2)) | RCC_CFGR_PPRE1_DIV4 | RCC_CFGR_PPRE2_DIV2;
			RCC->CFGR = cfgr;
			cfgr = (cfgr & ~RCC_CFGR_HPRE) | RCC_CFGR_HPRE_DIV1;
			RCC->CFGR = cfgr;
		} else {
			// HCLK down first (PCLK1 18, PCLK2 36 for a moment), then the buses back to 36 and 72
			cfgr = (cfgr & ~RCC_CFGR_HPRE) | RCC_CFGR_HPRE_DIV2;
			RCC->CFGR = cfgr;
			cfgr = (cfgr & ~(RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2)) | RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_PPRE2_DIV1;
			RCC->CFGR = cfgr;
		}
		__DSB();
		SystemCoreClockUpdate();
		SysTick->LOAD = SystemCoreClock / configTICK_RATE_HZ - 1u;
		SysTick->VAL = 0u;
		stm32_cpu_fast = fast;
		switches++;
	}
	__set_PRIMASK(primask);
}

void hal_cpu_hold(uint32_t ms)
{
	uint32_t until = hal_millis() + ms;
	if ((int32_t)(until - hold_until) > 0) {
		hold_until = until;
	}
	if (!stm32_cpu_fast) {
		apply(true);
	}
}

uint32_t stm32_cpu_switches(void)
{
	return switches;
}

static void poll(TimerHandle_t t)
{
	(void)t;
	if (stm32_cpu_fast && (int32_t)(hal_millis() - hold_until) >= 0) {
		apply(false);
	}
}

// Called once before the scheduler starts: start-up keeps 144 MHz for its first 5 s, then the timer drops it
void stm32_cpu_speed_start(void)
{
	hold_until = hal_millis() + 5000u;
	TimerHandle_t t = xTimerCreate("cpu", pdMS_TO_TICKS(250), pdTRUE, NULL, poll);
	if (t != NULL) {
		xTimerStart(t, 0);
	}
}
#endif
