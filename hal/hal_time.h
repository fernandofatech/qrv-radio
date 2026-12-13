// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Time: a millisecond clock that works before and after the RTOS starts
#ifndef HAL_TIME_H
#define HAL_TIME_H

#include <stdint.h>

uint32_t hal_millis(void);
// Microseconds, wraps every 71 minutes: for timing inside a millisecond
uint32_t hal_micros(void);
// Platform cycle counter: CPU cycles, or a fixed-rate timer on a platform without a cycle counter (its time.c says
// which). Use an unsigned difference to measure across a wrap.
uint32_t hal_cycles(void);

// Keep the CPU at its full clock for at least ms more: platforms with a variable clock switch up now and back
// down once nobody has asked for a while (platform/stm32f4/cpu_speed.c). Elsewhere it does nothing
#if defined(STM32_CPU_DYNAMIC) && STM32_CPU_DYNAMIC
void hal_cpu_hold(uint32_t ms);
#else
static inline void hal_cpu_hold(uint32_t ms)
{
	(void)ms;
}
#endif
// Sleeps the calling task once the RTOS runs; busy-waits before that
void hal_delay_ms(uint32_t ms);
// Always a busy wait
void hal_delay_us(uint32_t us);

#endif
