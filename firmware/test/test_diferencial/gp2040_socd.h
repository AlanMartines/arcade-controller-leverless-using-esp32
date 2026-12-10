// SPDX-FileCopyrightText: 2024 OpenStickCommunity (gp2040-ce.info)
// SPDX-FileCopyrightText: 2021 Jason Skuby (mytechtoybox.com)
// SPDX-License-Identifier: MIT
//
// Cópia FIXADA de runSOCDCleaner / runSOCDCleanerPerAxis / cleanSOCDAxis do
// GP2040-CE, só para o teste diferencial (firmware/test/test_diferencial).
// Não entra no firmware.
//   origem: https://github.com/OpenStickCommunity/GP2040-CE
//   arquivo: src/gamepad/GamepadState.cpp (e os enums de proto/enums.proto e
//            headers/gamepad/GamepadEnums.h)
//   commit: 8d1d58a56f28c4009c78b92fa98048a19efd8521 (2026-12-09)
// Mudanças: só o necessário para compilar fora do projeto deles — enums
// declarados aqui, tudo num namespace, e gp2040Reset() para zerar o estado
// (lastUD/lastLR, que lá são `static` de arquivo) entre as sequências.
// A lógica das funções está igual à do commit acima.
//
// MIT License
//
// Copyright (c) 2024 OpenStickCommunity (gp2040-ce.info)
// Copyright (c) 2021 Jason Skuby (mytechtoybox.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
#pragma once

#include <stdint.h>

namespace gp2040 {

#define GAMEPAD_MASK_UP    (1U << 0)
#define GAMEPAD_MASK_DOWN  (1U << 1)
#define GAMEPAD_MASK_LEFT  (1U << 2)
#define GAMEPAD_MASK_RIGHT (1U << 3)

typedef enum {
	DIRECTION_NONE,
	DIRECTION_UP,
	DIRECTION_DOWN,
	DIRECTION_LEFT,
	DIRECTION_RIGHT
} DpadDirection;

typedef enum {
	SOCD_MODE_UP_PRIORITY = 0,
	SOCD_MODE_NEUTRAL = 1,
	SOCD_MODE_SECOND_INPUT_PRIORITY = 2,
	SOCD_MODE_FIRST_INPUT_PRIORITY = 3,
	SOCD_MODE_BYPASS = 4,
} SOCDMode;

typedef enum {
	SOCD_AXIS_MODE_NEUTRAL = 0,
	SOCD_AXIS_MODE_LAST_WIN = 1,
	SOCD_AXIS_MODE_FIRST_WIN = 2,
	SOCD_AXIS_MODE_OFF = 3,
	SOCD_AXIS_MODE_UP_PRIORITY = 4,
} SOCDAxisMode;

static DpadDirection lastUD = DIRECTION_NONE;
static DpadDirection lastLR = DIRECTION_NONE;

inline void gp2040Reset() {
	lastUD = DIRECTION_NONE;
	lastLR = DIRECTION_NONE;
}

static uint8_t cleanSOCDAxis(SOCDAxisMode mode, uint8_t dpad, uint8_t maskA, uint8_t maskB,
	DpadDirection dirA, DpadDirection dirB, DpadDirection& last)
{
	const bool pressedA = dpad & maskA;
	const bool pressedB = dpad & maskB;

	if (pressedA && pressedB)
	{
		if (mode == SOCD_AXIS_MODE_OFF)
			return maskA | maskB;
		else if (mode == SOCD_AXIS_MODE_UP_PRIORITY)
		{
			last = dirA;
			return maskA;
		}
		else if (mode == SOCD_AXIS_MODE_LAST_WIN && last != DIRECTION_NONE)
			return (last == dirA) ? maskB : maskA;
		else if (mode == SOCD_AXIS_MODE_FIRST_WIN && last != DIRECTION_NONE)
			return (last == dirA) ? maskA : maskB;

		last = DIRECTION_NONE;
		return 0;
	}

	if (pressedA)
	{
		last = dirA;
		return maskA;
	}

	if (pressedB)
	{
		last = dirB;
		return maskB;
	}

	last = DIRECTION_NONE;
	return 0;
}

inline uint8_t runSOCDCleanerPerAxis(SOCDAxisMode upDownMode, SOCDAxisMode leftRightMode, uint8_t dpad)
{
	if (leftRightMode == SOCD_AXIS_MODE_UP_PRIORITY) leftRightMode = SOCD_AXIS_MODE_NEUTRAL;

	return cleanSOCDAxis(upDownMode, dpad, GAMEPAD_MASK_UP, GAMEPAD_MASK_DOWN,
			DIRECTION_UP, DIRECTION_DOWN, lastUD)
		| cleanSOCDAxis(leftRightMode, dpad, GAMEPAD_MASK_LEFT, GAMEPAD_MASK_RIGHT,
			DIRECTION_LEFT, DIRECTION_RIGHT, lastLR);
}

inline uint8_t runSOCDCleaner(SOCDMode mode, uint8_t dpad)
{
	if (mode == SOCD_MODE_BYPASS) {
		return dpad;
	}

	switch (mode)
	{
		case SOCD_MODE_UP_PRIORITY:
			return runSOCDCleanerPerAxis(SOCD_AXIS_MODE_UP_PRIORITY, SOCD_AXIS_MODE_NEUTRAL, dpad);
		case SOCD_MODE_SECOND_INPUT_PRIORITY:
			return runSOCDCleanerPerAxis(SOCD_AXIS_MODE_LAST_WIN, SOCD_AXIS_MODE_LAST_WIN, dpad);
		case SOCD_MODE_FIRST_INPUT_PRIORITY:
			return runSOCDCleanerPerAxis(SOCD_AXIS_MODE_FIRST_WIN, SOCD_AXIS_MODE_FIRST_WIN, dpad);
		default:
			return runSOCDCleanerPerAxis(SOCD_AXIS_MODE_NEUTRAL, SOCD_AXIS_MODE_NEUTRAL, dpad);
	}
}

#undef GAMEPAD_MASK_UP
#undef GAMEPAD_MASK_DOWN
#undef GAMEPAD_MASK_LEFT
#undef GAMEPAD_MASK_RIGHT

}  // namespace gp2040
