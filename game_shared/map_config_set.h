/***
*
*	This product contains software technology licensed from Valve LLC.
*	Use, distribution, and modification of this code is restricted to
*	non-commercial enhancements to products from Valve LLC (Half-Life SDK license).
*
*	Ported from halflife-featureful (dlls/mapconfig.cpp).
*
***/
#pragma once
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// maps/<map>.cfg: what the player starts a map with. One "name value" per line,
// lines which start with "/" or with no letter are comments.
struct map_config_t
{
	typedef std::vector<std::pair<std::string, int>> list_t;	// name and number

	list_t		items;		// weapon_* and ammo_* entities
	list_t		ammo;		// "ammo!<type> <number>"
	list_t		inventory;	// "inventory!<item> <number>"

	std::string	playerTemplate;
	std::string	deploy;		// weapon in the hands

	int		startHealth = 0;
	int		startArmor = 0;
	int		maxHealth = 0;
	int		maxArmor = -1;	// -1 is not set

	bool		noSuit = false;
	bool		longJump = false;
	int		suitLogon = LOGON_NONE;
	int		suitLight = LIGHT_DEFAULT;

	int		antidotes = 0;
	int		radcans = 0;
	int		adrenalines = 0;

	enum { LOGON_NONE, LOGON_SHORT, LOGON_LONG };
	enum { LIGHT_NOTHING = -1, LIGHT_DEFAULT, LIGHT_FLASHLIGHT, LIGHT_NIGHT_VISION };
};

// unknown: names which mean nothing here. Lines for server variables (sv_, mp_, npc_) and
// "nomedkit" belong to cooperative games and are left out.
map_config_t ParseMapConfig( std::string_view text, std::vector<std::string> &unknown );
