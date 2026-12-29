/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

// key "action" of game_objective and the first byte of the message "Objective"
enum objective_state_t
{
	OBJECTIVE_OPEN = 0,
	OBJECTIVE_DONE,
	OBJECTIVE_FAILED,
	OBJECTIVE_REMOVED,
};

#define MAX_OBJECTIVES		8
