/*
hud_sprite_set.h - the sprite lists of the HUD: sprites/hud.json and sprites/weapon_*.json
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "config_file.h"

struct HudSpriteEntry
{
	std::string	name;	// "crosshair", "number_0" ...
	std::string	sprite;	// in sprites/, without extension
	int		res;	// 320 or 640
	int		x, y, width, height;
};

// { "640": { "crosshair": [ "crosshairs", x, y, width, height ] } }
bool ReadHudSprites( std::string_view text, std::string_view fileName, std::vector<HudSpriteEntry> &list, config::ErrorList &errors );
