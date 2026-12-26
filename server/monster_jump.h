/*
monster_jump.h - "jumping" of an entity template
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once

#include <optional>
#include <string>

struct monster_jump_t
{
	float				maxDistance = 360.0f;
	float				maxHeight = 160.0f;
	std::optional<int>		animationEvent;	// the monster leaves the ground at this event
	std::optional<float>		startFraction;	// or after this part of the sequence
	std::optional<std::string>	startSequence, upSequence, downSequence;
};
