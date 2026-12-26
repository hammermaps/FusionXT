/*
gl_energywave.cpp - the wall of energy of env_energywave

A rippling shell which grows from its centre with echoes behind it, drawn with a strip of the wave
(gfx/effects/energywave_wall.png, crest at the top, seamless around) flowing around it, a ring on the
floor, lightning from the centre, sparks, dust thrown up at its foot and a pillar of light. The
textures give the shape in green and the glow in red, so the wave takes any colour.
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
static constexpr int AROUND = 60;	// quads around, a multiple of REPEATS
static constexpr int REPEATS = 3;	// of the strip around
static constexpr int BANDS = 6;		// from the floor to the top of the sphere
static constexpr float FADE_TIME = 1.2f;	// after it reached its radius
static constexpr int ECHOES = 3;	// weaker waves which follow the front
static constexpr float ECHO_DELAY = 0.22f;
static constexpr int BOLTS = 11;
static constexpr int BOLT_PARTS = 16;
static constexpr int SPARKS = 90;
static constexpr int DUST = 56;
static constexpr float BOLT_LIFE = 0.09f;	// then lightning takes another way

struct energywave_t
{
	Vector	origin;
	Vector	color;
	float	radius = 0.0f;
	float	speed = 1.0f;
	float	height = 0.0f;
	float	opacity = 1.0f;
	float	column = 0.0f;	// height of the pillar, 0: none
	int	seed = 0;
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

void EnergyWave_Start( const Vector &origin, float radius, float speed, float height, const Vector &color, float opacity, float column )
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
	slot->opacity = bound( 0.0f, opacity, 1.0f );
	slot->column = column;
	slot->seed = RANDOM_LONG( 0, 9999 );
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
		// it flickers, and it flashes when it starts
		const float flash = 1.0f + 4.0f * bound( 0.0f, 1.0f - ( time - wave.start ) * 2.0f, 1.0f );
		const Vector color = wave.color * (( 3.0f + 0.8f * sinf( time * 37.0f ) * sinf( time * 13.0f )) * strength * flash );
		EffectLights_AddLight( 0x20000000 + i, wave.origin + Vector( 0.0f, 0.0f, 32.0f ), Q_min( front + 300.0f, 2500.0f ), color );
	}
}

// 0 - 1, always the same for one wave and number
static float Random( const energywave_t &wave, int number )
{
	const float value = sinf(( wave.seed + number * 131 ) * 12.9898f ) * 43758.5453f;
	return value - floorf( value );
}

static void AddPoints( const Vector (&points)[4], const float (&uv)[4], int shape, float age, float seed, float soft,
	const Vector4D &color, TextureHandle texture, int rendermode )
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
	quad.shape = shape;
	quad.age = age;
	quad.seed = seed;
	quad.soft = soft;

	CTransEntry entry;
	entry.SetRenderParticle( quad, color, texture, rendermode );
	entry.ComputeViewDistance( absmin, absmax );
	RI->frame.trans_list.AddToTail( entry );
}

// a glowing or smoky round spot facing the view
static void AddSpot( const Vector &origin, float size, float angle, int shape, float age, float seed, float soft, const Vector4D &color, int rendermode )
{
	const Vector left = GetVLeft() * size, up = GetVUp() * size;
	const float c = cosf( angle ), s = sinf( angle );
	const Vector points[4] =
	{
		origin + up * -c + left * -s,
		origin + up * s + left * -c,
		origin + up * c + left * s,
		origin + up * -s + left * c,
	};
	const float uv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
	AddPoints( points, uv, shape, age, seed, soft, color, tr.whiteTexture, rendermode );
}

// a strip between two points which turns to the view
static void AddRibbon( const Vector &from, const Vector &to, float width, const float (&uv)[4], int shape, float age,
	const Vector4D &color, TextureHandle texture )
{
	Vector side = CrossProduct( to - from, GetVieworg() - from );
	if( side.Length() < 0.01f )
		return;
	side = side.Normalize() * width;
	const Vector points[4] = { from - side, from + side, to + side, to - side };
	AddPoints( points, uv, shape, age, 0.0f, 8.0f, color, texture, kRenderTransAdd );
}

struct shell_t
{
	Vector	center;
	float	radius;
	float	height;		// of a wall, 0: a sphere
	float	scroll;		// of the strip around it
	float	ripple;		// how far it sways, part of the radius
	float	age;
	Vector4D	color;
};

// a point of the rippling shell: angle around, up -1 to 1 (a wall: 0 to 1)
static Vector ShellPoint( const shell_t &shell, float angle, float up )
{
	const float t = shell.age;
	const float swell = 1.0f + shell.ripple * ( sinf( angle * 5.0f - t * 7.0f + up * 4.0f )
		+ 0.6f * sinf( angle * 9.0f + t * 11.0f - up * 7.0f ));
	float radius = shell.radius * swell;
	float z;

	if( shell.height > 0.0f )
	{
		// the crest of a wall rises and falls
		const float tall = 1.0f + 0.25f * sinf( angle * 6.0f + t * 9.0f ) + 0.15f * sinf( angle * 11.0f - t * 6.0f );
		z = up <= 0.0f ? -8.0f : shell.height * up * tall;
	}
	else
	{
		z = radius * sinf( up * M_PI * 0.5f );
		radius *= cosf( up * M_PI * 0.5f );
	}
	return shell.center + Vector( cosf( angle ) * radius, sinf( angle ) * radius, z );
}

// a ring of quads between two rows of a shell; v: place in the strip, 0 is its top
static void AddBand( const shell_t &shell, float up0, float v0, float up1, float v1, float fade, TextureHandle texture )
{
	const int perRepeat = AROUND / REPEATS;
	const Vector4D color( shell.color.x, shell.color.y, shell.color.z, shell.color.w * fade );

	for( int i = 0; i < AROUND; i++ )
	{
		const float a0 = i * M_PI * 2.0f / AROUND;
		const float a1 = ( i + 1 ) * M_PI * 2.0f / AROUND;
		const Vector points[4] = { ShellPoint( shell, a0, up0 ), ShellPoint( shell, a0, up1 ), ShellPoint( shell, a1, up1 ), ShellPoint( shell, a1, up0 ) };
		// the strip repeats, so it can run around for as long as the wave lives
		const float u = shell.scroll + (float)i / perRepeat;
		const float uv[4] = { u, v0, u + 1.0f / perRepeat, v1 };
		AddPoints( points, uv, PARTICLE_ENERGY, shell.age, 0.0f, 48.0f, color, texture, kRenderTransAdd );
	}
}

static void AddShell( const shell_t &shell, TextureHandle texture )
{
	if( shell.height > 0.0f )
	{
		AddBand( shell, 0.0f, 1.0f, 0.5f, 0.55f, 1.0f, texture );
		AddBand( shell, 0.5f, 0.55f, 1.0f, 0.0f, 1.0f, texture );
		return;
	}

	// a sphere: the crest runs along its middle, the wave fades towards the poles
	for( int band = -BANDS; band < BANDS; band++ )
	{
		// the place in the strip: its crest at the equator, the streaks towards the poles
		const auto place = []( int row ) { return 0.3f + 0.7f * abs( row ) / BANDS; };
		const float away = Q_min( abs( band ), abs( band + 1 )) / (float)BANDS;
		AddBand( shell, (float)band / BANDS, place( band ), (float)( band + 1 ) / BANDS, place( band + 1 ), 1.0f - 0.75f * away, texture );
	}
}

static void AddGroundRing( const energywave_t &wave, float front, float turn, float lift, const Vector4D &color, float age, TextureHandle texture )
{
	// the outer edge of the picture sits on the front
	const float size = front * 1.06f;
	const Vector center( wave.origin.x, wave.origin.y, wave.floor + lift );
	const Vector forward( cosf( turn ) * size, sinf( turn ) * size, 0.0f ), right( -forward.y, forward.x, 0.0f );
	const Vector points[4] = { center - forward - right, center - forward + right, center + forward + right, center + forward - right };
	const float uv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
	AddPoints( points, uv, PARTICLE_ENERGY, age, 0.0f, 24.0f, color, texture, kRenderTransAdd );
}

// a jagged way of light, thinner towards its end
static void AddBolt( const energywave_t &wave, const Vector &from, const Vector &to, float width, int key, float age,
	const Vector4D &color, TextureHandle texture, int parts, bool branches )
{
	const float length = ( to - from ).Length();
	Vector last = from, drift = g_vecZero;

	for( int part = 1; part <= parts; part++ )
	{
		const float along = (float)part / parts;
		const int jag = key + part * 7;
		// it wanders off and finds its way back to the end
		drift += Vector( Random( wave, jag ) - 0.5f, Random( wave, jag + 1 ) - 0.5f, Random( wave, jag + 2 ) - 0.5f ) * ( length * 0.09f );
		const Vector next = from + ( to - from ) * along + drift * ( 4.0f * along * ( 1.0f - along ));

		// the crest of the strip laid along the way
		const float u = key * 0.013f + along;
		const float uv[4] = { u - 1.0f / parts, 0.22f, u, 0.4f };
		AddRibbon( last, next, width * ( 1.0f - 0.7f * along ), uv, PARTICLE_ENERGY, age, color, texture );

		if( branches && Random( wave, jag + 3 ) < 0.16f )
		{
			const Vector aside( Random( wave, jag + 4 ) - 0.5f, Random( wave, jag + 5 ) - 0.5f, Random( wave, jag + 6 ) - 0.3f );
			const Vector end = next + (( to - from ) * 0.25f + aside * ( length * 0.4f ));
			AddBolt( wave, next, end, width * 0.45f, jag * 3, age, color, texture, 5, false );
		}
		last = next;
	}
}

// lightning from the centre to the front, another way every moment
static void AddBolts( const energywave_t &wave, float front, float age, float strength, TextureHandle texture )
{
	const int beat = (int)( age / BOLT_LIFE );
	const float width = bound( 3.0f, front * 0.007f, 50.0f );
	const Vector4D color( wave.color.x, wave.color.y, wave.color.z, strength );

	for( int bolt = 0; bolt < BOLTS; bolt++ )
	{
		const int key = beat * 97 + bolt * 13;
		if( Random( wave, key ) < 0.3f )
			continue;

		const float yaw = Random( wave, key + 1 ) * M_PI * 2.0f;
		const float pitch = ( wave.height > 0.0f ? 0.08f : 0.45f ) * Random( wave, key + 2 ) * M_PI;
		const Vector end = wave.origin + Vector( cosf( yaw ) * cosf( pitch ), sinf( yaw ) * cosf( pitch ), sinf( pitch )) * front;
		AddBolt( wave, wave.origin, end, width, key, age, color, texture, BOLT_PARTS, true );
	}
}

// sparks which the front throws ahead and up
static void AddSparks( const energywave_t &wave, float front, float age, float strength )
{
	const float scale = bound( 1.0f, wave.radius / 800.0f, 8.0f );
	const Vector4D color( 0.5f + wave.color.x * 0.5f, 0.5f + wave.color.y * 0.5f, 0.5f + wave.color.z * 0.5f, strength );

	for( int i = 0; i < SPARKS; i++ )
	{
		const float cycle = age * ( 1.2f + Random( wave, i ) ) + Random( wave, i + 500 );
		const float life = cycle - floorf( cycle );
		const float yaw = Random( wave, i + 1000 ) * M_PI * 2.0f + floorf( cycle ) * 2.4f;
		const float pitch = Random( wave, i + 1500 ) * M_PI * ( wave.height > 0.0f ? 0.1f : 0.4f );
		const Vector out( cosf( yaw ) * cosf( pitch ), sinf( yaw ) * cosf( pitch ), sinf( pitch ));
		const Vector head = wave.origin + out * ( front * ( 0.95f + 0.2f * life )) + Vector( 0.0f, 0.0f, 90.0f * scale * life );
		const Vector tail = head - out * ( 40.0f * scale * ( 1.0f - life ));
		const float uv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
		AddRibbon( tail, head, 2.0f * scale, uv, PARTICLE_FLASH, age, Vector4D( color.x, color.y, color.z, color.w * ( 1.0f - life )), tr.whiteTexture );
	}
}

// the ground it runs over is thrown up
static void AddDust( const energywave_t &wave, float front, float age, float strength )
{
	const float size = bound( 24.0f, front * 0.13f, wave.radius * 0.11f );

	for( int i = 0; i < DUST; i++ )
	{
		const float yaw = ( i + Random( wave, i + 2000 )) * M_PI * 2.0f / DUST;
		const float back = 0.86f + 0.12f * Random( wave, i + 2100 );
		const float boil = 0.5f + 0.5f * sinf( age * 3.0f + i * 1.7f );
		Vector place = wave.origin + Vector( cosf( yaw ), sinf( yaw ), 0.0f ) * ( front * back );
		place.z = wave.floor + size * ( 0.35f + 0.35f * boil );
		// the light of the wave shines on it
		const Vector lit = Vector( 0.34f, 0.29f, 0.23f ) + wave.color * ( 0.3f * boil );
		AddSpot( place, size * ( 0.8f + 0.5f * boil ), age * 0.6f + i, PARTICLE_SMOKE, 0.3f, Random( wave, i + 2200 ), size,
			Vector4D( lit.x, lit.y, lit.z, 0.8f * Q_min( strength * 2.0f, 1.0f )), kRenderTransTexture );
	}
}

// the pillar of light over the centre
static void AddColumn( const energywave_t &wave, float age, float strength, TextureHandle texture )
{
	const float rise = bound( 0.0f, age * 3.0f, 1.0f );
	const float width = wave.column * 0.045f * ( 1.0f + 0.15f * sinf( age * 31.0f ));

	for( int layer = 0; layer < 2; layer++ )
	{
		shell_t pillar;
		pillar.center = wave.origin;
		pillar.radius = width * ( layer ? 2.4f : 1.0f );
		pillar.height = wave.column * rise;
		pillar.scroll = age * ( layer ? -0.9f : 1.6f );
		pillar.ripple = 0.18f;
		pillar.age = age * 2.0f;
		pillar.color = Vector4D( wave.color.x, wave.color.y, wave.color.z, strength * ( layer ? 0.25f : 0.7f ));
		AddShell( pillar, texture );
	}
	AddSpot( wave.origin, wave.column * 0.18f * ( 1.0f + 0.2f * sinf( age * 23.0f )), age, PARTICLE_FLASH, 0.0f, 0.0f, 64.0f,
		Vector4D( 0.4f + wave.color.x * 0.6f, 0.4f + wave.color.y * 0.6f, 0.4f + wave.color.z * 0.6f, strength * 0.8f ), kRenderTransAdd );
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
		strength *= wave.opacity;

		// the front and weaker waves which follow it
		for( int echo = 0; echo <= ECHOES; echo++ )
		{
			const float radius = front - wave.speed * ECHO_DELAY * echo;
			if( radius <= 1.0f )
				break;

			shell_t shell;
			shell.center = wave.origin;
			shell.radius = radius;
			shell.height = wave.height * ( 1.0f - 0.18f * echo );
			shell.scroll = age * ( echo & 1 ? -0.45f : 0.3f ) + echo * 0.37f;
			shell.ripple = 0.012f + 0.012f * echo;
			shell.age = age + echo * 1.3f;
			const float pulse = 0.85f + 0.15f * sinf( age * 17.0f - echo * 2.0f );
			shell.color = Vector4D( wave.color.x, wave.color.y, wave.color.z, strength * pulse * ( echo ? 0.2f / echo : 0.42f ));
			AddShell( shell, wallTexture );

			if( wave.grounded && echo < 2 )
				AddGroundRing( wave, radius, age * ( echo ? -0.8f : 0.5f ), 3.0f + echo,
					Vector4D( wave.color.x, wave.color.y, wave.color.z, strength * ( echo ? 0.3f : 0.65f )), age, ringTexture );
		}

		// the flash it starts with
		const float flash = 1.0f - age * 2.5f;
		if( flash > 0.0f )
		{
			AddSpot( wave.origin, wave.radius * ( 0.1f + 0.4f * ( 1.0f - flash )), 0.0f, PARTICLE_FLASH, 0.0f, 0.0f, 128.0f,
				Vector4D( 0.5f + wave.color.x * 0.5f, 0.5f + wave.color.y * 0.5f, 0.5f + wave.color.z * 0.5f, flash ), kRenderTransAdd );
		}
		AddBolts( wave, front, age, strength, wallTexture );
		AddSparks( wave, front, age, strength );
		if( wave.grounded )
			AddDust( wave, front, age, strength );
		if( wave.column > 0.0f )
			AddColumn( wave, age, strength, wallTexture );
	}
}
