/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

// item_scrap_pile: parts from which an engineer builds turrets
class CScrapPile : public CBaseDelay
{
	DECLARE_CLASS( CScrapPile, CBaseDelay );
public:
	void Precache( void ) override;
	void Spawn( void ) override;
	void KeyValue( KeyValueData *pkvd ) override;
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override;

	bool HasParts( void ) const { return m_iParts > 0; }
	bool TakePart( void );

	// the nearest one with parts, NULL if there is none
	static CScrapPile *Nearest( const Vector &origin, float radius );

	DECLARE_DATADESC();

private:
	int	m_iParts = 1;
};
