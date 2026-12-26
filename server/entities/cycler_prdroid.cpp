/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*
*	This product contains software technology licensed from Id
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc.
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
// cycler_prdroid: the floating probe droid as a decoration that plays its sequences.
// Ported from halflife-featureful.

#include "cycler.h"
#include "filesystem_utils.h"

class CCyclerProbe : public CCycler
{
	DECLARE_CLASS( CCyclerProbe, CCycler );
public:
	void Spawn( void )
	{
		if( !fs::FileExists( "models/prdroid.mdl" ))
		{
			ALERT( at_warning, "cycler_prdroid: models/prdroid.mdl is missing\n" );
			UTIL_Remove( this );
			return;
		}

		SetAbsOrigin( GetAbsOrigin() + Vector( 0, 0, 16 ));
		GenericCyclerSpawn( (char *)"models/prdroid.mdl", Vector( -16, -16, -16 ), Vector( 16, 16, 16 ));
	}
};

LINK_ENTITY_TO_CLASS( cycler_prdroid, CCyclerProbe );
