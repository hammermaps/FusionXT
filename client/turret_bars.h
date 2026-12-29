/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

struct cl_entity_s;

// the time bar over the turrets of an engineer (CF_LIFEBAR)
void TurretBars_Add( const cl_entity_s *ent );
void TurretBars_Draw( void );
