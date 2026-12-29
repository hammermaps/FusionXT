/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "pose_borrow.h"

// Puts the legs of the sequence "name" of "source" at "time" on the pose of
// "target". False if one of the two is no model with such legs.
bool Borrow_Legs( studiohdr_t *target, studiohdr_t *source, const char *name, float time, Vector pos[], Vector4D q[] );
