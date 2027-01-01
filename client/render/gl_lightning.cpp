/*
gl_lightning.cpp - strokes of lightning from the weather and the maps

A stroke goes as in nature: a faint leader feels its way down with its branches, then the
channel lights up and flickers a few times. Its light throws shadows, the clouds light up,
the thunder arrives by its distance. Where it hit, the ground burns for a while. The shape
follows from a seed, so nothing else is sent (server/entities/env_thunderbolt.cpp).
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "gl_common.h"
#include "gl_local.h"
#include "gl_gpu_particles.h"
#include "gl_lightning.h"
#include "gl_effect_lights.h"
#include "gl_sky_clouds.h"
#include "gl_blast.h"
#include "const.h"
#include "event_api.h"
#include <vector>

namespace
{
	constexpr int MAX_STRIKES = 6;
	constexpr int MAX_FIRES = 10;
	constexpr int LEVELS = 7;			// the channel has 2^LEVELS pieces
	constexpr float LEADER_TIME = 0.07f;	// before the first return stroke
	constexpr int STROKES = 4;
	constexpr float SOUND_SPEED = 13500.0f;	// units per second
	constexpr unsigned int LIGHT_KEY = 0x30000000;

	struct segment_t
	{
		Vector	from, to;
		float	along;		// 0 at the cloud, 1 at the ground, when the leader gets there
		float	width;		// 1 = the main channel
		bool	branch;
	};

	struct strike_t
	{
		bool	used = false;
		float	start = 0.0f;
		float	strokes[STROKES];	// time of each after the start
		Vector	ground, top;
		std::vector<segment_t>	segments;
		float	thunderTime = -1.0f;
		float	distance = 0.0f;
		float	energy = 1.0f;
		Vector	light;		// of the map where it hit, for the dust
	};

	struct fire_t
	{
		float	start = 0.0f, end = 0.0f;
		Vector	origin;
		int		seed = 0;
		float	size = 1.0f;
		float	emberTime = 0.0f;	// the next rising ember
	};

	strike_t g_strikes[MAX_STRIKES];
	fire_t g_fires[MAX_FIRES];

	// the same numbers for the same seed
	struct Sequence
	{
		unsigned int state;
		float operator()( void )
		{
			state = state * 1664525u + 1013904223u;
			return ( state >> 8 ) / 16777216.0f;
		}
		float Signed( void ) { return ( *this )() * 2.0f - 1.0f; }
	};

	// midpoint displacement: every level halves the pieces and the size of the kinks
	void Subdivide( std::vector<Vector> &points, int levels, float kink, Sequence &random )
	{
		for( int level = 0; level < levels; level++ )
		{
			std::vector<Vector> finer;
			finer.reserve( points.size() * 2 );
			for( size_t i = 0; i + 1 < points.size(); i++ )
			{
				const Vector along = points[i + 1] - points[i];
				Vector side( random.Signed(), random.Signed(), random.Signed() * 0.4f );
				Vector middle = points[i] + along * ( 0.4f + 0.2f * random( )) + side * ( along.Length() * kink );
				finer.push_back( points[i] );
				finer.push_back( middle );
			}
			finer.push_back( points.back( ));
			points.swap( finer );
		}
	}

	void AddChannel( strike_t &strike, const Vector &from, const Vector &to, int levels, float width, float startAlong, float spanAlong, int depth, float density, Sequence &random )
	{
		std::vector<Vector> points = { from, to };
		Subdivide( points, levels, 0.22f, random );

		const int count = (int)points.size() - 1;
		for( int i = 0; i < count; i++ )
		{
			const float along = startAlong + spanAlong * ( i + 1 ) / count;
			// branches thin out to their ends, the main channel keeps its size
			const float thin = depth ? width * ( 1.0f - 0.75f * i / count ) : width;
			strike.segments.push_back( { points[i], points[i + 1], along, thin, depth > 0 } );

			if( depth < 2 && i > count / 16 && i < count - count / 8 && random() < ( depth ? 0.07f : 0.085f ) * density )
			{
				const float length = ( to - from ).Length() * ( 0.12f + 0.28f * random( )) * ( 1.0f - 0.5f * i / count );
				// downwards and away
				const Vector way = Vector( random.Signed(), random.Signed(), -0.4f - random( )).Normalize();
				AddChannel( strike, points[i], points[i] + way * length, levels - 2, thin * 0.45f, along, spanAlong * length / ( to - from ).Length(), depth + 1, density, random );
			}
		}
	}

	// 0 dark, 1 the brightest moment
	float Brightness( const strike_t &strike, float age )
	{
		float bright = 0.0f;
		for( int i = 0; i < STROKES; i++ )
		{
			const float since = age - strike.strokes[i];
			if( since >= 0.0f )
				bright = Q_max( bright, ( i ? 0.75f : 1.0f ) * exp( -since / ( i ? 0.035f : 0.06f )));
		}
		return bright;
	}

	constexpr float WAVE_TIME = 0.8f;	// of the ring on the ground of a huge one

	float LifeTime( const strike_t &strike )
	{
		return strike.strokes[STROKES - 1] + 0.25f;
	}

	void AddPoints( const Vector (&points)[4], int shape, float age, float seed, float soft, const Vector4D &color, int rendermode )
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

		CTransEntry entry;
		entry.SetRenderParticle( quad, color, tr.whiteTexture, rendermode );
		entry.ComputeViewDistance( absmin, absmax );
		RI->frame.trans_list.AddToTail( entry );
	}

	// a piece of the channel, turned to the view
	void AddSegment( const Vector &from, const Vector &to, float width, const Vector4D &color )
	{
		Vector along = to - from;
		Vector side = CrossProduct( along, GetVieworg() - from );
		if( side.Length() < 0.01f )
			return;
		side = side.Normalize() * width;
		// a little longer, so that the kinks stay closed
		const Vector over = along.Normalize() * ( width * 0.25f );
		const Vector points[4] = { from - over - side, from - over + side, to + over + side, to + over - side };
		AddPoints( points, PARTICLE_BOLT, 0.0f, 0.0f, 8.0f, color, kRenderTransAdd );
	}

	// faces the view, upright for the flames
	void AddPuff( const Vector &origin, float wide, float high, int shape, float age, float seed, const Vector4D &color, int rendermode )
	{
		const Vector left = GetVLeft() * wide, up = GetVUp() * high;
		// counterclockwise from the upper left, as the backend gives the texture coordinates
		const Vector points[4] = { origin + left + up, origin + left - up, origin - left - up, origin - left + up };
		AddPoints( points, shape, age, seed, wide * 0.5f, color, rendermode );
	}

	// a thin white shell over the wave: clear in the middle of the view, denser at its rim
	void AddDome( const Vector &center, float radius, float age )
	{
		constexpr int SLICES = 48, RINGS = 9;
		const float fade = 1.0f - age;
		// inside of it the other faces are the ones to see
		const bool inside = ( GetVieworg() - center ).Length() < radius;

		const auto point = [&]( int slice, int ring )
		{
			const float yaw = slice * M_PI * 2.0f / SLICES;
			const float up = ring * M_PI * 0.5f / RINGS;
			return center + Vector( cosf( yaw ) * cosf( up ), sinf( yaw ) * cosf( up ), sinf( up ) * 0.6f ) * radius;
		};

		for( int ring = 0; ring < RINGS; ring++ )
		{
			for( int slice = 0; slice < SLICES; slice++ )
			{
				Vector points[4] = { point( slice, ring ), point( slice + 1, ring ), point( slice + 1, ring + 1 ), point( slice, ring + 1 ) };
				const Vector middle = ( points[0] + points[1] + points[2] + points[3] ) * 0.25f;
				Vector normal = middle - center;
				normal.z /= 0.36f;	// it is flattened
				const float facing = fabs( DotProduct( normal.Normalize(), ( GetVieworg() - middle ).Normalize( )));
				const float rim = ( 1.0f - facing ) * ( 1.0f - facing );
				if( inside )
					std::swap( points[1], points[3] );
				AddPoints( points, PARTICLE_PLAIN, age, 0.0f, 24.0f, Vector4D( 0.92f, 0.95f, 1.0f, ( 0.008f + 0.085f * rim ) * fade ), kRenderTransAdd );
			}
		}
	}

	float Random( int seed, int number )
	{
		Sequence random = { (unsigned int)( seed * 7919 + number * 104729 ) };
		random();
		return random();
	}

	void StartFire( const lightning_params_t &params, float time )
	{
		fire_t *slot = &g_fires[0];
		for( fire_t &fire : g_fires )
		{
			// the server sends it again to players who join
			if( fire.end > time && ( fire.origin - params.ground ).Length() < 8.0f )
				slot = &fire;
			else if( fire.end < slot->end )
				slot = &fire;
		}
		slot->origin = params.ground;
		slot->start = time;
		slot->emberTime = time;
		slot->end = time + params.fireTime;
		slot->seed = params.seed;
		slot->size = bound( 0.6f, sqrtf( params.energy ), 2.0f );
	}
}

void Lightning_Clear( void )
{
	for( strike_t &strike : g_strikes )
		strike = strike_t();
	for( fire_t &fire : g_fires )
		fire = fire_t();
}

void Lightning_Start( const lightning_params_t &params )
{
	const float time = GET_CLIENT_TIME();

	if( FBitSet( params.parts, LIGHTNING_FIRE ) && params.fireTime > 0.0f )
		StartFire( params, time );
	if( !FBitSet( params.parts, LIGHTNING_BOLT ))
		return;

	strike_t *slot = &g_strikes[0];
	for( strike_t &strike : g_strikes )
	{
		if( !strike.used || strike.start < slot->start )
			slot = &strike;
		if( !strike.used )
			break;
	}

	Sequence random = { (unsigned int)params.seed * 2654435761u };
	slot->used = true;
	slot->start = time;
	slot->ground = params.ground;
	slot->top = params.top;
	slot->energy = params.energy;
	slot->light = R_ParticleMapLight( params.ground + Vector( 0.0f, 0.0f, 24.0f ));
	slot->segments.clear();
	float when = LEADER_TIME;
	for( int i = 0; i < STROKES; i++ )
	{
		slot->strokes[i] = when;
		when += 0.05f + 0.13f * random();
	}
	AddChannel( *slot, params.top, params.ground, LEVELS, 1.0f, 0.0f, 1.0f, 0, bound( 0.5f, sqrtf( params.energy ), 1.7f ), random );

	slot->distance = ( params.ground - tr.cached_vieworigin ).Length();
	slot->thunderTime = time + LEADER_TIME + slot->distance / SOUND_SPEED;

	const float size = sqrtf( params.energy );

	const Vector way = params.ground - tr.cached_vieworigin;
	R_SkyCloudsFlash( Vector( way.x, way.y, Q_max( way.Length2D() * 0.35f, 200.0f )).Normalize( ));
	// close ones shake the view and ring in the ears
	// the ground trembles around the spot, the stronger the stroke the wider
	Blast_Quake( params.ground, Q_min( 0.6f * size * size, 1.6f ), 1100.0f * size + 200.0f, 0.3f + 0.6f * size * size * 0.6f );

	const float reach = 900.0f * size;
	if( slot->distance < reach )
		Blast_Wave( params.ground, size * ( 1.0f + ( reach - slot->distance ) / reach ));
}

void Lightning_Think( void )
{
	const float time = GET_CLIENT_TIME();
	const cl_entity_t *player = gEngfuncs.GetLocalPlayer();

	for( fire_t &fire : g_fires )
	{
		if( time >= fire.end || time < fire.emberTime )
			continue;
		fire.emberTime = time + 0.12f;

		spark_burst_t ember;
		ember.origin = fire.origin + Vector( RANDOM_FLOAT( -24.0f, 24.0f ), RANDOM_FLOAT( -24.0f, 24.0f ), 8.0f ) * fire.size;
		ember.normal = Vector( 0.0f, 0.0f, 1.0f );
		ember.speed = 35.0f;
		ember.focus = 2.0f;
		ember.gravity = -30.0f;
		ember.width = 1.6f;
		R_EmitGpuSparks( ember );
	}

	for( strike_t &strike : g_strikes )
	{
		if( !strike.used || strike.thunderTime < 0.0f || time < strike.thunderTime )
			continue;
		strike.thunderTime = -1.0f;
		if( !player )
			continue;

		// a strong one carries farther and sounds deeper
		const float heard = strike.distance / sqrtf( strike.energy );
		const char *name = heard < 1200.0f ? "weather/thunder_close.wav"
			: heard < 4000.0f ? "weather/thunder_mid.wav" : "weather/thunder_far.wav";
		const float volume = bound( 0.25f, ( 1.2f - heard / 9000.0f ) * sqrtf( strike.energy ), 1.0f );
		const int pitch = bound( 70, int( 110.0f - 18.0f * strike.energy ) + RANDOM_LONG( -8, 8 ), 125 );
		gEngfuncs.pEventAPI->EV_PlaySound( player->index, (float *)&tr.cached_vieworigin, CHAN_STATIC, name, volume, ATTN_NONE,
			0, pitch );
	}
}

void Lightning_AddLights( void )
{
	const float time = GET_CLIENT_TIME();
	const Vector white( 0.75f, 0.8f, 1.0f );

	for( int i = 0; i < MAX_STRIKES; i++ )
	{
		const strike_t &strike = g_strikes[i];
		if( !strike.used || time - strike.start > LifeTime( strike ))
			continue;
		const float bright = Brightness( strike, time - strike.start );
		if( bright < 0.03f )
			continue;

		// high above the spot for the land around with its shadows, and one close to the ground
		const float height = Q_min( strike.top.z - strike.ground.z, 700.0f );
		EffectLights_AddLight( LIGHT_KEY + i * 2, strike.ground + Vector( 0.0f, 0.0f, height ), 3500.0f * sqrtf( strike.energy ), white * ( 7.0f * bright * sqrtf( strike.energy )), true );
		EffectLights_AddLight( LIGHT_KEY + i * 2 + 1, strike.ground + Vector( 0.0f, 0.0f, 32.0f ), 500.0f * sqrtf( strike.energy ), white * ( 5.0f * bright * sqrtf( strike.energy )), false );
	}

	for( int i = 0; i < MAX_FIRES; i++ )
	{
		const fire_t &fire = g_fires[i];
		if( time >= fire.end || time < fire.start )
			continue;
		const float strength = Q_min(( fire.end - time ) / 3.0f, 1.0f ) * ( 0.8f + 0.2f * sinf( time * 13.0f + i ) * sinf( time * 7.3f ));
		EffectLights_AddLight( LIGHT_KEY + 0x100 + i, fire.origin + Vector( 0.0f, 0.0f, 24.0f ), 220.0f * fire.size,
			Vector( 2.0f, 0.9f, 0.3f ) * strength, false );
	}
}

void Lightning_AddToDrawList( void )
{
	const float time = GET_CLIENT_TIME();

	for( strike_t &strike : g_strikes )
	{
		const float age = time - strike.start;
		if( !strike.used || age < 0.0f )
			continue;
		const float size = sqrtf( strike.energy );

		// a huge one sends a wave along the ground, with dust
		const float wave = ( age - LEADER_TIME ) / WAVE_TIME;
		if( strike.energy >= 2.0f && wave >= 0.0f && wave < 1.0f )
		{
			const float reach = 200.0f * strike.energy;
			const float radius = reach * ( 0.1f + 0.9f * sqrtf( wave ));
			const Vector center = strike.ground + Vector( 0.0f, 0.0f, 10.0f );
			const Vector ring[4] = { center + Vector( -radius, radius, 0 ), center + Vector( -radius, -radius, 0 ),
				center + Vector( radius, -radius, 0 ), center + Vector( radius, radius, 0 ) };
			AddPoints( ring, PARTICLE_SHOCKWAVE, wave, 0.0f, 0.0f, Vector4D( 1.0f, 1.0f, 1.0f, 1.0f - wave ), kRenderTransTexture );
			AddDome( center, radius, wave );
			const Vector dust( 0.55f * Q_min( strike.light.x, 0.8f ), 0.47f * Q_min( strike.light.y, 0.8f ), 0.4f * Q_min( strike.light.z, 0.8f ));
			for( int i = 0; i < 44; i++ )
			{
				const float yaw = ( i + Random( i, 3 )) * M_PI * 2.0f / 44.0f;
				const float puff = 12.0f + 40.0f * wave * ( 0.4f + 1.2f * Random( i, 7 ));
				AddPuff( center + Vector( cosf( yaw ) * radius * 0.85f, sinf( yaw ) * radius * 0.85f, puff * 0.4f ), puff, puff * 0.7f,
					PARTICLE_SMOKE, wave, Random( i, 11 ), Vector4D( dust.x, dust.y, dust.z, 0.55f * ( 1.0f - wave )), kRenderTransTexture );
			}
		}
		if( age > LifeTime( strike ))
			continue;

		const bool leader = age < LEADER_TIME;
		const float reached = leader ? age / LEADER_TIME : 1.0f;
		const float bright = leader ? 0.18f : Brightness( strike, age );
		// only the first stroke goes through the branches
		const float branchBright = leader ? 0.18f : exp( -( age - LEADER_TIME ) / 0.09f );

		for( const segment_t &segment : strike.segments )
		{
			if( segment.along > reached )
				continue;
			const float light = segment.branch ? branchBright * 0.6f : bright;
			if( light < 0.02f )
				continue;
			// far away it still covers a pixel or two
			const float distance = ( segment.from - GetVieworg( )).Length();
			const float core = Q_max( 1.8f * size * segment.width, distance * 0.0012f * size * segment.width );
			AddSegment( segment.from, segment.to, core * 9.0f, Vector4D( 0.35f, 0.42f, 1.0f, 0.22f * light ));
			AddSegment( segment.from, segment.to, core, Vector4D( 0.85f, 0.9f, 1.0f, light ));
		}

		if( !leader && bright > 0.05f )
		{
			// the glare where it hits and where it leaves the cloud
			AddPuff( strike.ground + Vector( 0.0f, 0.0f, 8.0f ), 90.0f * size * bright, 90.0f * size * bright, PARTICLE_FLASH, 0.0f, 0.0f,
				Vector4D( 0.7f, 0.78f, 1.0f, bright ), kRenderTransAdd );
			AddPuff( strike.top, 420.0f * size, 200.0f * size, PARTICLE_FLASH, 0.0f, 0.0f, Vector4D( 0.45f, 0.5f, 0.9f, 0.45f * bright ), kRenderTransAdd );
		}
	}

	for( const fire_t &fire : g_fires )
	{
		if( time >= fire.end || time < fire.start )
			continue;
		const float strength = Q_min(( fire.end - time ) / 3.0f, 1.0f ) * Q_min(( time - fire.start ) * 2.0f, 1.0f );

		// flames: each one grows, flickers and starts again
		for( int i = 0; i < 9; i++ )
		{
			const float beat = 0.5f + 0.5f * Random( fire.seed, i );
			const float part = fmodf( time / beat + Random( fire.seed, i + 20 ), 1.0f );
			const Vector spread( ( Random( fire.seed, i + 40 ) - 0.5f ) * 56.0f * fire.size, ( Random( fire.seed, i + 60 ) - 0.5f ) * 56.0f * fire.size, 0.0f );
			const float size = ( 10.0f + 12.0f * Random( fire.seed, i + 80 )) * fire.size * strength * ( 1.0f - 0.5f * part );
			AddPuff( fire.origin + spread + Vector( 0.0f, 0.0f, size * 1.5f + part * 14.0f ), size, size * 1.7f, PARTICLE_FIRE, part,
				Random( fire.seed, i ), Vector4D( 1.0f, 1.0f, 1.0f, ( 1.0f - part * part ) * strength ), kRenderTransAdd );
		}
		// smoke above them
		for( int i = 0; i < 6; i++ )
		{
			const float part = fmodf( time / 2.4f + i / 6.0f, 1.0f );
			const float size = ( 14.0f + 38.0f * part ) * fire.size;
			const Vector drift( sinf( i * 2.4f ) * 30.0f * part, cosf( i * 1.7f ) * 30.0f * part, 30.0f + 130.0f * part );
			AddPuff( fire.origin + drift, size, size, PARTICLE_SMOKE, part, Random( fire.seed, i + 100 ),
				Vector4D( 0.12f, 0.11f, 0.1f, 0.5f * strength * sinf( part * M_PI )), kRenderTransTexture );
		}
	}
}
