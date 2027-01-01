/*
view_feel.cpp - breathing, weapon sway, landing and smooth crouching of the first person view
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later

Only what is drawn changes: the eye moves, never the view angles, so shots go where the crosshair is.
*/

#include "hud.h"
#include "utils.h"
#include "ref_params.h"
#include "view_feel.h"

namespace
{
	cvar_t	*cl_viewfeel, *cl_view_breath, *cl_view_sway, *cl_view_jump, *cl_view_crouch;

	struct state_t
	{
		float	time = -1.0f;
		float	viewheight = 0.0f, eye = 0.0f, fallSpeed = 0.0f;
		bool	onground = true;
		float	crouch = 0.0f;					// the eye still has this far to go after ducking
		float	dip = 0.0f, dipSpeed = 0.0f;	// a spring: knees after a jump
		float	breathPhase = 0.0f, exertion = 0.0f;
		float	swayYaw = 0.0f, swayPitch = 0.0f;
		Vector	angles;
	} g_feel;

	float Scale( const cvar_t *cvar )
	{
		return cl_viewfeel->value != 0.0f ? bound( 0.0f, cvar->value, 2.0f ) : 0.0f;
	}
}

void ViewFeel_Init( void )
{
	cl_viewfeel = CVAR_REGISTER( "cl_viewfeel", "1", FCVAR_ARCHIVE );
	cl_view_breath = CVAR_REGISTER( "cl_view_breath", "1", FCVAR_ARCHIVE );
	cl_view_sway = CVAR_REGISTER( "cl_view_sway", "1", FCVAR_ARCHIVE );
	cl_view_jump = CVAR_REGISTER( "cl_view_jump", "1", FCVAR_ARCHIVE );
	cl_view_crouch = CVAR_REGISTER( "cl_view_crouch", "1", FCVAR_ARCHIVE );
}

bool ViewFeel_Apply( struct ref_params_s *pparams, struct cl_entity_s *viewmodel )
{
	const float dt = Q_min( pparams->frametime, 0.05f );
	const float viewheight = pparams->viewheight[2];
	const float eye = pparams->simorg[2] + viewheight;
	const Vector angles = pparams->cl_viewangles;
	const Vector velocity = pparams->simvel;
	const bool onground = pparams->onground != 0;
	const bool alive = pparams->health > 0;

	// after a pause, a level change or a load nothing carries over
	if( g_feel.time < 0.0f || fabs( pparams->time - g_feel.time ) > 0.5f || !alive )
	{
		g_feel = state_t();
		g_feel.time = pparams->time;
		g_feel.viewheight = viewheight;
		g_feel.eye = eye;
		g_feel.onground = onground;
		g_feel.angles = angles;
		return false;
	}

	// the hull changes at once: the eye follows smoothly
	const bool ducked = fabs( viewheight - g_feel.viewheight ) > 6.0f;
	const float duckScale = cl_viewfeel->value != 0.0f && cl_view_crouch->value > 0.0f ? 1.0f : 0.0f;
	if( ducked && duckScale > 0.0f )
		g_feel.crouch = bound( -40.0f, g_feel.crouch + g_feel.eye + velocity.z * dt - eye, 40.0f );
	g_feel.crouch *= exp( -dt * 11.0f / bound( 0.25f, cl_view_crouch->value, 2.0f )) * duckScale;

	// the knees give way when jumping off and more when landing
	const float jump = Scale( cl_view_jump );
	if( pparams->waterlevel < 2 )
	{
		if( g_feel.onground && !onground && velocity.z > 150.0f )
			g_feel.dipSpeed -= 170.0f * jump;
		else if( !g_feel.onground && onground && g_feel.fallSpeed > 100.0f )
			g_feel.dipSpeed -= Q_min( g_feel.fallSpeed * 0.95f, 460.0f ) * jump;
	}
	g_feel.dipSpeed += ( -150.0f * g_feel.dip - 19.0f * g_feel.dipSpeed ) * dt;
	g_feel.dip = bound( -14.0f, g_feel.dip + g_feel.dipSpeed * dt, 6.0f );

	// breathing, deeper and faster for a while after running
	const float running = onground ? bound( 0.0f, ( velocity.Length2D() - 180.0f ) / 120.0f, 1.0f ) : 0.0f;
	g_feel.exertion += ( running - g_feel.exertion ) * Q_min( dt * ( running > g_feel.exertion ? 0.35f : 0.18f ), 1.0f );
	g_feel.breathPhase = fmod( g_feel.breathPhase + dt * 2.0f * M_PI * ( 0.24f + 0.3f * g_feel.exertion ), 2.0f * M_PI );
	// the head bobs while walking, under water there is no breath
	const float still = 1.0f - 0.7f * bound( 0.0f, velocity.Length2D() / 200.0f, 1.0f );
	const float breath = pparams->waterlevel >= 3 ? 0.0f : Scale( cl_view_breath ) * ( 1.0f + 1.5f * g_feel.exertion );
	const float chest = sin( g_feel.breathPhase );

	// the weapon trails behind when the player turns and then catches up
	const float sway = Scale( cl_view_sway );
	const float turnYaw = AngleNormalize( angles[YAW] - g_feel.angles[YAW] );
	const float turnPitch = AngleNormalize( angles[PITCH] - g_feel.angles[PITCH] );
	if( fabs( turnYaw ) < 60.0f && fabs( turnPitch ) < 60.0f )	// not teleported
	{
		g_feel.swayYaw = bound( -6.0f, g_feel.swayYaw - turnYaw * 0.18f, 6.0f );
		g_feel.swayPitch = bound( -4.0f, g_feel.swayPitch - turnPitch * 0.14f, 4.0f );
	}
	g_feel.swayYaw *= exp( -dt * 9.0f );
	g_feel.swayPitch *= exp( -dt * 9.0f );

	g_feel.time = pparams->time;
	g_feel.viewheight = viewheight;
	g_feel.eye = eye;
	g_feel.onground = onground;
	g_feel.fallSpeed = onground ? 0.0f : Q_max( -velocity.z, 0.0f );
	g_feel.angles = angles;

	const float eyeMove = g_feel.crouch + g_feel.dip + chest * 0.45f * breath * still;
	pparams->vieworg[2] += eyeMove;

	// the weapon stays with the eye and moves a little on its own
	viewmodel->origin.z += eyeMove + g_feel.dip * 0.25f + sin( g_feel.breathPhase - 0.8f ) * 0.18f * breath;
	viewmodel->angles[PITCH] += sin( g_feel.breathPhase - 0.5f ) * 0.35f * breath - g_feel.dip * 0.3f + g_feel.swayPitch * sway;
	viewmodel->angles[YAW] += sin( g_feel.breathPhase * 0.5f ) * 0.2f * breath + g_feel.swayYaw * sway;
	viewmodel->angles[ROLL] += g_feel.swayYaw * sway * 0.6f;
	viewmodel->origin = viewmodel->origin + Vector( pparams->right ) * ( g_feel.swayYaw * sway * 0.08f );

	return ducked && duckScale > 0.0f;
}
