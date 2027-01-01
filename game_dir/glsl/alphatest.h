/*
alphatest.h - the alpha test of the renderer, set by GL_AlphaTest and GL_AlphaFunc
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#ifndef ALPHATEST_H
#define ALPHATEST_H

layout( std140, binding = 1 ) uniform AlphaTestState
{
	float	alpha_Limit;	// very low while the test is off
};

void AlphaTest( const in float alpha )
{
	if( alpha < alpha_Limit )
		discard;
}

#endif
