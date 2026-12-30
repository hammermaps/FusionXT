/*
hud_notice.h - messages of the game in the box of the radio calls
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once

class CBasePlayer;

enum class notice_t { Info, Warning, Danger };

// title and text are looked up in messages.<language>.json
void UTIL_HudNotice( CBasePlayer *pPlayer, notice_t kind, const char *title, const char *text );
