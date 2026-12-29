/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

// Legs borrowed from the player model: human models without own animations
// duck and crawl with the ones of models/player.mdl. The server says it in
// pev->iuser1, the client puts the legs on while it sets up the bones.

#pragma once
#include <ctype.h>
#include <math.h>
#include <string.h>

#define CF_BORROW_CROUCH	(1<<12)		// stands ducked
#define CF_BORROW_CRAWL		(1<<13)		// moves ducked
#define CF_BORROW_JUMP		(1<<14)		// in the air
#define CF_BORROW_GETUP		(1<<15)		// gets up, whole body of the engineer, pev->frame says how far
#define CF_BORROW_MASK		( CF_BORROW_CROUCH | CF_BORROW_CRAWL | CF_BORROW_JUMP | CF_BORROW_GETUP )
// walks sideways or backwards, the upper body aims ahead
#define CF_STRAFE		(1<<16)
#define CF_STRAFE_SHIFT		17		// 8 bits: direction of the legs, against the own one

inline int Borrow_PackStrafe( float degrees )
{
	const int steps = (int)floorf( degrees * 256.0f / 360.0f + 0.5f ) & 255;
	return CF_STRAFE | ( steps << CF_STRAFE_SHIFT );
}

// -180 to 180, to the left is positive
inline float Borrow_StrafeAngle( int flags )
{
	const int steps = ( flags >> CF_STRAFE_SHIFT ) & 255;
	return ( steps > 127 ? steps - 256 : steps ) * 360.0f / 256.0f;
}

#define CF_STRAFE_MASK		( CF_STRAFE | ( 255 << CF_STRAFE_SHIFT ))
#define BORROW_GETUP_MODEL	"models/hgrunt_torch.mdl"

// the same bone in the other skeletons of Half-Life: "Bip02", "Thigh", "Calf"
inline void Borrow_BoneName( const char *name, char *out, size_t size )
{
	size_t i = 0;
	for( ; name[i] && i + 1 < size; i++ )
		out[i] = (char)tolower( (unsigned char)name[i] );
	out[i] = '\0';

	if( !strncmp( out, "bip0", 4 ) && out[4] )
		out[4] = '1';

	static const char *const names[][2] = {
		{ "bip01 l thigh", "bip01 l leg" }, { "bip01 r thigh", "bip01 r leg" },
		{ "bip01 l calf", "bip01 l leg1" }, { "bip01 r calf", "bip01 r leg1" },
	};
	for( const auto &pair : names )
	{
		if( !strcmp( out, pair[0] ) && strlen( pair[1] ) < size )
			strcpy( out, pair[1] );
	}
}

// only the legs are borrowed, the upper body keeps its weapon
inline bool Borrow_IsLegBone( const char *normalized )
{
	static const char *const bones[] = { "bip01", "bip01 pelvis", "bip01 l leg", "bip01 l leg1", "bip01 l foot",
		"bip01 r leg", "bip01 r leg1", "bip01 r foot" };
	for( const char *bone : bones )
	{
		if( !strcmp( normalized, bone ))
			return true;
	}
	return false;
}
