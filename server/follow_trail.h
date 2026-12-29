/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

class CBasePlayer;

// The way of a player: where he stood, ducked and jumped. Followers who have
// lost him walk it.
void AI_RecordTrail( CBasePlayer *player );
