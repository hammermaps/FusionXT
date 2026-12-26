/*
gl_blast.cpp - flash, shock wave and smoke of explosions

The client starts them when an explosion sprite appears (effect_lights.json, "blast"), so the
server sends nothing. The puffs have no state: everything follows from the time and a seed.
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "gl_common.h"
#include "gl_local.h"
#include "gl_cvars.h"
#include "gl_blast.h"
#include "const.h"
#include "pm_defs.h"
#include "event_api.h"

static constexpr int MAX_BLASTS = 8;
static constexpr int PUFFS = 9;
static constexpr int EMBERS = 18;
static constexpr float LIFETIME = 4.5f;
static constexpr float FLASH_TIME = 0.14f;
static constexpr float WAVE_TIME = 0.4f;

struct blast_t
{
	Vector	origin;
	Vector	light;	// of the map, taken once
	float	start = -1.0f;	// no explosion
	float	size = 1.0f;
	int		seed = 0;
};

static blast_t g_blasts[MAX_BLASTS];

static constexpr float HEAR_RANGE = 450.0f;	// ringing and blurred sight, per size
static constexpr float SHAKE_RANGE = 1300.0f;
static constexpr float SOUND_SPEED = 13500.0f;	// units per second
static constexpr float RUMBLE_RANGE = 5000.0f;

// what the player feels of the last explosions
struct blast_feel_t
{
	float	shake = 0.0f, shakeStart = 0.0f, shakeLength = 1.0f;
	float	blur = 0.0f, blurStart = 0.0f, blurLength = 1.0f;
	float	muffle = 0.0f, muffleStart = 0.0f, muffleLength = 1.0f;
	float	sentMuffle = 0.0f;
	float	rumbleTime = -1.0f, rumbleVolume = 0.0f;
	int		rumblePitch = 100;
	struct { Vector origin; float time; } last[MAX_BLASTS];	// to see a sprite only once
};

static blast_feel_t g_feel;

void Blast_Clear( void )
{
	for( blast_t &blast : g_blasts )
		blast.start = -1.0f;
	g_feel = blast_feel_t();
	for( auto &last : g_feel.last )
		last.time = -100.0f;
}

static bool Running( const blast_t &blast, float time )
{
	return blast.start >= 0.0f && time >= blast.start && time - blast.start < LIFETIME;
}

// value of an effect which dies away
static float Remaining( float strength, float start, float length, float time )
{
	if( time < start || time >= start + length )
		return 0.0f;
	const float left = 1.0f - ( time - start ) / length;
	return strength * left * left;
}

// a sound of its own which only the player hears; a static channel, so none replaces another.
// "clear" ones are not muffled with the rest of the world.
static void PlayForPlayer( const char *name, float volume, int pitch, bool clear = false )
{
	const cl_entity_t *player = gEngfuncs.GetLocalPlayer();
	if( player )
		gEngfuncs.pEventAPI->EV_PlaySound( player->index, (float *)&tr.cached_vieworigin, CHAN_STATIC, name, volume, ATTN_NONE, clear ? (1 << 9) : 0, pitch );	// SND_LOCALSOUND of the engine
}

// the stronger the closer: shaken view, blurred sight, ringing in the ears, or a distant rumble
static void Feel( const Vector &origin, float size, float time, bool explosion )
{
	const float feel = bound( 0.0f, r_blast_feel->value, 1.0f );
	const float ringing = bound( 0.0f, r_blast_ringing->value, 1.0f );

	const Vector eye = tr.cached_vieworigin;
	const float distance = ( origin - eye ).Length();

	// a wall between them takes much of the pressure
	pmtrace_t trace;
	gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
	gEngfuncs.pEventAPI->EV_PlayerTrace( (float *)&eye, (float *)&origin, PM_WORLD_ONLY, -1, &trace );
	const float cover = trace.fraction < 0.95f ? 0.4f : 1.0f;

	const float close = bound( 0.0f, 1.0f - distance / ( HEAR_RANGE * size ), 1.0f ) * cover;
	float quake = bound( 0.0f, 1.0f - distance / ( SHAKE_RANGE * size ), 1.0f );
	quake = quake * quake * cover;

	if( feel * quake * size > Remaining( g_feel.shake, g_feel.shakeStart, g_feel.shakeLength, time ))
	{
		g_feel.shake = feel * Q_min( quake * size, 1.5f );
		g_feel.shakeStart = time;
		g_feel.shakeLength = 0.6f + 1.2f * quake;
	}

	if( close > 0.1f )
	{
		if( feel * close > Remaining( g_feel.blur, g_feel.blurStart, g_feel.blurLength, time ))
		{
			g_feel.blur = feel * close;
			g_feel.blurStart = time;
			g_feel.blurLength = 0.8f + 3.0f * close;
		}

		// several waves in a row don't stack their ringing
		const float muffle = ringing * Q_min( close * 1.6f, 1.0f );
		if( muffle > Remaining( g_feel.muffle, g_feel.muffleStart, g_feel.muffleLength, time ))
		{
			g_feel.muffle = muffle;
			g_feel.muffleStart = time;
			g_feel.muffleLength = close > 0.45f ? 5.0f : 2.5f;
			PlayForPlayer( close > 0.45f ? "player/blast_ring_long.wav" : "player/blast_ring_short.wav", ( 0.25f + 0.55f * close ) * ringing, PITCH_NORM, true );
		}
	}

	if( !explosion )
		return;	// the attack brings its own sound

	if( quake > 0.15f )
		PlayForPlayer( "player/blast_thump.wav", Q_min( quake * 1.5f, 1.0f ), PITCH_NORM );
	else if( distance < RUMBLE_RANGE )
	{
		// far away: later, deeper and weaker
		const float far = distance / RUMBLE_RANGE;
		g_feel.rumbleTime = time + distance / SOUND_SPEED;
		g_feel.rumbleVolume = 0.8f * ( 1.0f - far ) * ( cover < 1.0f ? 0.7f : 1.0f );
		g_feel.rumblePitch = int( 110.0f - 40.0f * far );
	}
}

void Blast_Wave( const Vector &origin, float size )
{
	Feel( origin, size, GET_CLIENT_TIME(), false );
}

void Blast_Think( void )
{
	// the world sounds dull while the ears ring; the first moment stays clear for the bang
	const float age = GET_CLIENT_TIME() - g_feel.muffleStart;
	float muffle = 0.0f;
	if( age > 0.1f && age < g_feel.muffleLength )
		muffle = g_feel.muffle * Q_min(( age - 0.1f ) * 5.0f, 1.0f ) * ( 1.0f - age / g_feel.muffleLength );
	if( muffle != g_feel.sentMuffle )
	{
		gEngfuncs.Cvar_SetValue( "snd_muffle", muffle );
		g_feel.sentMuffle = muffle;
	}

	if( g_feel.rumbleTime >= 0.0f && GET_CLIENT_TIME() >= g_feel.rumbleTime )
	{
		g_feel.rumbleTime = -1.0f;
		PlayForPlayer( "player/blast_rumble.wav", g_feel.rumbleVolume, g_feel.rumblePitch );
	}
}

void Blast_ApplyShake( Vector &origin, Vector &angles )
{
	const float time = GET_CLIENT_TIME();
	const float shake = Remaining( g_feel.shake, g_feel.shakeStart, g_feel.shakeLength, time );
	if( shake <= 0.001f )
		return;

	const float t = time * 38.0f;
	angles.x += shake * 4.0f * sinf( t * 1.31f );
	angles.y += shake * 3.0f * sinf( t * 0.97f + 1.7f );
	angles.z += shake * 5.0f * sinf( t * 0.73f + 4.1f );
	origin.x += shake * 5.0f * sinf( t * 1.13f + 2.2f );
	origin.y += shake * 5.0f * sinf( t * 0.89f + 5.3f );
	origin.z += shake * 6.0f * sinf( t * 1.49f );
}

float Blast_Blur( void )
{
	// stays for a while and clears towards the end
	const float age = GET_CLIENT_TIME() - g_feel.blurStart;
	if( age < 0.0f || age >= g_feel.blurLength )
		return 0.0f;
	const float part = age / g_feel.blurLength;
	return g_feel.blur * ( 1.0f - part * part );
}

void Blast_Start( const Vector &origin, float scale )
{
	const float time = GET_CLIENT_TIME();
	const float size = bound( 0.5f, ( scale > 0.0f ? scale : 3.0f ) / 3.0f, 2.5f );

	// the sprite is seen in every frame
	int oldest = 0;
	for( int i = 0; i < MAX_BLASTS; i++ )
	{
		auto &last = g_feel.last[i];
		if( time >= last.time && time - last.time < 1.5f && ( last.origin - origin ).Length() < 64.0f )
			return;
		if( last.time < g_feel.last[oldest].time )
			oldest = i;
	}
	g_feel.last[oldest].origin = origin;
	g_feel.last[oldest].time = time;

	if( POINT_CONTENTS( (Vector &)origin ) != CONTENTS_EMPTY )
		return;

	Feel( origin, size, time, true );

	if( !CVAR_TO_BOOL( r_blast_effects ))
		return;

	blast_t *slot = &g_blasts[0];
	for( blast_t &blast : g_blasts )
	{
		if( !Running( blast, time ))
			slot = &blast;
		else if( Running( *slot, time ) && blast.start < slot->start )
			slot = &blast;
	}

	slot->origin = origin;
	slot->light = R_ParticleMapLight( origin );
	slot->start = time;
	slot->size = size;
	slot->seed = RANDOM_LONG( 0, 0xFFFF );
}

// 0 - 1, always the same for one blast and number
static float Random( const blast_t &blast, int number )
{
	const float value = sinf(( blast.seed + number * 131 ) * 12.9898f ) * 43758.5453f;
	return value - floorf( value );
}

static void AddPoints( const Vector (&points)[4], int shape, float age, float seed, float soft, const Vector4D &color, int rendermode )
{
	particle_quad_t quad;
	Vector absmin, absmax;
	ClearBounds( absmin, absmax );
	for( int i = 0; i < 4; i++ )
	{
		VectorCopy( points[i], quad.verts[i] );
		AddPointToBounds( points[i], absmin, absmax );
	}
	quad.shape = shape;
	quad.age = age;
	quad.seed = seed;
	quad.soft = soft;

	CTransEntry entry;
	entry.SetRenderParticle( quad, color, tr.whiteTexture, rendermode );
	entry.ComputeViewDistance( absmin, absmax );
	RI->frame.trans_list.AddToTail( entry );
}

// a quad facing the view, turned by angle
static void AddQuad( const Vector &origin, float size, float angle, int shape, float age, float seed, float soft, const Vector4D &color, int rendermode )
{
	const Vector left = GetVLeft(), up = GetVUp();
	const float c = cosf( angle ) * size, s = sinf( angle ) * size;
	const Vector points[4] =
	{
		origin + up * -c + left * -s,
		origin + up * s + left * -c,
		origin + up * c + left * s,
		origin + up * -s + left * c,
	};
	AddPoints( points, shape, age, seed, soft, color, rendermode );
}

// a glowing streak along its way
static void AddStreak( const Vector &head, const Vector &tail, float width, const Vector4D &color )
{
	Vector side = CrossProduct( head - tail, GetVieworg() - head );
	if( side.Length() < 0.01f )
		return;
	side = side.Normalize() * width;
	const Vector points[4] = { tail - side, head - side, head + side, tail + side };
	AddPoints( points, PARTICLE_FLASH, 0.0f, 0.0f, 4.0f, color, kRenderTransAdd );
}

void Blast_AddToDrawList( void )
{
	if( !CVAR_TO_BOOL( r_blast_effects ))
		return;

	const float time = GET_CLIENT_TIME();

	for( const blast_t &blast : g_blasts )
	{
		if( !Running( blast, time ))
			continue;

		const float age = time - blast.start;
		const float size = blast.size;

		if( age < FLASH_TIME )
		{
			const float part = age / FLASH_TIME;
			AddQuad( blast.origin, ( 90.0f + 120.0f * part ) * size, 0.0f, PARTICLE_FLASH, part, 0.0f, 48.0f,
				Vector4D( 1.0f, 0.82f, 0.55f, 1.0f - part ), kRenderTransAdd );
		}

		if( age < WAVE_TIME )
		{
			const float part = age / WAVE_TIME;
			AddQuad( blast.origin, ( 30.0f + 330.0f * sqrtf( part )) * size, 0.0f, PARTICLE_SHOCKWAVE, part, 0.0f, 24.0f,
				Vector4D( 1.0f, 1.0f, 1.0f, 1.0f - part ), kRenderTransTexture );
		}

		// splinters which fly in arcs and cool down, the floor hides what falls through it
		for( int i = 0; i < EMBERS; i++ )
		{
			const int number = 100 + i * 5;
			const float life = 0.5f + 0.8f * Random( blast, number );
			if( age >= life )
				continue;

			const float yaw = Random( blast, number + 1 ) * M_PI * 2.0f;
			const float height = 0.1f + 0.9f * Random( blast, number + 2 );
			const float flat = sqrtf( 1.0f - height * height );
			const float speed = ( 180.0f + 320.0f * Random( blast, number + 3 )) * sqrtf( size );
			const Vector velocity = Vector( cosf( yaw ) * flat, sinf( yaw ) * flat, height ) * speed;
			const auto position = [&]( float t ) { return blast.origin + velocity * t + Vector( 0.0f, 0.0f, -400.0f * t * t ); };
			const float left = 1.0f - age / life;

			AddStreak( position( age ), position( Q_max( age - 0.06f, 0.0f )), 1.2f + 1.2f * left,
				Vector4D( 1.0f, 0.3f + 0.5f * left, 0.08f + 0.25f * left * left, left ));
		}

		for( int i = 0; i < PUFFS; i++ )
		{
			const float birth = 0.04f + 0.2f * Random( blast, i * 7 );
			const float life = 2.4f + 1.8f * Random( blast, i * 7 + 1 );
			const float t = age - birth;
			if( t <= 0.0f || t >= life )
				continue;

			const float yaw = Random( blast, i * 7 + 2 ) * M_PI * 2.0f;
			const float height = Random( blast, i * 7 + 3 );
			const float flat = sqrtf( 1.0f - height * height );
			const Vector direction( cosf( yaw ) * flat, sinf( yaw ) * flat, height );
			const float spread = ( 30.0f + 45.0f * Random( blast, i * 7 + 4 )) * size * ( 1.0f - expf( -4.0f * t ));
			const Vector origin = blast.origin + direction * spread + Vector( 0.0f, 0.0f, 10.0f + 16.0f * t );
			const float part = t / life;

			Vector light = blast.light + R_ParticleDynamicLight( origin );
			const float shade = 0.32f + 0.2f * Random( blast, i * 7 + 5 );
			light *= shade;
			const float alpha = 0.7f * Q_min( t * 6.0f, 1.0f ) * ( 1.0f - part );

			AddQuad( origin, ( 24.0f + 52.0f * sqrtf( part )) * size, yaw + t * ( i & 1 ? 0.35f : -0.35f ), PARTICLE_SMOKE, part,
				Random( blast, i * 7 + 6 ), 40.0f, Vector4D( light.x, light.y, light.z, alpha ), kRenderTransTexture );
		}
	}
}
