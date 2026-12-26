/*
gl_energywave.cpp - the wall of energy of env_energywave

A shell which grows from its centre, drawn with a strip of the wave (gfx/effects/energywave_wall.png,
crest at the top, seamless around) and a ring on the floor. The textures give the shape in green
and the glow in red, so the wave takes any colour.
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "gl_common.h"
#include "gl_local.h"
#include "gl_energywave.h"
#include "gl_effect_lights.h"
#include "const.h"
#include "pm_defs.h"
#include "event_api.h"

static constexpr int MAX_WAVES = 8;
static constexpr int AROUND = 48;	// quads around
static constexpr int REPEATS = 3;	// of the strip around
static constexpr int BANDS = 6;		// from the floor to the top of the sphere
static constexpr float FADE_TIME = 0.6f;	// after it reached its radius

struct energywave_t
{
	Vector	origin;
	Vector	color;
	float	radius = 0.0f;
	float	speed = 1.0f;
	float	height = 0.0f;
	float	start = -1.0f;	// no wave
	float	floor = 0.0f;
	bool	grounded = false;
};

static energywave_t g_waves[MAX_WAVES];

void EnergyWave_Clear( void )
{
	for( energywave_t &wave : g_waves )
		wave.start = -1.0f;
}

static bool Running( const energywave_t &wave, float time )
{
	return wave.start >= 0.0f && time >= wave.start && time - wave.start < wave.radius / wave.speed + FADE_TIME;
}

// front of the wave and its strength
static float Front( const energywave_t &wave, float time, float &strength )
{
	const float reach = wave.speed * ( time - wave.start );
	const float over = ( reach - wave.radius ) / wave.speed;	// seconds past the end
	strength = bound( 0.0f, ( time - wave.start ) * 12.0f, 1.0f ) * bound( 0.0f, 1.0f - over / FADE_TIME, 1.0f );
	// it goes on a little while it fades
	return Q_min( reach, wave.radius + over * wave.speed * 0.15f );
}

void EnergyWave_Start( const Vector &origin, float radius, float speed, float height, const Vector &color )
{
	const float time = GET_CLIENT_TIME();
	energywave_t *slot = &g_waves[0];
	for( energywave_t &wave : g_waves )
	{
		if( !Running( wave, time ))
			slot = &wave;
		else if( Running( *slot, time ) && wave.start < slot->start )
			slot = &wave;
	}

	slot->origin = origin;
	slot->color = color / 255.0f;
	slot->radius = Q_max( radius, 16.0f );
	slot->speed = Q_max( speed, 16.0f );
	slot->height = height;
	slot->start = time;

	pmtrace_t ground;
	const Vector below = origin - Vector( 0.0f, 0.0f, 256.0f );
	gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
	gEngfuncs.pEventAPI->EV_PlayerTrace( (float *)&origin, (float *)&below, PM_WORLD_ONLY, -1, &ground );
	slot->grounded = ground.fraction < 1.0f;
	slot->floor = ground.endpos[2];
}

void EnergyWave_AddLights( void )
{
	const float time = GET_CLIENT_TIME();

	for( int i = 0; i < MAX_WAVES; i++ )
	{
		const energywave_t &wave = g_waves[i];
		if( !Running( wave, time ))
			continue;

		float strength;
		const float front = Front( wave, time, strength );
		const Vector color = wave.color * ( 3.0f * strength );
		EffectLights_AddLight( 0x20000000 + i, wave.origin + Vector( 0.0f, 0.0f, 32.0f ), Q_min( front + 200.0f, 1200.0f ), color );
	}
}

static void AddQuad( const Vector (&points)[4], const float (&uv)[4], float age, const Vector4D &color, TextureHandle texture )
{
	particle_quad_t quad;
	Vector absmin, absmax;
	ClearBounds( absmin, absmax );
	for( int i = 0; i < 4; i++ )
	{
		VectorCopy( points[i], quad.verts[i] );
		AddPointToBounds( points[i], absmin, absmax );
	}
	memcpy( quad.uv, uv, sizeof( quad.uv ));
	quad.shape = PARTICLE_ENERGY;
	quad.age = age;
	quad.seed = 0.0f;
	quad.soft = 24.0f;

	CTransEntry entry;
	entry.SetRenderParticle( quad, color, texture, kRenderTransAdd );
	entry.ComputeViewDistance( absmin, absmax );
	RI->frame.trans_list.AddToTail( entry );
}

// a ring of quads between two rows of a shell; v: place in the strip, 0 is the crest
static void AddBand( const Vector &center, float radius0, float z0, float v0, float radius1, float z1, float v1,
	float turn, float age, const Vector4D &color, TextureHandle texture )
{
	const int perRepeat = AROUND / REPEATS + 1;
	const int around = perRepeat * REPEATS;

	for( int i = 0; i < around; i++ )
	{
		const float a0 = turn + i * M_PI * 2.0f / around;
		const float a1 = turn + ( i + 1 ) * M_PI * 2.0f / around;
		const Vector d0( cosf( a0 ), sinf( a0 ), 0.0f ), d1( cosf( a1 ), sinf( a1 ), 0.0f );
		const Vector points[4] =
		{
			center + d0 * radius0 + Vector( 0.0f, 0.0f, z0 ),
			center + d0 * radius1 + Vector( 0.0f, 0.0f, z1 ),
			center + d1 * radius1 + Vector( 0.0f, 0.0f, z1 ),
			center + d1 * radius0 + Vector( 0.0f, 0.0f, z0 ),
		};
		const float u = (float)( i % perRepeat ) / perRepeat;
		// bottom left, top left, top right, bottom right as the corners come
		const float uv[4] = { u, v0, u + 1.0f / perRepeat, v1 };
		AddQuad( points, uv, age, color, texture );
	}
}

void EnergyWave_AddToDrawList( void )
{
	static TextureHandle wallTexture, ringTexture;
	const float time = GET_CLIENT_TIME();

	for( const energywave_t &wave : g_waves )
	{
		if( !Running( wave, time ))
			continue;

		if( !wallTexture.Initialized( ))
		{
			wallTexture = LOAD_TEXTURE( "gfx/effects/energywave_wall.png", NULL, 0, 0 );
			ringTexture = LOAD_TEXTURE( "gfx/effects/energywave_ring.png", NULL, 0, TF_CLAMP );
			if( !wallTexture.Initialized() || !ringTexture.Initialized( ))
				return;
		}

		float strength;
		const float front = Front( wave, time, strength );
		const float age = time - wave.start;
		if( strength <= 0.0f || front <= 1.0f )
			continue;

		// two shells: the bright front and a weaker one behind it, like a wall of water
		for( int shell = 0; shell < 2; shell++ )
		{
			const float radius = front * ( shell ? 0.9f : 1.0f );
			const float alpha = strength * ( shell ? 0.2f : 0.55f );
			const Vector4D color( wave.color.x, wave.color.y, wave.color.z, alpha );
			const float turn = age * ( shell ? -0.35f : 0.2f );

			if( wave.height > 0.0f )
			{
				AddBand( wave.origin, radius, -8.0f, 1.0f, radius, wave.height * ( shell ? 0.8f : 1.0f ), 0.0f, turn, age, color, wallTexture );
				continue;
			}

			// a sphere: the crest runs along its middle, the wave fades towards the poles
			for( int band = -BANDS; band < BANDS; band++ )
			{
				const float low = M_PI * 0.5f * band / BANDS;
				const float high = M_PI * 0.5f * ( band + 1 ) / BANDS;
				const float away = Q_min( abs( band ), abs( band + 1 )) / (float)BANDS;
				const Vector4D shade( color.x, color.y, color.z, color.w * ( 1.0f - 0.7f * away ));
				// the place in the strip: its crest at the equator, the streaks towards the poles
				const auto place = []( int row ) { return 0.3f + 0.7f * abs( row ) / BANDS; };
				AddBand( wave.origin, radius * cosf( low ), radius * sinf( low ), place( band ),
					radius * cosf( high ), radius * sinf( high ), place( band + 1 ), turn + band * 0.3f, age, shade, wallTexture );
			}
		}

		if( wave.grounded )
		{
			// the outer edge of the picture sits on the front
			const float size = front * 1.06f;
			const Vector center( wave.origin.x, wave.origin.y, wave.floor + 3.0f );
			const Vector points[4] =
			{
				center + Vector( -size, -size, 0.0f ), center + Vector( -size, size, 0.0f ),
				center + Vector( size, size, 0.0f ), center + Vector( size, -size, 0.0f ),
			};
			const float uv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
			AddQuad( points, uv, age, Vector4D( wave.color.x, wave.color.y, wave.color.z, strength * 0.8f ), ringTexture );
		}
	}
}
