/*
footprint_set.h - which models leave footprints in the snow, read from a JSON file
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "config_file.h"
#include <map>

namespace footprints
{
	enum Shape { SHAPE_BOOT, SHAPE_CLAW, SHAPE_PAW, SHAPE_NONE };

	struct Foot
	{
		Shape	shape = SHAPE_BOOT;
		float	size = 1.0f;	// 1 is a boot of 15 units
		float	stride = 36.0f;	// units between two prints
		float	spread = 5.0f;	// from the middle of the body
	};

	class FootprintSet
	{
	public:
		// false if the document can't be used, what was read before stays then
		bool Load( std::string_view text, std::string_view fileName, config::ErrorList &errors );
		// by the name of the model without folder and ".mdl", nullptr: leaves none
		const Foot *Find( std::string_view modelPath ) const;

	private:
		std::map<std::string, Foot, config::NoCase> m_feet;
	};
}
