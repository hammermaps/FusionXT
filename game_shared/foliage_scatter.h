/*
foliage_scatter.h - where the plants of a profile stand, the same on client and server
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "vector.h"
#include "matrix.h"
#include "studio.h"
#include "foliage_profiles.h"
#include <cmath>
#include <cstdint>
#include <cstring>

// Each triangle has its own random numbers: client and server walk the map in different
// orders. utils/pxmaptools/Foliage/Scene.cs spreads plants in its preview on its own terrain.
namespace foliage
{

constexpr float AREA = 1024.0f * 1024.0f;	// the density in foliage.json counts plants per this area

inline float Random( uint32_t &seed )
{
	// own generator, the places must not depend on the C library
	seed ^= seed << 13;
	seed ^= seed >> 17;
	seed ^= seed << 5;
	return ( seed >> 8 ) * ( 1.0f / 16777216.0f );
}

// smooth noise from 0 to 1, for plants that grow in groups
inline float Noise( float x, float y, uint32_t seed )
{
	const int cx = (int)floor( x ), cy = (int)floor( y );
	auto corner = [&]( int dx, int dy )
	{
		uint32_t h = ( uint32_t( cx + dx ) * 374761393u + uint32_t( cy + dy ) * 668265263u ) ^ seed;
		h = ( h ^ ( h >> 13 )) * 1274126177u;
		return (( h ^ ( h >> 16 )) & 0xFFFF ) * ( 1.0f / 65535.0f );
	};
	float u = x - cx, v = y - cy;
	u = u * u * ( 3.0f - 2.0f * u );
	v = v * v * ( 3.0f - 2.0f * v );
	const float low = corner( 0, 0 ) + ( corner( 1, 0 ) - corner( 0, 0 )) * u;
	const float high = corner( 0, 1 ) + ( corner( 1, 1 ) - corner( 0, 1 )) * u;
	return low + ( high - low ) * v;
}

// line: number of the plant among all pairs of texture and profile entry, starting with 1
// add( origin, yaw, scale ) is called for each plant on the triangle
template<class Add>
void ScatterTriangle( const Vector &v0, const Vector &v1, const Vector &v2, const CFoliageProfiles::plant_t &entry, uint32_t line, Add add )
{
	const uint32_t groups = ( (uint32_t)abs( entry.seed ) + 1 ) * 2654435761u + line;
	uint32_t seed = groups;
	for( const Vector *v : { &v0, &v1, &v2 } )
	{
		for( int i = 0; i < 3; i++ )
			seed = ( seed ^ (uint32_t)(int32_t)lround(( *v )[i] * 8.0f )) * 16777619u;
	}
	if( !seed )
		seed = 1;
	for( int i = 0; i < 3; i++ )
		Random( seed );

	const Vector e1 = v1 - v0, e2 = v2 - v0;
	const float expected = CrossProduct( e1, e2 ).Length() * 0.5f * Q_max( 0.0f, entry.density ) / AREA;
	const int count = (int)( expected + Random( seed ));
	for( int n = 0; n < count; n++ )
	{
		float u = Random( seed ), v = Random( seed );
		const float yaw = Random( seed ) * 360.0f;
		const float size = Random( seed );
		if( u + v > 1.0f )
		{
			u = 1.0f - u;
			v = 1.0f - v;
		}
		const Vector origin = v0 + e1 * u + e2 * v;
		if( entry.groups > 0.0f && Noise( origin.x / entry.groups, origin.y / entry.groups, groups ) < 0.6f )
			continue;
		add( origin, yaw, bound( 0.01f, entry.minScale + ( entry.maxScale - entry.minScale ) * size, 16.0f ));
	}
}

// who gets a place first is a matter of chance, so that the mix stays
template<class Plant>
bool PlacedBefore( const Plant &a, const Plant &b )
{
	if( a.yaw != b.yaw )
		return a.yaw < b.yaw;
	return a.origin.x != b.origin.x ? a.origin.x < b.origin.x : a.origin.y < b.origin.y;
}

// bone in the first frame of the first sequence
inline matrix3x4 Bone( const studiohdr_t *header, int num )
{
	const mstudiobone_t *bone = (const mstudiobone_t *)((const byte *)header + header->boneindex ) + num;
	float value[6];
	const mstudioanim_t *anim = nullptr;
	if( header->numseq > 0 )
	{
		const mstudioseqdesc_t *seq = (const mstudioseqdesc_t *)((const byte *)header + header->seqindex );
		if( seq->seqgroup == 0 && seq->animindex > 0 )
			anim = (const mstudioanim_t *)((const byte *)header + seq->animindex ) + num;
	}

	for( int i = 0; i < 6; i++ )
	{
		value[i] = bone->value[i];
		if( !anim || !anim->offset[i] )
			continue;
		const mstudioanimvalue_t *data = (const mstudioanimvalue_t *)((const byte *)anim + anim->offset[i] );
		if( data->num.valid > 0 )
			value[i] += data[1].value * bone->scale[i];
	}

	const matrix3x4 local( Vector( value[0], value[1], value[2] ), Radian( value[3], value[4], value[5] ));
	if( bone->parent < 0 )
		return local;
	return Bone( header, bone->parent ).ConcatTransforms( local );
}

}
