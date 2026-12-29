/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "pose_borrow.h"

// Puts the legs which "flags" (CF_BORROW_*) ask for from "source" on the pose
// of "target". False if one of the two is no model with such legs.
bool Borrow_Legs( studiohdr_t *target, studiohdr_t *source, int flags, float time, Vector pos[], Vector4D q[] );

// Legs of a running model turned by "angle" degrees, the upper body in the own
// aiming pose. Beyond 100 degrees the run cycle goes backwards.
bool Borrow_Strafe( CStudioBoneSetup &setup, studiohdr_t *header, int sequence, float cycle, float angle, Vector pos[], Vector4D q[] );

// Puts the whole sequence "name" of "source" on the pose of "target", bone by
// bone by their names. "cycle" runs from 0 to 1. "setup" has to be able to read
// the sequence groups of "source", its animations may be in further files.
bool Borrow_Body( CStudioBoneSetup &setup, studiohdr_t *target, studiohdr_t *source, const char *name, float cycle, Vector pos[], Vector4D q[] );
