/*
gl_effect_lights.h - light of glowing sprites, models and beams (scripts/effect_lights.json)
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

struct cl_entity_s;

// colors of the lights of the engine (0 - 255) are as bright as env_dlight
static constexpr float ENGINE_LIGHT_SCALE = 2.0f / 255.0f;

const struct water_blast_t &EffectLights_WaterBlast( void );
bool EffectLights_Enabled( void );
void EffectLights_Init( void );		// registers the commands
void EffectLights_NewMap( void );
bool EffectLights_AddEntity( const cl_entity_s *entity );	// true: its sprite is replaced by an explosion effect
void EffectLights_AddBeamEntity( const cl_entity_s *beam );
// a light of another effect, only valid while EffectLights_Update runs
void EffectLights_AddLight( int key, const Vector &origin, float radius, const Vector &color, bool shadows, float importance = 100.0f );
void EffectLights_Update( void );	// puts the most important ones into tr.dlights
