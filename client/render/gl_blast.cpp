/*
gl_blast.cpp - flash, fireball, shock wave, dust and debris of explosions

The client starts them when an explosion sprite appears (effect_lights.json, "blast"), so the
server sends nothing. The puffs have no state: everything follows from the time and a seed.
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "gl_common.h"
#include "gl_local.h"
#include "gl_gpu_particles.h"
#include "gl_cvars.h"
#include "gl_effect_lights.h"
#include "effect_light_set.h"
#include "gl_blast.h"
#include "const.h"
#include "pm_defs.h"
#include "event_api.h"

static constexpr int MAX_BLASTS = 8;

// r_blast_variant
enum { BLAST_MIXED, BLAST_FIERY, BLAST_EARTHY, BLAST_COLUMN, BLAST_UNIFORM };
static constexpr int FIRE_PUFFS = 14;
static constexpr int DUST_PUFFS = 18;
static constexpr int RING_PUFFS = 14;
static constexpr int EMBERS = 120;
static constexpr int CHUNKS = 90;
static constexpr float CHUNK_GRAVITY = 700.0f;
static constexpr float FIRE_TIME = 0.9f;
static constexpr float LIFETIME = 4.5f;
static constexpr float FLASH_TIME = 0.14f;
static constexpr float WAVE_TIME = 0.4f;

struct blast_t
{
	Vector	origin;
	Vector	light;	// of the map, taken once
	float	start = -1.0f;	// no explosion
	float	size = 1.0f;
	float	fit = 1.0f;	// smaller in narrow rooms
	int		seed = 0;
	float	floor = 0.0f;	// height of the ground below
	bool	grounded = false;	// the ground is close: dust runs along it
	bool	water = false;		// under water
	bool	open = false;		// air above that water, at "surface"
	float	surface = 0.0f;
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
	struct { Vector origin; float time; bool drawn; } last[MAX_BLASTS];	// to see a sprite only once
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
		const float farness = distance / RUMBLE_RANGE;
		g_feel.rumbleTime = time + distance / SOUND_SPEED;
		g_feel.rumbleVolume = 0.8f * ( 1.0f - farness ) * ( cover < 1.0f ? 0.7f : 1.0f );
		g_feel.rumblePitch = int( 110.0f - 40.0f * farness );
	}
}

void Blast_Wave( const Vector &origin, float size )
{
	Feel( origin, size, GET_CLIENT_TIME(), false );
}

void Blast_Quake( const Vector &origin, float strength, float range, float length )
{
	const float closeness = 1.0f - ( origin - tr.cached_vieworigin ).Length() / Q_max( range, 1.0f );
	if( closeness <= 0.0f )
		return;

	const float time = GET_CLIENT_TIME();
	const float shake = bound( 0.0f, r_blast_feel->value, 1.0f ) * strength * closeness * closeness;
	if( shake > Remaining( g_feel.shake, g_feel.shakeStart, g_feel.shakeLength, time ))
	{
		g_feel.shake = shake;
		g_feel.shakeStart = time;
		g_feel.shakeLength = length;
	}
}

void Blast_Blow( float strength )
{
	const float time = GET_CLIENT_TIME();
	const float felt = bound( 0.0f, r_blast_feel->value, 1.0f ) * bound( 0.0f, strength, 1.0f );
	if( felt > Remaining( g_feel.shake, g_feel.shakeStart, g_feel.shakeLength, time ))
	{
		g_feel.shake = felt;
		g_feel.shakeStart = time;
		g_feel.shakeLength = 0.7f;
	}
	if( felt > Remaining( g_feel.blur, g_feel.blurStart, g_feel.blurLength, time ))
	{
		g_feel.blur = felt;
		g_feel.blurStart = time;
		g_feel.blurLength = 1.8f;
	}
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

// 1 in the open, smaller where walls and a ceiling are close
static float RoomFit( const Vector &origin )
{
	static const Vector directions[] = { Vector( 0, 0, 1 ), Vector( 1, 0, 0 ), Vector( -1, 0, 0 ), Vector( 0, 1, 0 ), Vector( 0, -1, 0 ) };
	float ceiling = 512.0f, around = 0.0f;

	for( int i = 0; i < 5; i++ )
	{
		const Vector end = origin + directions[i] * 512.0f;
		pmtrace_t trace;
		gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
		gEngfuncs.pEventAPI->EV_PlayerTrace( (float *)&origin, (float *)&end, PM_WORLD_ONLY, -1, &trace );
		if( i == 0 )
			ceiling = 512.0f * trace.fraction;
		else
			around += 128.0f * trace.fraction;	// average of the four
	}

	return bound( 0.35f, Q_min( ceiling * 1.5f, around ) / 300.0f, 1.0f );
}

// height of the water above a place, false if it is deep or ends below a ceiling
static bool FindSurface( const Vector &origin, float &surface )
{
	for( float rise = 8.0f; rise <= 512.0f; rise += 8.0f )
	{
		Vector point = origin + Vector( 0.0f, 0.0f, rise );
		const int contents = POINT_CONTENTS( point );
		if( contents == CONTENTS_WATER || contents == CONTENTS_SLIME || contents == CONTENTS_LAVA )
			continue;
		surface = point.z - 4.0f;
		return contents == CONTENTS_EMPTY;
	}
	return false;
}

bool Blast_Start( const Vector &origin, float scale )
{
	const float time = GET_CLIENT_TIME();
	const float size = bound( 0.5f, ( scale > 0.0f ? scale : 3.0f ) / 3.0f, 2.5f );

	// the sprite is seen in every frame
	int oldest = 0;
	for( int i = 0; i < MAX_BLASTS; i++ )
	{
		auto &last = g_feel.last[i];
		if( time >= last.time && time - last.time < 1.5f && ( last.origin - origin ).Length() < 64.0f )
			return last.drawn;
		if( last.time < g_feel.last[oldest].time )
			oldest = i;
	}
	g_feel.last[oldest].origin = origin;
	g_feel.last[oldest].time = time;
	g_feel.last[oldest].drawn = false;

	const int contents = POINT_CONTENTS( (Vector &)origin );
	const bool water = contents == CONTENTS_WATER || contents == CONTENTS_SLIME || contents == CONTENTS_LAVA;
	if( contents != CONTENTS_EMPTY && !water )
		return false;

	Feel( origin, size, time, true );

	if( !CVAR_TO_BOOL( r_blast_effects ) || ( water && !CVAR_TO_BOOL( r_blast_water )))
		return false;
	g_feel.last[oldest].drawn = true;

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
	slot->fit = RoomFit( origin );

	pmtrace_t ground;
	const Vector below = origin - Vector( 0.0f, 0.0f, 512.0f );
	gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
	gEngfuncs.pEventAPI->EV_PlayerTrace( (float *)&origin, (float *)&below, PM_WORLD_ONLY, -1, &ground );
	slot->floor = ground.endpos[2];
	slot->grounded = ground.fraction < 1.0f && origin.z - slot->floor < 96.0f * size;
	slot->start = time;
	slot->size = size;
	slot->seed = RANDOM_LONG( 0, 0xFFFF );
	slot->water = water;
	slot->open = water && FindSurface( origin, slot->surface );
	if( slot->open )
		slot->light = R_ParticleMapLight( Vector( origin.x, origin.y, slot->surface + 16.0f ));
	if( !water && CVAR_TO_BOOL( r_blast_sparks ))
	{
		spark_burst_t embers;
		embers.origin = origin;
		embers.normal = Vector( 0.0f, 0.0f, slot->grounded ? 1.0f : 0.0f );
		embers.count = int( EMBERS * size );
		embers.speed = 320.0f * sqrtf( size );
		embers.life = 1.3f;
		embers.width = 1.8f;
		R_EmitGpuSparks( embers );
	}
	// without the fireball the sprite of the game shows the fire
	return water || CVAR_TO_BOOL( r_blast_fire );
}

// 0 - 1, always the same for one blast and number
static float Random( const blast_t &blast, int number )
{
	const float value = sinf(( blast.seed + number * 131 ) * 12.9898f ) * 43758.5453f;
	return value - floorf( value );
}

// how high the eye is over the water of the blast being drawn, 0: nothing to do
static float g_blast_over_water = 0.0f;
static float g_blast_water_surface = 0.0f;

static constexpr int PUFF_COLUMNS = 4;

// the sheet of clouds, without it the shader draws the smoke
static TextureHandle PuffSheet( void )
{
	static TextureHandle sheet;
	static bool tried;
	if( !tried )
	{
		tried = true;
		sheet = LOAD_TEXTURE( "gfx/particles/smoke_puffs.tga", NULL, 0, TF_CLAMP );
	}
	return sheet;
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
	quad.uv[0] = quad.uv[1] = 0.0f, quad.uv[2] = quad.uv[3] = 1.0f;
	TextureHandle texture = tr.whiteTexture;

	// smoke is one of the clouds of the sheet
	if( shape == PARTICLE_SMOKE && PuffSheet().Initialized( ))
	{
		const int cell = int( fabsf( seed ) * 997.0f ) % ( PUFF_COLUMNS * PUFF_COLUMNS );
		const float step = 1.0f / PUFF_COLUMNS;
		const float edge = step * 0.01f;	// not into the neighbour
		quad.shape = PARTICLE_PUFF;
		quad.uv[0] = ( cell % PUFF_COLUMNS ) * step + edge;
		quad.uv[1] = ( cell / PUFF_COLUMNS ) * step + edge;
		quad.uv[2] = quad.uv[0] + step - edge * 2.0f;
		quad.uv[3] = quad.uv[1] + step - edge * 2.0f;
		texture = PuffSheet();
	}

	CTransEntry entry;
	entry.SetRenderParticle( quad, color, texture, rendermode );
	entry.ComputeViewDistance( absmin, absmax );
	// The water is drawn as a transparent surface whose nearest point is closer than what stands on it,
	// it would paint over that. Sorted behind it, in the same order among each other.
	const float eye = g_blast_over_water * g_blast_over_water;
	if( eye > 0.0f && absmax.z > g_blast_water_surface )
		entry.m_flViewDist = 0.99f * eye * entry.m_flViewDist / ( entry.m_flViewDist + eye );
	RI->frame.trans_list.AddToTail( entry );
}

// a quad facing the view, turned by angle
static void AddQuad( const Vector &origin, float size, float angle, int shape, float age, float seed, float soft, const Vector4D &color, int rendermode )
{
	const Vector left = GetVLeft(), up = GetVUp();
	// The clouds of the sheet are lit from above: they only lean. Their corners are the corners
	// of the screen, and they fill less of their square than the round smoke of the shader
	if( shape == PARTICLE_SMOKE && PuffSheet().Initialized( ))
	{
		angle = float( M_PI ) * 0.25f + sinf( angle ) * 0.5f;
		size *= 1.35f;
	}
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

bool Blast_HidesSmoke( const cl_entity_t *entity )
{
	if( entity->index > 0 || !entity->model || !CVAR_TO_BOOL( r_blast_effects ) || !CVAR_TO_BOOL( r_blast_dust )
		|| Q_stricmp( entity->model->name, "sprites/steam1.spr" ))
		return false;

	const float time = GET_CLIENT_TIME();
	for( const blast_t &blast : g_blasts )
	{
		const Vector offset = entity->origin - blast.origin;
		// it rises while it plays
		if( Running( blast, time ) && offset.Length2D() < 96.0f && offset.z > -64.0f && offset.z < 256.0f )
			return true;
	}
	return false;
}

// a glassy bubble: it bends what is behind it and catches a little light
static void AddBubble( const Vector &origin, float radius, float alpha, const Vector &light )
{
	AddQuad( origin, radius, 0.0f, PARTICLE_SHOCKWAVE, 0.0f, 0.0f, 8.0f, Vector4D( 1.0f, 1.0f, 1.0f, alpha ), kRenderTransTexture );
	AddQuad( origin, radius, 0.0f, PARTICLE_FLASH, 0.0f, 0.0f, 8.0f,
		Vector4D( 0.45f * ( 0.4f + light.x ), 0.6f * ( 0.4f + light.y ), 0.7f * ( 0.4f + light.z ), 0.55f * alpha ), kRenderTransAdd );
}

// half a ball of water: clear in the middle of the view, blue towards its rim
static void AddWaterDome( const Vector &center, float radius, float height, float alpha, const Vector &light )
{
	constexpr int SLICES = 36, RINGS = 12;
	const bool inside = ( GetVieworg() - center ).Length() < radius;
	const Vector color( 0.08f + 0.15f * light.x, 0.42f + 0.2f * light.y, 0.9f + 0.1f * light.z );
	const auto point = [&]( int slice, int ring )
	{
		const float yaw = slice * M_PI * 2.0f / SLICES;
		const float up = ring * M_PI * 0.5f / RINGS;
		return center + Vector( cosf( yaw ) * cosf( up ) * radius, sinf( yaw ) * cosf( up ) * radius, sinf( up ) * height );
	};

	for( int ring = 0; ring < RINGS; ring++ )
	{
		for( int slice = 0; slice < SLICES; slice++ )
		{
			Vector points[4] = { point( slice, ring ), point( slice + 1, ring ), point( slice + 1, ring + 1 ), point( slice, ring + 1 ) };
			const Vector middle = ( points[0] + points[1] + points[2] + points[3] ) * 0.25f;
			Vector normal = middle - center;
			normal.z *= ( radius * radius ) / Q_max( height * height, 1.0f );
			const float rim = 1.0f - fabs( DotProduct( normal.Normalize(), ( GetVieworg() - middle ).Normalize( )));
			if( inside )
				std::swap( points[1], points[3] );
			AddPoints( points, PARTICLE_PLAIN, 0.0f, 0.0f, 4.0f, Vector4D( color.x, color.y, color.z, ( 0.09f + 0.5f * rim * rim ) * alpha ), kRenderTransTexture );
		}
	}
}

// under water: a gas bubble which swells and falls together, bubbles which rise, silt from the ground,
// and near the surface a fountain with spray and rings
static void AddWaterBlast( const blast_t &blast, float age )
{
	const float wanted = bound( 0.2f, r_blast_scale->value, 2.0f );
	const float size = 0.7f * sqrtf( blast.size ) * wanted;
	const float ceiling = blast.open ? blast.surface - 4.0f : blast.origin.z + 4096.0f;
	const Vector dynamic = R_ParticleDynamicLight( blast.origin );
	g_blast_water_surface = blast.surface - 2.0f;
	g_blast_over_water = blast.open ? Q_max( GetVieworg().z - blast.surface, 0.0f ) : 0.0f;
	const Vector light( Q_min( blast.light.x + dynamic.x, 0.9f ), Q_min( blast.light.y + dynamic.y, 0.9f ), Q_min( blast.light.z + dynamic.z, 0.9f ));

	if( age < 0.1f && CVAR_TO_BOOL( r_blast_flash ))
	{
		const float part = age / 0.1f;
		AddQuad( blast.origin, ( 60.0f + 80.0f * part ) * size, 0.0f, PARTICLE_FLASH, part, 0.0f, 48.0f,
			Vector4D( 0.7f, 0.85f, 1.0f, 1.0f - part ), kRenderTransAdd );
	}

	const water_blast_t &set = EffectLights_WaterBlast();

	// the pressure runs ahead, much faster than in air
	if( age < 0.25f && CVAR_TO_BOOL( r_blast_wave ))
	{
		const float part = age / 0.25f;
		AddQuad( blast.origin, ( 20.0f + set.wave_radius * sqrtf( part )) * size, 0.0f, PARTICLE_SHOCKWAVE, part, 0.0f, 24.0f,
			Vector4D( 1.0f, 1.0f, 1.0f, 1.0f - part ), kRenderTransTexture );
	}

	// the burning gas glows for a moment
	if( age < 0.45f && CVAR_TO_BOOL( r_blast_fire ))
	{
		const float part = age / 0.45f;
		AddQuad( blast.origin, ( 40.0f + 60.0f * part ) * size, 0.0f, PARTICLE_FLASH, part, 0.0f, 32.0f,
			Vector4D( 1.0f, 0.5f, 0.15f, 1.0f - part ), kRenderTransAdd );
	}

	// the gas bubble pulses three times, each time weaker, and climbs while it does
	if( age < set.gas_time )
	{
		const float pulse = fabsf( sinf( age / set.gas_time * set.pulses * M_PI ));
		const float radius = ( 20.0f + set.gas_radius * sqrtf( pulse ) * ( 1.0f - 0.6f * age / set.gas_time )) * size;
		const Vector origin = blast.origin + Vector( 0.0f, 0.0f, 60.0f * age * age );
		if( origin.z < ceiling )
			AddBubble( origin, radius, 0.9f * ( 1.0f - 0.5f * age / set.gas_time ), light );
	}

	for( int i = 0; i < set.bubbles; i++ )
	{
		const int number = 1500 + i * 6;
		const float t = age - 0.5f * Random( blast, number );
		const float life = 1.5f + 2.5f * Random( blast, number + 1 );
		if( t <= 0.0f || t >= life )
			continue;

		const float yaw = Random( blast, number + 2 ) * M_PI * 2.0f;
		const float spread = ( 10.0f + 90.0f * Random( blast, number + 3 )) * size * ( 1.0f - expf( -6.0f * t ));
		const float wobble = 3.0f * sinf( t * 9.0f + yaw * 3.0f );
		const float radius = 2.0f + ( set.bubble_size - 2.0f ) * Random( blast, number + 4 ) * Random( blast, number + 4 );
		const Vector origin = blast.origin + Vector( cosf( yaw ) * spread + wobble, sinf( yaw ) * spread - wobble,
			( Random( blast, number + 5 ) - 0.4f ) * spread + ( 30.0f + 14.0f * radius ) * t );
		if( origin.z < ceiling )
			AddBubble( origin, radius, Q_min(( life - t ) * 2.0f, 1.0f ), light );
	}

	// murky water around it, more of it from the ground
	for( int i = 0; i < ( CVAR_TO_BOOL( r_blast_dust ) ? set.silt : 0 ); i++ )
	{
		const int number = 2000 + i * 6;
		const float part = age / LIFETIME;
		const float yaw = Random( blast, number ) * M_PI * 2.0f;
		const float spread = ( 20.0f + 80.0f * Random( blast, number + 1 )) * size * ( 1.0f - expf( -4.0f * age ));
		const float base = blast.grounded ? blast.floor + 12.0f : blast.origin.z - 24.0f;
		const float radius = ( 24.0f + 46.0f * sqrtf( part )) * size;
		const Vector origin( blast.origin.x + cosf( yaw ) * spread, blast.origin.y + sinf( yaw ) * spread,
			Q_min( base + 40.0f * Random( blast, number + 2 ) * size + 6.0f * age, ceiling - radius * 0.5f ));
		AddQuad( origin, radius, yaw + age * 0.15f, PARTICLE_SMOKE, part, Random( blast, number + 3 ), 40.0f,
			Vector4D( 0.17f * ( 0.25f + light.x ), 0.2f * ( 0.25f + light.y ), 0.17f * ( 0.25f + light.z ),
				( blast.grounded ? 0.8f : 0.45f ) * Q_min( age * 5.0f, 1.0f ) * ( 1.0f - part )), kRenderTransTexture );
	}

	if( !blast.open )
		return;

	// close below the surface the water is thrown up
	const float depth = blast.surface - blast.origin.z;
	const float power = bound( 0.0f, 1.0f - depth / Q_max( set.fountain_depth * size, 1.0f ), 1.0f );
	const float t = age - 0.04f - depth / 1500.0f;
	if( power <= 0.0f || t <= 0.0f )
		return;

	const Vector top( blast.origin.x, blast.origin.y, blast.surface );
	const Vector foam( 0.62f, 0.72f, 0.85f );
	const Vector white( foam.x * ( 0.55f + light.x ), foam.y * ( 0.55f + light.y ), foam.z * ( 0.55f + light.z ));
	const float speed = set.fountain_speed * sqrtf( size ) * sqrtf( power );

	// the surface bulges up to a blue dome which bursts
	if( t < set.dome_time && set.dome_radius > 0.0f )
	{
		const float part = t / set.dome_time;
		const float radius = set.dome_radius * size * ( 0.35f + 0.65f * sqrtf( part ));
		const float height = radius * ( 0.8f + 0.2f * sinf( part * M_PI ));	// round, a little taller in the middle of its life
		AddWaterDome( top, radius, height, power * ( 1.0f - part * part ), light );
	}

	// the dense heart of the burst, wide and low
	for( int i = 0; i < set.column; i++ )
	{
		const int number = 2500 + i * 6;
		const float life = 0.7f + 0.8f * Random( blast, number );
		if( t >= life )
			continue;

		const float part = t / life;
		const float yaw = Random( blast, number + 1 ) * M_PI * 2.0f;
		const float reach = Random( blast, number + 2 );
		const float out = speed * 0.28f * reach * ( 1.0f - expf( -4.0f * t ));
		const float height = Q_max( speed * ( 0.2f + 0.3f * ( 1.0f - reach ) * Random( blast, number + 3 )) * ( 1.0f - expf( -5.0f * t )) - 110.0f * t * t, 0.0f );
		const float radius = ( 9.0f + 20.0f * sqrtf( part )) * size;
		AddQuad( top + Vector( cosf( yaw ) * out, sinf( yaw ) * out, height + radius * 0.3f ), radius, yaw + t, PARTICLE_SMOKE, part,
			Random( blast, number + 4 ), 6.0f, Vector4D( white.x, white.y, white.z, 0.5f * ( 1.0f - part * part )), kRenderTransTexture );
	}

	// spikes thrown to all sides and up, thick at the foot and pointed at the head
	for( int i = 0; i < set.jets; i++ )
	{
		const int number = 3600 + i * 5;
		const float yaw = ( i + 0.8f * Random( blast, number )) * M_PI * 2.0f / set.jets * 3.0f;	// three turns around
		const float tilt = DEG2RAD( 18.0f + 66.0f * Random( blast, number + 1 ));
		const float thrust = speed * ( 0.55f + 0.45f * Random( blast, number + 2 )) * ( 0.75f + 0.25f * sinf( tilt ));
		const Vector out( cosf( yaw ) * cosf( tilt ), sinf( yaw ) * cosf( tilt ), 0.0f );
		const float rise = sinf( tilt );
		const auto position = [&]( float at ) { return top + out * ( thrust * at * 0.8f ) + Vector( 0.0f, 0.0f, Q_max( thrust * rise * at - 400.0f * at * at, 0.0f )); };

		const float fade = Q_max( 1.0f - t / 1.2f, 0.0f ) * power;
		if( fade <= 0.0f || thrust * rise * t - 400.0f * t * t <= 0.0f )
			continue;

		// many overlapping puffs, big at the foot and small at the point, make a solid finger
		for( int k = 0; k < 20; k++ )
		{
			const float along = k / 19.0f;
			const float at = t * ( 0.15f + 0.85f * along );
			const float radius = ( 5.0f + 17.0f * ( 1.0f - along ) * ( 1.0f - along ) + 6.0f * t ) * size;
			AddQuad( position( at ), radius, yaw + k * 1.7f, PARTICLE_SMOKE, Q_min( t * 0.5f, 1.0f ), Random( blast, number + 3 ) + k * 0.13f, 6.0f,
				Vector4D( white.x, white.y, white.z, fade ), kRenderTransTexture );
			if( k % 3 == 0 )
				AddQuad( position( at ), radius * 0.6f, 0.0f, PARTICLE_FLASH, 0.0f, 0.0f, 6.0f,
					Vector4D( white.x * 0.5f, white.y * 0.55f, white.z * 0.65f, 0.6f * fade ), kRenderTransAdd );
		}
		AddStreak( position( t * 1.12f ), position( t * 0.95f ), 2.0f * size, Vector4D( white.x, white.y, white.z, fade ));
	}

	// fine drops all around it, further out than the spikes
	for( int i = 0; i < set.spray; i++ )
	{
		const int number = 4000 + i * 5;
		const float yaw = Random( blast, number ) * M_PI * 2.0f;
		const float tilt = DEG2RAD( 8.0f + 80.0f * Random( blast, number + 1 ));
		const float thrust = speed * ( 0.35f + 0.85f * Random( blast, number + 2 ));
		const float height = thrust * sinf( tilt ) * t - 400.0f * t * t;
		if( height <= 0.0f || t >= 1.6f )
			continue;
		const float side = thrust * cosf( tilt ) * t;
		const float big = Random( blast, number + 3 );
		AddQuad( top + Vector( cosf( yaw ) * side, sinf( yaw ) * side, height ), ( 1.4f + 3.2f * big * big ) * size, 0.0f, PARTICLE_FLASH, 0.0f, 0.0f, 2.0f,
			Vector4D( white.x, white.y, white.z, power * ( 1.0f - t / 1.6f )), kRenderTransAdd );
	}

	// rings which run over the water
	for( int i = 0; i < set.rings; i++ )
	{
		const float part = ( t - 0.25f * i ) / 1.6f;
		if( part <= 0.0f || part >= 1.0f )
			continue;

		const float radius = ( 40.0f + 260.0f * sqrtf( part )) * size;
		const Vector at = top + Vector( 0.0f, 0.0f, 1.0f );
		const Vector points[4] = { at + Vector( -radius, -radius, 0 ), at + Vector( -radius, radius, 0 ), at + Vector( radius, radius, 0 ), at + Vector( radius, -radius, 0 ) };
		AddPoints( points, PARTICLE_SHOCKWAVE, part, 0.0f, 0.0f, Vector4D( 1.0f, 1.0f, 1.0f, power * ( 1.0f - part )), kRenderTransTexture );
	}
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
		if( blast.water )
		{
			AddWaterBlast( blast, age );
			g_blast_over_water = 0.0f;
			continue;
		}
		// big ones grow slower than their sprite
		const int variant = (int)r_blast_variant->value;
		const bool uniform = variant == BLAST_UNIFORM;
		const float wanted = bound( 0.2f, r_blast_scale->value, 2.0f ) * blast.fit;
		const float size = 0.7f * sqrtf( blast.size ) * ( uniform ? 1.0f : 0.85f + 0.3f * Random( blast, 900 )) * wanted;

		// no two look alike: more fire or more earth, a column or a flat burst
		const float fiery = variant == BLAST_FIERY ? 1.0f : variant == BLAST_EARTHY ? 0.0f : uniform ? 0.5f : Random( blast, 901 );
		const float earthy = 1.0f - 0.6f * fiery;
		const float column = variant == BLAST_COLUMN ? 1.9f : uniform ? 1.0f : 0.6f + 1.2f * Random( blast, 902 );
		const float dark = uniform ? 0.75f : 0.4f + 0.7f * Random( blast, 903 );
		// it leans to one side, and some go off a second time beside the first
		const float leanYaw = Random( blast, 905 ) * M_PI * 2.0f;
		const Vector lean = Vector( cosf( leanYaw ), sinf( leanYaw ), 0.0f ) * ( uniform ? 0.0f : 70.0f * Random( blast, 906 ) * size );
		const bool second = !uniform && Random( blast, 907 ) > 0.55f;
		const float secondDelay = 0.12f + 0.2f * Random( blast, 908 );
		const int firePuffs = !CVAR_TO_BOOL( r_blast_fire ) ? 0 : 5 + int( fiery * ( FIRE_PUFFS - 5 ));
		const int dustPuffs = !CVAR_TO_BOOL( r_blast_dust ) ? 0 : 9 + int( earthy * ( DUST_PUFFS - 9 ));
		const int ringPuffs = CVAR_TO_BOOL( r_blast_ring ) && blast.grounded ? RING_PUFFS : 0;
		const int chunks = !CVAR_TO_BOOL( r_blast_chunks ) ? 0 : CHUNKS / 3 + int(( uniform ? 0.5f : Random( blast, 904 )) * CHUNKS * 2 / 3 );

		if( age < FLASH_TIME && CVAR_TO_BOOL( r_blast_flash ))
		{
			const float part = age / FLASH_TIME;
			AddQuad( blast.origin, ( 90.0f + 120.0f * part ) * size, 0.0f, PARTICLE_FLASH, part, 0.0f, 48.0f,
				Vector4D( 1.0f, 0.82f, 0.55f, 1.0f - part ), kRenderTransAdd );
		}

		if( age < WAVE_TIME && CVAR_TO_BOOL( r_blast_wave ))
		{
			const float part = age / WAVE_TIME;
			AddQuad( blast.origin, ( 30.0f + 330.0f * sqrtf( part )) * size, 0.0f, PARTICLE_SHOCKWAVE, part, 0.0f, 24.0f,
				Vector4D( 1.0f, 1.0f, 1.0f, 1.0f - part ), kRenderTransTexture );
		}

		// the ground it stands on, or the place itself in the air
		const Vector base( blast.origin.x, blast.origin.y, blast.grounded ? blast.floor : blast.origin.z - 16.0f );
		const Vector dynamic = R_ParticleDynamicLight( blast.origin );
		// the light of the explosion itself would bleach the dust
		const Vector light( Q_min( blast.light.x + dynamic.x, 0.8f ), Q_min( blast.light.y + dynamic.y, 0.7f ), Q_min( blast.light.z + dynamic.z, 0.6f ));
		// the fire lights the dust around it for a moment
		const float glow = Q_max( 1.0f - age / FIRE_TIME, 0.0f );

		// fireball: ragged clouds of flame which swell and turn from white yellow to dark red
		for( int i = 0; i < firePuffs && age < FIRE_TIME; i++ )
		{
			const int number = 300 + i * 7;
			const bool late = second && i % 3 == 0;
			const float t = late ? age - secondDelay : age;
			const float life = FIRE_TIME * ( 0.55f + 0.45f * Random( blast, number ));
			if( t < 0.0f || t >= life )
				continue;

			const float part = t / life;
			const float yaw = Random( blast, number + 1 ) * M_PI * 2.0f;
			const float height = Random( blast, number + 2 );
			const float flat = sqrtf( 1.0f - height * height );
			const Vector direction( cosf( yaw ) * flat, sinf( yaw ) * flat, height );
			const float spread = ( 20.0f + 55.0f * Random( blast, number + 3 )) * size * ( 1.0f - expf( -9.0f * t ));
			Vector origin = base + direction * spread + Vector( 0.0f, 0.0f, ( 30.0f * size + 40.0f * t ) * column ) + lean * part;
			if( late )
				origin -= lean * 1.5f;

			AddQuad( origin, ( 22.0f + 44.0f * sqrtf( part )) * size, yaw + t * ( i & 1 ? 1.4f : -1.4f ), PARTICLE_SMOKE, part,
				Random( blast, number + 4 ), 32.0f, Vector4D( 1.0f, 0.62f - 0.48f * part, 0.2f - 0.18f * part, 0.6f * ( 1.0f - part * part )), kRenderTransAdd );
		}

		// dark earth and smoke which boil up and stay for a while
		for( int i = 0; i < dustPuffs; i++ )
		{
			const int number = i * 7;
			const float birth = 0.03f + 0.25f * Random( blast, number );
			const float life = 2.6f + 1.8f * Random( blast, number + 1 );
			const float t = age - birth;
			if( t <= 0.0f || t >= life )
				continue;

			const float yaw = Random( blast, number + 2 ) * M_PI * 2.0f;
			const float height = Random( blast, number + 3 );
			const float flat = sqrtf( 1.0f - height * height * 0.8f );
			const Vector direction( cosf( yaw ) * flat / column, sinf( yaw ) * flat / column, height * 1.5f * column );
			const float spread = ( 30.0f + 70.0f * Random( blast, number + 4 )) * size * ( 1.0f - expf( -5.0f * t ));
			const Vector origin = base + direction * spread + Vector( 0.0f, 0.0f, 14.0f * size + 18.0f * t ) + lean * Q_min( t, 2.0f ) * ( 0.4f + height );
			const float part = t / life;

			// earth below, lighter smoke above
			const float high = Q_min( height + 0.3f * part, 1.0f );
			const Vector tint = Vector( 0.30f, 0.21f, 0.13f ) * ( 1.0f - high ) + Vector( 0.50f, 0.43f, 0.34f ) * high;
			const float fire = glow * glow * ( 1.0f - 0.6f * height ) * ( 0.4f + 0.6f * fiery );
			const Vector color( dark * tint.x * ( 0.25f + light.x ) + 0.6f * fire, dark * tint.y * ( 0.25f + light.y ) + 0.28f * fire, dark * tint.z * ( 0.25f + light.z ) + 0.05f * fire );
			const float alpha = 0.85f * Q_min( t * 7.0f, 1.0f ) * ( 1.0f - part );

			AddQuad( origin, ( 26.0f + 58.0f * sqrtf( part )) * size, yaw + t * ( i & 1 ? 0.35f : -0.35f ), PARTICLE_SMOKE, part,
				Random( blast, number + 5 ), 40.0f, Vector4D( color.x, color.y, color.z, alpha ), kRenderTransTexture );
		}

		// a low wave of dust which runs outwards over the ground
		for( int i = 0; i < ringPuffs; i++ )
		{
			const int number = 500 + i * 3;
			const float life = 1.4f + 1.2f * Random( blast, number );
			if( age >= life )
				continue;

			const float part = age / life;
			const float yaw = ( i + Random( blast, number + 1 )) * M_PI * 2.0f / RING_PUFFS;
			const float reach = ( 150.0f + 110.0f * Random( blast, number + 2 )) * size * ( 1.0f - expf( -3.0f * age ));
			const float radius = ( 18.0f + 40.0f * sqrtf( part )) * size;
			const Vector origin = base + Vector( cosf( yaw ) * reach, sinf( yaw ) * reach, radius * 0.4f );

			AddQuad( origin, radius, yaw, PARTICLE_SMOKE, part, Random( blast, number + 3 ), 36.0f,
				Vector4D( 0.46f * ( 0.25f + light.x ), 0.36f * ( 0.25f + light.y ), 0.25f * ( 0.25f + light.z ), 0.6f * earthy * ( 1.0f - part )), kRenderTransTexture );
		}

		// stones and clods which fly far, tumble and come to lie
		for( int i = 0; i < chunks; i++ )
		{
			const int number = 700 + i * 9;
			const float life = 1.2f + 2.0f * Random( blast, number );
			if( age >= life )
				continue;

			const float yaw = Random( blast, number + 1 ) * M_PI * 2.0f;
			const float height = 0.15f + 0.85f * Random( blast, number + 2 );
			const float flat = sqrtf( 1.0f - height * height );
			const float speed = ( 150.0f + 430.0f * Random( blast, number + 3 )) * sqrtf( size );
			const Vector velocity = Vector( cosf( yaw ) * flat, sinf( yaw ) * flat, height ) * speed + lean * 2.0f;
			const Vector start = base + Vector( 0.0f, 0.0f, 8.0f );

			// the moment it reaches the ground again
			float fly = age;
			if( blast.grounded )
			{
				const float land = ( velocity.z + sqrtf( velocity.z * velocity.z + 2.0f * CHUNK_GRAVITY * 7.0f )) / CHUNK_GRAVITY;
				fly = Q_min( age, land );
			}
			const Vector origin = start + velocity * fly + Vector( 0.0f, 0.0f, -0.5f * CHUNK_GRAVITY * fly * fly );

			// mostly small ones, a few big
			const float big = Random( blast, number + 4 );
			const float radius = ( 1.1f + 3.4f * big * big * big ) * bound( 0.6f, wanted, 1.3f );
			const float spin = fly * ( 4.0f + 10.0f * Random( blast, number + 5 )) + yaw;
			const Vector left = GetVLeft(), up = GetVUp();
			Vector points[4];
			for( int k = 0; k < 4; k++ )
			{
				// uneven corners
				const float angle = spin + k * M_PI * 0.5f;
				const float out = radius * ( 0.45f + 0.9f * Random( blast, number + 6 + k % 3 ));
				points[k] = origin + left * ( cosf( angle ) * out ) + up * ( sinf( angle ) * out );
			}

			const float shade = 0.5f + 0.5f * Random( blast, number + 8 );
			const Vector color = Vector( 0.20f * ( 0.2f + light.x ), 0.14f * ( 0.2f + light.y ), 0.09f * ( 0.2f + light.z )) * shade;
			AddPoints( points, PARTICLE_TEXTURE, 0.0f, 0.0f, 2.0f, Vector4D( color.x, color.y, color.z, Q_min(( life - age ) * 4.0f, 1.0f )), kRenderTransTexture );
		}
	}
}
