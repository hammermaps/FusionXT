/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "mathlib.h"
#include "const.h"
#include <studio.h>
#include "com_model.h"
#include "stringlib.h"
#include "bs_defs.h"
#include "pose_borrow_setup.h"

static mstudiobone_t *Borrow_Bones( studiohdr_t *header )
{
	return (mstudiobone_t *)((byte *)header + header->boneindex);
}

static int Borrow_FindBone( studiohdr_t *header, const char *wanted )
{
	char name[32];
	for( int i = 0; i < header->numbones; i++ )
	{
		Borrow_BoneName( Borrow_Bones( header )[i].name, name, sizeof( name ));
		if( !strcmp( name, wanted ))
			return i;
	}
	return -1;
}

// height of the lower ankle in this pose, false if the model has no two feet
static bool Borrow_FootHeight( studiohdr_t *header, const Vector pos[], const Vector4D q[], float &height )
{
	static const char *const feet[] = { "bip01 l foot", "bip01 r foot" };
	const mstudiobone_t *bones = Borrow_Bones( header );
	for( int i = 0; i < 2; i++ )
	{
		int bone = Borrow_FindBone( header, feet[i] );
		if( bone < 0 )
			return false;
		Vector point = pos[bone];
		for( bone = bones[bone].parent; bone >= 0; bone = bones[bone].parent )
			point = matrix3x4( pos[bone], q[bone] ).VectorTransform( point );
		if( i == 0 || point.z < height )
			height = point.z;
	}
	return true;
}

bool Borrow_Legs( studiohdr_t *target, studiohdr_t *source, int flags, float time, Vector pos[], Vector4D q[] )
{
	if( !target || !source )
		return false;

	const bool jump = ( flags & CF_BORROW_JUMP ) != 0;
	const char *name = jump ? "jump" : ( flags & CF_BORROW_CRAWL ) ? "crawl" : "crouch_idle";

	// the feet stay where the own pose has them
	float ground;
	const int hips = Borrow_FindBone( target, "bip01" );
	if( hips < 0 || !Borrow_FootHeight( target, pos, q, ground ))
		return false;

	const mstudioseqdesc_t *sequences = (mstudioseqdesc_t *)((byte *)source + source->seqindex);
	int sequence = 0;
	while( sequence < source->numseq && Q_stricmp( sequences[sequence].label, name ))
		sequence++;
	if( sequence == source->numseq )
		return false;

	static CStudioBoneSetup setup;
	static Vector sourcePos[MAXSTUDIOBONES];
	static Vector4D sourceQ[MAXSTUDIOBONES];
	float params[MAXSTUDIOPOSEPARAM] = {};

	setup.SetStudioPointers( source, params );
	const int frames = setup.LocalMaxFrame( sequence );
	float cycle = frames > 0 ? time * setup.LocalFPS( sequence ) / frames : 0.0f;
	cycle -= floorf( cycle );
	if( jump )
		cycle = 0.4f;	// held with the legs drawn up
	setup.InitPose( sourcePos, sourceQ );
	setup.AccumulatePose( NULL, sourcePos, sourceQ, sequence, cycle, 1.0f );

	const mstudiobone_t *bones = Borrow_Bones( target );
	char bone[32];
	for( int i = 0; i < target->numbones; i++ )
	{
		Borrow_BoneName( bones[i].name, bone, sizeof( bone ));
		if( !Borrow_IsLegBone( bone ))
			continue;
		const int from = Borrow_FindBone( source, bone );
		if( from < 0 )
			continue;

		q[i] = sourceQ[from];
	}

	float feet;
	// in the air the hips stay, the feet come up
	if( !jump && Borrow_FootHeight( target, pos, q, feet ))
		pos[hips].z += ground - feet;
	return true;
}

static Vector4D Borrow_QuatMul( const Vector4D &a, const Vector4D &b )
{
	Vector4D r;
	r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
	r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
	r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
	r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
	return r;
}

bool Borrow_Body( CStudioBoneSetup &setup, studiohdr_t *target, studiohdr_t *source, const char *name, float cycle, Vector pos[], Vector4D q[] )
{
	if( !target || !source )
		return false;

	const mstudioseqdesc_t *sequences = (mstudioseqdesc_t *)((byte *)source + source->seqindex);
	int sequence = 0;
	while( sequence < source->numseq && Q_stricmp( sequences[sequence].label, name ))
		sequence++;
	if( sequence == source->numseq )
		return false;

	static Vector sourcePos[MAXSTUDIOBONES];
	static Vector4D sourceQ[MAXSTUDIOBONES];
	float params[MAXSTUDIOPOSEPARAM] = {};

	setup.SetStudioPointers( source, params );
	setup.InitPose( sourcePos, sourceQ );
	setup.AccumulatePose( NULL, sourcePos, sourceQ, sequence, bound( 0.0f, cycle, 0.999f ), 1.0f );

	// The skeletons don't have the same bones in between, so the directions in
	// the model are compared and not those to the parent.
	static Vector4D sourceWorld[MAXSTUDIOBONES];
	static Vector4D targetWorld[MAXSTUDIOBONES];
	const mstudiobone_t *from = Borrow_Bones( source );
	for( int i = 0; i < source->numbones; i++ )
		sourceWorld[i] = from[i].parent < 0 ? sourceQ[i] : Borrow_QuatMul( sourceWorld[from[i].parent], sourceQ[i] );

	const mstudiobone_t *bones = Borrow_Bones( target );
	char bone[32];
	for( int i = 0; i < target->numbones; i++ )
	{
		const int parent = bones[i].parent;
		Borrow_BoneName( bones[i].name, bone, sizeof( bone ));
		const int match = strncmp( bone, "bip01", 5 ) ? -1 : Borrow_FindBone( source, bone );
		if( match >= 0 )
		{
			Vector4D inverse( 0.0f, 0.0f, 0.0f, 1.0f );
			if( parent >= 0 )
				inverse.Init( -targetWorld[parent].x, -targetWorld[parent].y, -targetWorld[parent].z, targetWorld[parent].w );
			q[i] = Borrow_QuatMul( inverse, sourceWorld[match] );
			if( parent < 0 )
				pos[i] = sourcePos[match];	// where the body is
		}
		targetWorld[i] = parent < 0 ? q[i] : Borrow_QuatMul( targetWorld[parent], q[i] );
	}
	return true;
}

static int Borrow_FindSequence( studiohdr_t *header, const char *name )
{
	const mstudioseqdesc_t *sequences = (mstudioseqdesc_t *)((byte *)header + header->seqindex);
	for( int i = 0; i < header->numseq; i++ )
	{
		if( !Q_stricmp( sequences[i].label, name ))
			return i;
	}
	return -1;
}

bool Borrow_Strafe( CStudioBoneSetup &setup, studiohdr_t *header, int sequence, float cycle, float angle, Vector pos[], Vector4D q[] )
{
	const int pelvis = header ? Borrow_FindBone( header, "bip01 pelvis" ) : -1;
	const int spine = header ? Borrow_FindBone( header, "bip01 spine" ) : -1;
	if( pelvis < 0 || spine < 0 )
		return false;

	// which bones are above the hips, which below; parents come first
	const mstudiobone_t *bones = Borrow_Bones( header );
	bool lower[MAXSTUDIOBONES] = {};
	bool upper[MAXSTUDIOBONES] = {};
	for( int i = 0; i < header->numbones; i++ )
	{
		const int parent = bones[i].parent;
		upper[i] = i == spine || ( parent >= 0 && upper[parent] );
		lower[i] = !upper[i] && ( i == pelvis || ( parent >= 0 && lower[parent] ));
	}

	static Vector otherPos[MAXSTUDIOBONES];
	static Vector4D otherQ[MAXSTUDIOBONES];
	if( fabsf( angle ) > 100.0f )
	{
		setup.InitPose( otherPos, otherQ );
		setup.AccumulatePose( NULL, otherPos, otherQ, sequence, bound( 0.0f, 1.0f - cycle, 0.999f ), 1.0f );
		for( int i = 0; i < header->numbones; i++ )
		{
			if( lower[i] )
				q[i] = otherQ[i];
		}
		angle += angle > 0.0f ? -180.0f : 180.0f;
	}

	// the soldiers have "combatidle", the guards aim while they shoot
	int aim = Borrow_FindSequence( header, "combatidle" );
	float aimCycle = 0.0f;
	if( aim < 0 )
	{
		aim = Borrow_FindSequence( header, "shootgun" );
		aimCycle = 0.15f;	// the shot: the arm is stretched out, later it looks at the gun
	}
	static Vector4D aimWorld[MAXSTUDIOBONES];
	if( aim >= 0 )
	{
		setup.InitPose( otherPos, otherQ );
		setup.AccumulatePose( NULL, otherPos, otherQ, aim, aimCycle, 1.0f );
		for( int i = 0; i < header->numbones; i++ )
			aimWorld[i] = bones[i].parent < 0 ? otherQ[i] : Borrow_QuatMul( aimWorld[bones[i].parent], otherQ[i] );
	}

	const float half = angle * ( (float)M_PI / 360.0f );
	const Vector4D turn( 0.0f, 0.0f, sinf( half ), cosf( half ));
	static Vector4D world[MAXSTUDIOBONES];
	for( int i = 0; i < header->numbones; i++ )
	{
		const int parent = bones[i].parent;
		// the pose as it is, in the space of the model
		static Vector4D original[MAXSTUDIOBONES];
		original[i] = parent < 0 ? q[i] : Borrow_QuatMul( original[parent], q[i] );
		if( upper[i] && aim >= 0 )
			world[i] = aimWorld[i];
		else if( lower[i] )
			world[i] = Borrow_QuatMul( turn, original[i] );
		else world[i] = original[i];

		if( parent < 0 )
			q[i] = world[i];
		else
		{
			const Vector4D inverse( -world[parent].x, -world[parent].y, -world[parent].z, world[parent].w );
			q[i] = Borrow_QuatMul( inverse, world[i] );
		}
	}
	return true;
}
