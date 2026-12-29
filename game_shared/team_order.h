/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

// what a teammate has been told, the number goes with the command "team_order"
enum team_order_t
{
	ORDER_FOLLOW = 0,
	ORDER_WAIT,
	ORDER_MOVE,
	ORDER_COVER,
	ORDER_COUNT,
};
