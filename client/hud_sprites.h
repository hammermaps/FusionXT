/*
hud_sprites.h - loading of the sprite lists of the HUD
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

// The sprites of sprites/<name>.json, NULL if there is no such file. The list stays valid, a file is read once.
client_sprite_t *HudSprites_Get( const char *name, int *count );
