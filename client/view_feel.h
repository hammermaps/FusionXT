/*
view_feel.h - breathing, weapon sway, landing and smooth crouching of the first person view
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#ifndef VIEW_FEEL_H
#define VIEW_FEEL_H

struct ref_params_s;
struct cl_entity_s;

void ViewFeel_Init( void );
// moves the eye and the weapon; true when the eye jumped because the player ducked or stood up
bool ViewFeel_Apply( struct ref_params_s *pparams, struct cl_entity_s *viewmodel );

#endif
