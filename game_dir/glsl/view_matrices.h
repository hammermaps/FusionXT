/*
view_matrices.h - matrices of the view, written by GL_SyncViewMatrices
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#ifndef VIEW_MATRICES_H
#define VIEW_MATRICES_H

layout( std140, binding = 0 ) uniform ViewMatrices
{
	mat4	view_Projection;
	mat4	view_ModelView;
	mat4	view_ModelViewProjection;
};

#endif
