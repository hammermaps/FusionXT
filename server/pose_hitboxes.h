/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "r_studioint.h"

// The bone setup of the server for this model: it loads sequences which lie in the files
// next to the model (animation.cpp). Sets up without pose parameters.
class CStudioBoneSetup &Animation_SetupFor( struct model_s *model );

// Hitboxes of ducked humans follow the borrowed legs, see pose_borrow.h. Takes
// the bone setup of the engine and returns the one to use instead.
sv_blending_interface_t *PoseHitboxes_Install( sv_blending_interface_t *engine, server_studio_api_t *studio,
	float (*transform)[3][4], float (*bones)[MAXSTUDIOBONES][3][4] );
