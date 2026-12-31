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
static constexpr int DUST = 270;	// puffs of the wall of dust
static constexpr int FOG = 220;		// patches of fog inside
static constexpr float FOG_RADIUS = 1000.0f;	// smaller waves have none
static constexpr float ORB_TIME = 1.5f;	// a ball of energy lives this long
static constexpr float DUST_TIME = 3.0f;	// it settles after the wave is gone
static constexpr int GROUND_AROUND = 32;	// the ground is measured once, when the wave starts
static constexpr int GROUND_OUT = 12;
static constexpr int FRONT_LIGHTS = 8;	// which run with the front
static constexpr int LIGHT_KEYS = 16;	// numbers one wave uses
static constexpr float BOLT_LIFE = 0.09f;	// then lightning takes another way

struct energywave_t : energywave_params_t
{
	float	start = -1.0f;	// no wave
	float	floor = 0.0f;
	bool	grounded = false;
	bool	own = false;	// the textures bring their colours
	Vector	forward, right, up;	// of a directed wave
	int	seed = 0;
	float	ground[GROUND_AROUND][GROUND_OUT];	// height in rings around the centre
};

static energywave_t g_waves[MAX_WAVES];
static float g_ownColors;	// of the wave which is drawn now, the shader reads it

// textures of the styles
static struct
{
	const char	*wall, *ring, *side;
	TextureHandle	wallTexture, ringTexture, sideTexture;
} g_styles[ENERGYWAVE_STYLES] =
{
	{ "gfx/effects/energywave_wall.png", "gfx/effects/energywave_ring.png", "gfx/effects/energywave_side.png" },
	{ "gfx/effects/energywave_blue_wall.png", "gfx/effects/energywave_blue_ring.png", "gfx/effects/energywave_blue_side.png" },
	{ "gfx/effects/energywave_violet_wall.png", "gfx/effects/energywave_violet_ring.png", "gfx/effects/energywave_violet_side.png" },
	{ "gfx/effects/energywave_amber_wall.png", "gfx/effects/energywave_amber_ring.png", "gfx/effects/energywave_amber_side.png" },
};

// what the textured parts are multiplied with
static Vector Tint( const energywave_t &wave )
{
	return wave.own ? Vector( 1.0f, 1.0f, 1.0f ) : wave.color;
}

// a way out of the centre, r1 and r2 0 - 1; up: how far a dome reaches up
static Vector Way( const energywave_t &wave, float r1, float r2, float up )
{
	const float around = r2 * M_PI * 2.0f;
	if( wave.shape == ENERGYWAVE_DIRECTED )
	{
		const float off = DEG2RAD( wave.spread ) * sqrtf( r1 );
		return wave.forward * cosf( off ) + ( wave.right * cosf( around ) + wave.up * sinf( around )) * sinf( off );
	}

	const float pitch = ( wave.shape == ENERGYWAVE_WALL ? 0.08f : up ) * r1 * M_PI;
	return Vector( cosf( around ) * cosf( pitch ), sinf( around ) * cosf( pitch ), sinf( pitch ));
}

// an angle on the floor, r 0 - 1: anywhere, or inside the way of a directed wave
static float Bearing( const energywave_t &wave, float r )
{
	if( wave.shape != ENERGYWAVE_DIRECTED )
		return r * M_PI * 2.0f;
	return DEG2RAD( wave.yaw + ( r * 2.0f - 1.0f ) * wave.spread );
}

void EnergyWave_Clear( void )
{
	for( energywave_t &wave : g_waves )
		wave.start = -1.0f;
}

static bool Running( const energywave_t &wave, float time )
{
	return wave.start >= 0.0f && time >= wave.start && time - wave.start < wave.radius / wave.speed + Q_max( FADE_TIME, DUST_TIME );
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

static float TraceGround( const Vector &from, float depth, float fallback )
{
	pmtrace_t trace;
	const Vector below = from - Vector( 0.0f, 0.0f, depth );
	gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
	gEngfuncs.pEventAPI->EV_PlayerTrace( (float *)&from, (float *)&below, PM_WORLD_ONLY, -1, &trace );
	return ( trace.startsolid || trace.fraction >= 1.0f ) ? fallback : trace.endpos[2];
}

// the ground the wave runs over, so the dust follows hills and craters
static void MeasureGround( energywave_t &wave )
{
	for( int i = 0; i < GROUND_AROUND; i++ )
	{
		const float yaw = i * M_PI * 2.0f / GROUND_AROUND;
		float last = wave.floor;
		for( int j = 0; j < GROUND_OUT; j++ )
		{
			const float distance = wave.radius * ( j + 1 ) / GROUND_OUT;
			const Vector from( wave.origin.x + cosf( yaw ) * distance, wave.origin.y + sinf( yaw ) * distance, wave.origin.z + 1000.0f );
			last = TraceGround( from, 2000.0f, last );
			wave.ground[i][j] = last;
		}
	}
}

static float GroundAt( const energywave_t &wave, float yaw, float distance )
{
	const float around = ( yaw / ( M_PI * 2.0f ) - floorf( yaw / ( M_PI * 2.0f ))) * GROUND_AROUND;
	const float out = bound( 0.0f, distance / wave.radius * GROUND_OUT, (float)GROUND_OUT );
	const int i0 = (int)around % GROUND_AROUND, i1 = ( i0 + 1 ) % GROUND_AROUND;
	const int j1 = Q_min( (int)out, GROUND_OUT - 1 ), j0 = (int)out - 1;
	const float fa = around - (int)around, fo = bound( 0.0f, out - (int)out, 1.0f );
	const float near0 = j0 < 0 ? wave.floor : wave.ground[i0][Q_min( j0, GROUND_OUT - 1 )];
	const float near1 = j0 < 0 ? wave.floor : wave.ground[i1][Q_min( j0, GROUND_OUT - 1 )];
	const float a = near0 + ( wave.ground[i0][j1] - near0 ) * fo;
	const float b = near1 + ( wave.ground[i1][j1] - near1 ) * fo;
	return a + ( b - a ) * fa;
}

void EnergyWave_Start( const energywave_params_t &params )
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

	*static_cast<energywave_params_t *>( slot ) = params;
	slot->radius = Q_max( params.radius, 16.0f );
	slot->speed = Q_max( params.speed, 16.0f );
	slot->opacity = bound( 0.0f, params.opacity, 1.0f );
	slot->spread = bound( 5.0f, params.spread, 80.0f );
	slot->style = bound( 0, params.style, ENERGYWAVE_STYLES - 1 );
	slot->own = !params.tinted && slot->style != ENERGYWAVE_GREEN;
	if( params.tinted )
		slot->style = ENERGYWAVE_GREEN;
	gEngfuncs.pfnAngleVectors( Vector( params.pitch, params.yaw, 0.0f ), slot->forward, slot->right, slot->up );
	slot->seed = RANDOM_LONG( 0, 9999 );
	slot->start = time;

	const Vector origin = slot->origin;
	pmtrace_t ground;
	const Vector below = origin - Vector( 0.0f, 0.0f, 256.0f );
	gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
	gEngfuncs.pEventAPI->EV_PlayerTrace( (float *)&origin, (float *)&below, PM_WORLD_ONLY, -1, &ground );
	slot->grounded = ground.fraction < 1.0f;
	slot->floor = slot->grounded ? ground.endpos[2] : origin.z;
	MeasureGround( *slot );
}

// 0 - 1, always the same for one wave and number
static float Random( const energywave_t &wave, int number )
{
	const float value = sinf(( wave.seed + number * 131 ) * 12.9898f ) * 43758.5453f;
	return value - floorf( value );
}

// how large the ball is now, 0 - 1
static float OrbSize( float age )
{
	// it swells at once, breathes and falls in
	return bound( 0.0f, age * 8.0f, 1.0f ) * bound( 0.0f, ( ORB_TIME - age ) / 0.3f, 1.0f )
		* ( 1.0f + 0.15f * sinf( age * 23.0f ) + 0.08f * sinf( age * 57.0f ));
}

static Vector OrbCenter( const energywave_t &wave )
{
	return wave.origin + Vector( 0.0f, 0.0f, wave.orb * 1.5f );
}

void EnergyWave_AddLights( void )
{
	const float time = GET_CLIENT_TIME();

	for( int i = 0; i < MAX_WAVES; i++ )
	{
		const energywave_t &wave = g_waves[i];
		if( !Running( wave, time ) || wave.light <= 0.0f )
			continue;

		float strength;
		const float front = Front( wave, time, strength );
		strength *= wave.light;
		if( wave.orb > 0.0f && OrbSize( time - wave.start ) > 0.0f )
		{
			EffectLights_AddLight( 0x20000000 + i * LIGHT_KEYS + LIGHT_KEYS - 1, OrbCenter( wave ), wave.orb * 8.0f,
				wave.color * ( 4.0f * wave.light * OrbSize( time - wave.start )), false );
		}
		if( strength <= 0.0f )
			continue;

		const float age = time - wave.start;
		const int key = 0x20000000 + i * LIGHT_KEYS;
		const float flicker = 1.0f + 0.25f * sinf( time * 37.0f ) * sinf( time * 13.0f );
		const float flash = 1.0f + 3.0f * bound( 0.0f, 1.0f - age * 2.0f, 1.0f );

		const bool isSmall = wave.radius < 500.0f;

		// over the centre, high enough to reach over walls and into the distance, it throws shadows
		const float lift = bound( 96.0f, Q_max( wave.column * 0.25f, wave.core ), 700.0f );
		EffectLights_AddLight( key, wave.origin + Vector( 0.0f, 0.0f, lift ), bound( 150.0f, front * 1.3f + Q_min( wave.radius, 500.0f ), 5000.0f ),
			wave.color * ( 4.0f * strength * flicker * flash ), !isSmall );
		if( isSmall )
			continue;

		// they run with the front and light the ground it passes
		const float reach = bound( 200.0f, front * 0.7f, 1100.0f );
		const float out = Q_min( front, wave.radius ) * 0.96f;
		for( int j = 0; j < FRONT_LIGHTS; j++ )
		{
			const float yaw = wave.shape == ENERGYWAVE_DIRECTED ? Bearing( wave, ( j + 0.5f ) / FRONT_LIGHTS )
				: j * M_PI * 2.0f / FRONT_LIGHTS + age * 0.25f;
			Vector place( wave.origin.x + cosf( yaw ) * out, wave.origin.y + sinf( yaw ) * out, 0.0f );
			place.z = ( wave.grounded ? GroundAt( wave, yaw, out ) : wave.origin.z ) + reach * 0.2f;
			const float wave_beat = 0.8f + 0.2f * sinf( time * 11.0f + j * 2.3f );
			EffectLights_AddLight( key + 1 + j, place, reach, wave.color * ( 2.5f * strength * wave_beat ), false );
		}

		// lightning: short white flashes at the ends of two bolts, where AddBolts draws them
		const int beat = (int)( age / BOLT_LIFE );
		for( int bolt = 0; bolt < 2 && !( wave.parts & ENERGYWAVE_NO_LIGHTNING ); bolt++ )
		{
			const int number = beat * 97 + bolt * 13;
			if( Random( wave, number ) < 0.3f )
				continue;

			const Vector end = wave.origin + Way( wave, Random( wave, number + 2 ), Random( wave, number + 1 ), 0.45f ) * ( front * 0.8f );
			const Vector white = Vector( 0.5f, 0.5f, 0.5f ) + wave.color * 0.5f;
			EffectLights_AddLight( key + 1 + FRONT_LIGHTS + bolt, end, bound( 200.0f, front * 0.8f, 1600.0f ), white * ( 4.0f * strength ), false );
		}
	}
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
	quad.seed = shape == PARTICLE_ENERGY ? g_ownColors : seed;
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

// the leading face of a directed wave: a part of a ball around its way
static void AddCap( const energywave_t &wave, const shell_t &shell, TextureHandle texture )
{
	static constexpr int ROWS = 5, TURNS = 24;
	const float spread = DEG2RAD( wave.spread );
	const auto point = [&]( float around, float out ) -> Vector
	{
		const float off = spread * out;
		const float swell = 1.0f + shell.ripple * sinf( around * 5.0f - shell.age * 7.0f + out * 4.0f );
		const Vector way = wave.forward * cosf( off ) + ( wave.right * cosf( around ) + wave.up * sinf( around )) * sinf( off );
		return shell.center + way * ( shell.radius * swell );
	};

	for( int row = 0; row < ROWS; row++ )
	{
		const float out0 = (float)row / ROWS, out1 = (float)( row + 1 ) / ROWS;
		// bright at the rim, the streaks towards the middle
		const float v0 = 0.85f - 0.55f * out0, v1 = row + 1 == ROWS ? 0.05f : 0.85f - 0.55f * out1;
		const Vector4D color( shell.color.x, shell.color.y, shell.color.z, shell.color.w * ( 0.3f + 0.7f * out1 ));

		for( int i = 0; i < TURNS; i++ )
		{
			const float a0 = i * M_PI * 2.0f / TURNS, a1 = ( i + 1 ) * M_PI * 2.0f / TURNS;
			const Vector points[4] = { point( a0, out0 ), point( a0, out1 ), point( a1, out1 ), point( a1, out0 ) };
			const float u = shell.scroll + ( i % ( TURNS / 2 )) / (float)( TURNS / 2 );
			const float uv[4] = { u, v0, u + 2.0f / TURNS, v1 };
			AddPoints( points, uv, PARTICLE_ENERGY, shell.age, 0.0f, 48.0f, color, texture, kRenderTransAdd );
		}
	}
}

// the side view of the wave on planes along its way, the leading edge on the front
static void AddSides( const energywave_t &wave, float front, float age, float strength, TextureHandle texture )
{
	const float half = Q_max( front * sinf( DEG2RAD( wave.spread )), 8.0f );
	const float length = Q_min( half * 4.0f, front );	// the picture is twice as wide as high
	const Vector tint = Tint( wave );
	const Vector4D color( tint.x, tint.y, tint.z, strength * 0.55f );
	// the whole picture: its borders are soft, a cut one would end in a straight line
	const float uv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };

	for( int i = 0; i < 3; i++ )
	{
		const float roll = i * M_PI / 3.0f;
		const Vector side = ( wave.up * cosf( roll ) + wave.right * sinf( roll )) * half;
		// the crest of the picture bends back from its front edge
		const Vector head = wave.origin + wave.forward * ( front * 1.02f );
		const Vector tail = head - wave.forward * length;
		const Vector points[4] = { tail + side, tail - side, head - side, head + side };
		AddPoints( points, uv, PARTICLE_ENERGY, age, 0.0f, 32.0f, color, texture, kRenderTransAdd );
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
		// thin also close to the view, or it would look like a beam of timber there
		const float thin = Q_min( width * ( 1.0f - 0.7f * along ), (( last + next ) * 0.5f - GetVieworg( )).Length() * 0.005f );
		AddRibbon( last, next, thin, uv, PARTICLE_ENERGY, age, color, texture );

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
	const Vector tint = Tint( wave );
	const Vector4D color( tint.x, tint.y, tint.z, strength );

	for( int bolt = 0; bolt < BOLTS; bolt++ )
	{
		const int key = beat * 97 + bolt * 13;
		if( Random( wave, key ) < 0.3f )
			continue;

		const Vector end = wave.origin + Way( wave, Random( wave, key + 2 ), Random( wave, key + 1 ), 0.45f ) * front;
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
		const Vector out = Way( wave, Random( wave, i + 1500 ), Random( wave, i + 1000 ) + floorf( cycle ) * 0.38f - floorf( Random( wave, i + 1000 ) + floorf( cycle ) * 0.38f ), 0.4f );
		const Vector head = wave.origin + out * ( front * ( 0.95f + 0.2f * life )) + Vector( 0.0f, 0.0f, 90.0f * scale * life );
		const Vector tail = head - out * ( 40.0f * scale * ( 1.0f - life ));
		const float uv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
		AddRibbon( tail, head, 2.0f * scale, uv, PARTICLE_FLASH, age, Vector4D( color.x, color.y, color.z, color.w * ( 1.0f - life )), tr.whiteTexture );
	}
}

// a rolling wall of dust which the front pushes before it, and what stays behind it
static void AddDust( const energywave_t &wave, float front, float age )
{
	const float reach = wave.radius / wave.speed;
	const float settle = bound( 0.0f, 1.0f - ( age - reach ) / DUST_TIME, 1.0f );
	const float strength = bound( 0.0f, age * 4.0f, 1.0f ) * settle * wave.dust * wave.opacity;
	if( strength <= 0.0f )
		return;

	float size = bound( 24.0f, front * 0.12f, wave.radius * 0.095f );
	// a low wall must not vanish in it
	if( wave.shape == ENERGYWAVE_WALL )
		size = Q_min( size, Q_max( wave.height * 0.4f, 24.0f ));
	const float rise = 1.0f + 0.6f * ( 1.0f - settle );	// it drifts up while it settles

	for( int i = 0; i < DUST; i++ )
	{
		// two of three form the wall at the front, the third one stays behind
		const bool trail = i % 3 == 2;
		const float place01 = ( i + Random( wave, i + 2000 ) * 3.0f ) / DUST;
		const float yaw = Bearing( wave, place01 - floorf( place01 ));
		if( wave.shape == ENERGYWAVE_DIRECTED && i % 2 )
			continue;	// a narrow front needs less
		const float back = trail ? 0.55f + 0.3f * Random( wave, i + 2100 ) : 0.93f + 0.14f * Random( wave, i + 2100 );
		const float distance = Q_min( front, wave.radius ) * back;
		// it rolls: up at the back, over and down at the front
		const float roll = age * 3.5f + i * 1.9f;
		const float tall = trail ? 0.3f : 0.35f + 0.9f * Random( wave, i + 2300 );
		const float wide = size * ( 0.65f + 0.7f * Random( wave, i + 2400 ));
		Vector place( wave.origin.x + cosf( yaw ) * distance, wave.origin.y + sinf( yaw ) * distance, 0.0f );
		place.z = GroundAt( wave, yaw, distance ) + wide * ( 0.25f + tall * ( 0.6f + 0.4f * sinf( roll ))) * rise;
		// dry earth, with the light of the wave on the side it comes from
		const float shade = 0.75f + 0.5f * Random( wave, i + 2500 );
		const Vector lit = Vector( 0.45f, 0.36f, 0.25f ) * shade + wave.color * ( trail ? 0.06f : 0.16f + 0.1f * sinf( roll ));
		AddSpot( place, wide, age * ( i & 1 ? 0.7f : -0.7f ) + i, PARTICLE_SMOKE, trail ? 0.55f : 0.25f, Random( wave, i + 2200 ), wide * 0.8f,
			Vector4D( lit.x, lit.y, lit.z, Q_min(( trail ? 0.4f : 0.75f ) * strength, 1.0f )), kRenderTransTexture );
	}
}

// fog in the colour of the wave which stays on the ground where it has been
static void AddFog( const energywave_t &wave, float front, float age )
{
	const float settle = bound( 0.0f, 1.0f - ( age - wave.radius / wave.speed ) / DUST_TIME, 1.0f );
	const float strength = settle * wave.fog * wave.opacity;
	if( strength <= 0.0f )
		return;

	const float size = bound( 120.0f, wave.radius * 0.17f, 1100.0f );
	const Vector tint = wave.color * 0.9f + Vector( 0.05f, 0.05f, 0.05f );

	for( int i = 0; i < FOG; i++ )
	{
		// spread evenly over the disc (golden angle), each drifting a little
		const float distance = wave.radius * sqrtf(( i + 0.5f ) / FOG ) * 0.93f;
		const float behind = ( front - distance ) / size;
		if( behind <= 0.0f )
			continue;
		const float turn = i * 2.39996f + age * 0.05f * ( i & 1 ? 1.0f : -1.0f );
		const float yaw = turn / ( M_PI * 2.0f ) - floorf( turn / ( M_PI * 2.0f ));
		if( wave.shape == ENERGYWAVE_DIRECTED )
			break;

		const float wide = size * ( 0.7f + 0.6f * Random( wave, i + 3000 ));
		Vector place( wave.origin.x + cosf( yaw * M_PI * 2.0f ) * distance, wave.origin.y + sinf( yaw * M_PI * 2.0f ) * distance, 0.0f );
		place.z = GroundAt( wave, yaw * M_PI * 2.0f, distance ) + wide * ( 0.1f + 0.04f * sinf( age * 1.3f + i ));

		// wider than high, it lies on the ground
		const Vector left = GetVLeft() * wide, up = Vector( 0.0f, 0.0f, wide * 0.3f );
		// the order matters: the back of a quad is not drawn
		const Vector points[4] = { place - up - left, place + up - left, place + up + left, place - up + left };
		const float uv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
		const float alpha = Q_min( 0.36f * strength * Q_min( behind, 1.0f ), 1.0f );
		AddPoints( points, uv, PARTICLE_SMOKE, 0.35f, Random( wave, i + 3100 ), wide * 0.5f,
			Vector4D( tint.x, tint.y, tint.z, alpha ), tr.whiteTexture, kRenderTransTexture );
	}
}

// a ball of energy over the centre
static void AddOrb( const energywave_t &wave, float age, TextureHandle texture )
{
	const float size = wave.orb * OrbSize( age );
	if( size <= 0.5f )
		return;

	const Vector center = OrbCenter( wave ), tint = Tint( wave );
	const Vector white( 0.6f + wave.color.x * 0.4f, 0.6f + wave.color.y * 0.4f, 0.6f + wave.color.z * 0.4f );

	for( int layer = 0; layer < 2; layer++ )
	{
		shell_t ball;
		ball.center = center;
		ball.radius = size * ( layer ? 1.0f : 0.65f );
		ball.height = 0.0f;
		ball.scroll = age * ( layer ? -1.4f : 2.2f );
		ball.ripple = 0.1f;
		ball.age = age * 2.5f + layer;
		ball.color = Vector4D( tint.x, tint.y, tint.z, wave.opacity * ( layer ? 0.7f : 1.0f ));
		AddShell( ball, texture );
	}
	AddSpot( center, size * 0.6f, age * 3.0f, PARTICLE_FLASH, 0.0f, 0.0f, size * 0.5f, Vector4D( white.x, white.y, white.z, 0.9f ), kRenderTransAdd );
	AddSpot( center, size * 2.2f, -age, PARTICLE_FLASH, 0.0f, 0.0f, size, Vector4D( wave.color.x, wave.color.y, wave.color.z, 0.55f ), kRenderTransAdd );
}

// the glowing heart of it on the ground
static void AddCore( const energywave_t &wave, float age, float strength, TextureHandle wall, TextureHandle ring )
{
	const float grow = bound( 0.0f, age * 4.0f, 1.0f );
	const float beat = 1.0f + 0.12f * sinf( age * 19.0f ) + 0.06f * sinf( age * 47.0f );
	const float size = wave.core * grow * beat;
	const Vector center( wave.origin.x, wave.origin.y, wave.floor + 4.0f );
	const Vector white( 0.6f + wave.color.x * 0.4f, 0.6f + wave.color.y * 0.4f, 0.6f + wave.color.z * 0.4f );

	// a churning half ball with a white hot middle
	for( int layer = 0; layer < 2; layer++ )
	{
		shell_t ball;
		ball.center = center;
		ball.radius = size * ( layer ? 1.0f : 0.6f );
		ball.height = 0.0f;
		ball.scroll = age * ( layer ? -0.7f : 1.1f );
		ball.ripple = 0.09f;
		ball.age = age * 1.7f + layer;
		const Vector tint = Tint( wave );
		ball.color = Vector4D( tint.x, tint.y, tint.z, strength * ( layer ? 0.55f : 0.9f ));
		AddShell( ball, wall );
	}
	AddSpot( center + Vector( 0.0f, 0.0f, size * 0.3f ), size * 0.9f, age * 2.0f, PARTICLE_FLASH, 0.0f, 0.0f, size * 0.5f,
		Vector4D( white.x, white.y, white.z, strength ), kRenderTransAdd );
	AddSpot( center + Vector( 0.0f, 0.0f, size * 0.3f ), size * 2.6f, -age, PARTICLE_FLASH, 0.0f, 0.0f, size,
		Vector4D( wave.color.x, wave.color.y, wave.color.z, strength * 0.5f ), kRenderTransAdd );

	// rings turning under it
	for( int layer = 0; layer < 2; layer++ )
	{
		AddGroundRing( wave, size * ( layer ? 2.2f : 1.5f ), age * ( layer ? -2.0f : 3.0f ), 5.0f + layer,
			Vector4D( Tint( wave ).x, Tint( wave ).y, Tint( wave ).z, strength * 0.7f ), age, ring );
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
		// the strip turns with the pillar (REPEATS of it go around), its two layers against each other a little
		pillar.scroll = -age * wave.spin * REPEATS + age * ( layer ? -0.3f : 0.3f );
		pillar.ripple = 0.18f;
		pillar.age = age * 2.0f;
		const Vector tint = Tint( wave );
		pillar.color = Vector4D( tint.x, tint.y, tint.z, strength * ( layer ? 0.25f : 0.7f ));
		AddShell( pillar, texture );
	}
	// strands winding up around it, they show how it turns
	static constexpr int STRANDS = 3, PARTS = 40;
	const Vector tint = Tint( wave );
	const float turning = age * wave.spin * M_PI * 2.0f;

	for( int strand = 0; strand < STRANDS; strand++ )
	{
		Vector last = g_vecZero;
		for( int part = 0; part <= PARTS; part++ )
		{
			const float along = (float)part / PARTS;
			const float angle = turning + strand * M_PI * 2.0f / STRANDS - along * M_PI * 3.0f;
			const float out = width * ( 3.2f - 1.6f * along ) * ( 1.0f + 0.1f * sinf( along * 23.0f - age * 9.0f ));
			const Vector point = wave.origin + Vector( cosf( angle ) * out, sinf( angle ) * out, wave.column * rise * along );

			if( part > 0 )
			{
				const float u = along * 3.0f - age;
				const float uv[4] = { u - 3.0f / PARTS, 0.22f, u, 0.4f };
				AddRibbon( last, point, width * 0.45f * ( 1.0f - 0.6f * along ), uv, PARTICLE_ENERGY, age,
					Vector4D( tint.x, tint.y, tint.z, strength * ( 1.0f - 0.7f * along )), texture );
			}
			last = point;
		}
	}

	AddSpot( wave.origin, wave.column * 0.18f * ( 1.0f + 0.2f * sinf( age * 23.0f )), age, PARTICLE_FLASH, 0.0f, 0.0f, 64.0f,
		Vector4D( 0.4f + wave.color.x * 0.6f, 0.4f + wave.color.y * 0.6f, 0.4f + wave.color.z * 0.6f, strength * 0.8f ), kRenderTransAdd );
}

void EnergyWave_AddToDrawList( void )
{
	const float time = GET_CLIENT_TIME();

	for( const energywave_t &wave : g_waves )
	{
		if( !Running( wave, time ))
			continue;

		auto &style = g_styles[wave.style];
		if( !style.wallTexture.Initialized( ))
		{
			style.wallTexture = LOAD_TEXTURE( style.wall, NULL, 0, 0 );
			style.ringTexture = LOAD_TEXTURE( style.ring, NULL, 0, TF_CLAMP );
			style.sideTexture = LOAD_TEXTURE( style.side, NULL, 0, 0 );
			if( !style.wallTexture.Initialized() || !style.ringTexture.Initialized() || !style.sideTexture.Initialized( ))
				continue;
		}
		g_ownColors = wave.own ? 1.0f : 0.0f;

		float strength;
		const float front = Front( wave, time, strength );
		const float age = time - wave.start;
		if( front <= 1.0f )
			continue;

		if( wave.orb > 0.0f )
			AddOrb( wave, age, style.wallTexture );

		// the dust stays a while after the light is gone
		if( wave.grounded && wave.dust > 0.0f )
			AddDust( wave, front, age );
		if( wave.grounded && wave.fog > 0.0f && wave.radius >= FOG_RADIUS && !( wave.parts & ENERGYWAVE_NO_FOG ))
			AddFog( wave, Q_min( front, wave.radius ), age );
		if( strength <= 0.0f )
			continue;
		strength *= wave.opacity;

		const Vector tint = Tint( wave );
		const bool directed = wave.shape == ENERGYWAVE_DIRECTED;
		const int echoes = ( wave.parts & ENERGYWAVE_NO_ECHOES ) ? 0 : ECHOES;

		// the front and weaker waves which follow it
		for( int echo = 0; echo <= echoes; echo++ )
		{
			const float radius = front - wave.speed * ECHO_DELAY * echo;
			if( radius <= 1.0f )
				break;

			shell_t shell;
			shell.center = wave.origin;
			shell.radius = radius;
			shell.height = wave.shape == ENERGYWAVE_WALL ? wave.height * ( 1.0f - 0.18f * echo ) : 0.0f;
			shell.scroll = age * ( echo & 1 ? -0.45f : 0.3f ) + echo * 0.37f;
			shell.ripple = 0.012f + 0.012f * echo;
			shell.age = age + echo * 1.3f;
			const float pulse = 0.85f + 0.15f * sinf( age * 17.0f - echo * 2.0f );
			shell.color = Vector4D( tint.x, tint.y, tint.z, strength * pulse * ( echo ? 0.2f / echo : 0.42f ));

			if( directed )
				AddCap( wave, shell, style.wallTexture );
			else AddShell( shell, style.wallTexture );

			if( !directed && wave.grounded && echo < 2 && !( wave.parts & ENERGYWAVE_NO_RING ))
				AddGroundRing( wave, radius, age * ( echo ? -0.8f : 0.5f ), 3.0f + echo,
					Vector4D( tint.x, tint.y, tint.z, strength * ( echo ? 0.3f : 0.65f )), age, style.ringTexture );
		}
		if( directed )
			AddSides( wave, front, age, strength, style.sideTexture );

		// the flash it starts with
		const float flash = 1.0f - age * 2.5f;
		if( flash > 0.0f )
		{
			AddSpot( wave.origin, wave.radius * ( 0.1f + 0.4f * ( 1.0f - flash )), 0.0f, PARTICLE_FLASH, 0.0f, 0.0f, 128.0f,
				Vector4D( 0.5f + wave.color.x * 0.5f, 0.5f + wave.color.y * 0.5f, 0.5f + wave.color.z * 0.5f, flash ), kRenderTransAdd );
		}
		if( !( wave.parts & ENERGYWAVE_NO_LIGHTNING ))
			AddBolts( wave, front, age, strength, style.wallTexture );
		if( !( wave.parts & ENERGYWAVE_NO_SPARKS ))
			AddSparks( wave, front, age, strength );
		if( wave.core > 0.0f )
			AddCore( wave, age, strength, style.wallTexture, style.ringTexture );
		if( wave.column > 0.0f )
			AddColumn( wave, age, strength, style.wallTexture );
	}
}
