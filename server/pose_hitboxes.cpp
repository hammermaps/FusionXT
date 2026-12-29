/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

// The engine sets up the bones as usual, then the pose of ducked humans is
// taken apart, gets the legs of the player and is put together again.

#include "extdll.h"
#include "util.h"
#include "studio.h"
#include "bs_defs.h"
#include "pose_borrow_setup.h"
#include "pose_hitboxes.h"

typedef float bone_matrix_t[3][4];	// rows, as the engine keeps them

static sv_blending_interface_t *g_engine;
static server_studio_api_t *g_studio;
static bone_matrix_t *g_transform;
static bone_matrix_t *g_bones;

static void Bone_Concat( bone_matrix_t out, const bone_matrix_t a, const bone_matrix_t b )
{
	for( int r = 0; r < 3; r++ )
	{
		for( int c = 0; c < 4; c++ )
			out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c] + ( c == 3 ? a[r][3] : 0.0f );
	}
}

// "child" seen from "parent", both without scale
static void Bone_Local( bone_matrix_t out, const bone_matrix_t parent, const bone_matrix_t child )
{
	for( int r = 0; r < 3; r++ )
	{
		for( int c = 0; c < 4; c++ )
		{
			out[r][c] = 0.0f;
			for( int k = 0; k < 3; k++ )
				out[r][c] += parent[k][r] * ( child[k][c] - ( c == 3 ? parent[k][3] : 0.0f ));
		}
	}
}

static Vector4D Bone_Quaternion( const bone_matrix_t m )
{
	Vector4D q;
	const float trace = m[0][0] + m[1][1] + m[2][2];
	if( trace > 0.0f )
	{
		const float s = sqrtf( trace + 1.0f ) * 2.0f;
		q.Init(( m[2][1] - m[1][2] ) / s, ( m[0][2] - m[2][0] ) / s, ( m[1][0] - m[0][1] ) / s, s * 0.25f );
	}
	else if( m[0][0] > m[1][1] && m[0][0] > m[2][2] )
	{
		const float s = sqrtf( 1.0f + m[0][0] - m[1][1] - m[2][2] ) * 2.0f;
		q.Init( s * 0.25f, ( m[0][1] + m[1][0] ) / s, ( m[0][2] + m[2][0] ) / s, ( m[2][1] - m[1][2] ) / s );
	}
	else if( m[1][1] > m[2][2] )
	{
		const float s = sqrtf( 1.0f + m[1][1] - m[0][0] - m[2][2] ) * 2.0f;
		q.Init(( m[0][1] + m[1][0] ) / s, s * 0.25f, ( m[1][2] + m[2][1] ) / s, ( m[0][2] - m[2][0] ) / s );
	}
	else
	{
		const float s = sqrtf( 1.0f + m[2][2] - m[0][0] - m[1][1] ) * 2.0f;
		q.Init(( m[0][2] + m[2][0] ) / s, ( m[1][2] + m[2][1] ) / s, s * 0.25f, ( m[1][0] - m[0][1] ) / s );
	}
	return q;
}

static void Bone_FromPose( bone_matrix_t out, const Vector4D &q, const Vector &p )
{
	out[0][0] = 1.0f - 2.0f * q.y * q.y - 2.0f * q.z * q.z;
	out[1][0] = 2.0f * q.x * q.y + 2.0f * q.w * q.z;
	out[2][0] = 2.0f * q.x * q.z - 2.0f * q.w * q.y;
	out[0][1] = 2.0f * q.x * q.y - 2.0f * q.w * q.z;
	out[1][1] = 1.0f - 2.0f * q.x * q.x - 2.0f * q.z * q.z;
	out[2][1] = 2.0f * q.y * q.z + 2.0f * q.w * q.x;
	out[0][2] = 2.0f * q.x * q.z + 2.0f * q.w * q.y;
	out[1][2] = 2.0f * q.y * q.z - 2.0f * q.w * q.x;
	out[2][2] = 1.0f - 2.0f * q.x * q.x - 2.0f * q.y * q.y;
	out[0][3] = p.x;
	out[1][3] = p.y;
	out[2][3] = p.z;
}

static void PoseHitboxes_SetupBones( struct model_s *model, float frame, int sequence, const vec3_t angles, const vec3_t origin,
	const byte *controller, const byte *blending, int bone, const edict_t *edict )
{
	g_engine->SV_StudioSetupBones( model, frame, sequence, angles, origin, controller, blending, bone, edict );

	// only all bones at once, as for a hit
	if( bone != -1 || !edict || FBitSet( edict->v.flags, FL_CLIENT ) || !( edict->v.iuser1 & (( CF_BORROW_MASK & ~CF_BORROW_GETUP ) | CF_STRAFE )))
		return;

	const int playerIndex = MODEL_INDEX( "models/player.mdl" );
	model_t *player = playerIndex ? (model_t *)MODEL_HANDLE( playerIndex ) : NULL;
	studiohdr_t *header = (studiohdr_t *)g_studio->Mod_Extradata( model );
	studiohdr_t *source = player ? (studiohdr_t *)g_studio->Mod_Extradata( player ) : NULL;
	const bool legs = ( edict->v.iuser1 & CF_BORROW_MASK ) != 0;
	if( !header || ( legs && !source ))
		return;

	static Vector pos[MAXSTUDIOBONES];
	static Vector4D q[MAXSTUDIOBONES];
	const mstudiobone_t *bones = (mstudiobone_t *)((byte *)header + header->boneindex);
	bone_matrix_t local;

	for( int i = 0; i < header->numbones; i++ )
	{
		Bone_Local( local, bones[i].parent < 0 ? *g_transform : g_bones[bones[i].parent], g_bones[i] );
		pos[i] = Vector( local[0][3], local[1][3], local[2][3] );
		q[i] = Bone_Quaternion( local );
	}

	if( legs && !Borrow_Legs( header, source, edict->v.iuser1, gpGlobals->time, pos, q ))
		return;

	if( edict->v.iuser1 & CF_STRAFE )
	{
		static CStudioBoneSetup setup;
		float params[MAXSTUDIOPOSEPARAM] = {};
		setup.SetStudioPointers( header, params );
		if( !Borrow_Strafe( setup, header, sequence, frame / 256.0f, Borrow_StrafeAngle( edict->v.iuser1 ), pos, q ))
			return;
	}

	// parents come before their children
	for( int i = 0; i < header->numbones; i++ )
	{
		Bone_FromPose( local, q[i], pos[i] );
		Bone_Concat( g_bones[i], bones[i].parent < 0 ? *g_transform : g_bones[bones[i].parent], local );
	}
}

sv_blending_interface_t *PoseHitboxes_Install( sv_blending_interface_t *engine, server_studio_api_t *studio,
	float (*transform)[3][4], float (*bones)[MAXSTUDIOBONES][3][4] )
{
	static sv_blending_interface_t own = { SV_BLENDING_INTERFACE_VERSION, PoseHitboxes_SetupBones };
	g_engine = engine;
	g_studio = studio;
	g_transform = transform;
	g_bones = *bones;
	return &own;
}
