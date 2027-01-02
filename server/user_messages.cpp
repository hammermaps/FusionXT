#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "shake.h"
#include "energywave_params.h"
#include "user_messages.h"

int giPrecacheGrunt = 0;
int gmsgShake = 0;
int gmsgFade = 0;
int gmsgSelAmmo = 0;
int gmsgFlashlight = 0;
int gmsgFlashBattery = 0;
int gmsgResetHUD = 0;
int gmsgEntDebug = 0;
int gmsgCaption = 0;
int gmsgSmoke = 0;
int gmsgGameSound = 0;
int gmsgBreakModel = 0;
int gmsgDLight = 0;
int gmsgParticle = 0;
int gmsgStreaks = 0;
int gmsgSplash = 0;
int gmsgFog = 0;
int gmsgWeatherVolume = 0;
int gmsgSkyClouds = 0;
int gmsgWaterfall = 0;
int gmsgAurora = 0;
int gmsgNightSky = 0;
int gmsgSkyWeather = 0;
int gmsgNightVision = 0;
int gmsgVisualFx = 0;
int gmsgPressure = 0;
int gmsgEnergyWave = 0;
int gmsgLightning = 0;
int gmsgAirDust = 0;
int gmsgWeaponLimit = 0;
int gmsgInventory = 0;
int gmsgHudHint = 0;
int gmsgMessageBox = 0;
int gmsgJournal = 0;
int gmsgObjective = 0;
int gmsgInspect = 0;
int gmsgDialogue = 0;
int gmsgTeamStatus = 0;
int gmsgCoopExit = 0;
int gmsgCoopWatch = 0;
int gmsgStoryHud = 0;
int gmsgKeypad = 0;
int gmsgStamina = 0;
int gmsgNote = 0;
int gmsgTeamOrders = 0;
int gmsgWounds = 0;
int gmsgBlow = 0;
int gmsgObjectHint = 0;
int gmsgInitHUD = 0;
int gmsgShowGameTitle = 0;
int gmsgCurWeapon = 0;
int gmsgWeapons = 0;
int gmsgHealth = 0;
int gmsgDamage = 0;
int gmsgBattery = 0;
int gmsgTrain = 0;
int gmsgLogo = 0;
int gmsgWeaponList = 0;
int gmsgAmmoX = 0;
int gmsgHudText = 0;
int gmsgHudColors = 0;
int gmsgMonsterInfo = 0;
int gmsgDeathMsg = 0;
int gmsgScoreInfo = 0;
int gmsgTeamInfo = 0;
int gmsgTeamScore = 0;
int gmsgGameMode = 0;
int gmsgMOTD = 0;
int gmsgServerName = 0;
int gmsgAmmoPickup = 0;
int gmsgWeapPickup = 0;
int gmsgItemPickup = 0;
int gmsgHideWeapon = 0;
int gmsgSetCurWeap = 0;
int gmsgSayText = 0;
int gmsgTextMsg = 0;
int gmsgSetFOV = 0;
int gmsgShowMenu = 0;
int gmsgGeigerRange = 0;
int gmsgTeamNames = 0;
int gmsgStatusText = 0;
int gmsgStatusValue = 0;

// g-cont. begin custom Xash messages
int gmsgSpriteShot = 0;
int gmsgKillPart = 0;
int gmsgCustomDecal = 0;
int gmsgImpact = 0;
int gmsgSparks = 0;
int gmsgStudioDecal = 0;
int gmsgKillDecals = 0;
int gmsgMusicFade = 0;
int gmsgRainData = 0;
int gmsgStatusIcon = 0;
int gmsgSetupBones = 0;
int gmsgPostFxSettings = 0;

void LinkUserMessages()
{
	// Already taken care of?
	if (gmsgSelAmmo)
	{
		return;
	}

	gmsgSelAmmo = REG_USER_MSG("SelAmmo", sizeof(SelAmmo));
	gmsgHudColors = REG_USER_MSG("HudColors", 10);
	gmsgCurWeapon = REG_USER_MSG("CurWeapon", 3);
	gmsgWeapons = REG_USER_MSG("Weapons", MAX_WEAPON_BYTES);
	gmsgGeigerRange = REG_USER_MSG("Geiger", 1);
	gmsgFlashlight = REG_USER_MSG("Flashlight", 2);
	gmsgFlashBattery = REG_USER_MSG("FlashBat", 1);
	gmsgHealth = REG_USER_MSG("Health", 1);
	gmsgDamage = REG_USER_MSG("Damage", 12);
	gmsgBattery = REG_USER_MSG("Battery", 2);
	gmsgTrain = REG_USER_MSG("Train", 1);
	gmsgHudText = REG_USER_MSG("HudText", -1);
	gmsgMonsterInfo = REG_USER_MSG("MonsterInfo", -1);
	gmsgSayText = REG_USER_MSG("SayText", -1);
	gmsgTextMsg = REG_USER_MSG("TextMsg", -1);
	gmsgWeaponList = REG_USER_MSG("WeaponList", -1);
	gmsgResetHUD = REG_USER_MSG("ResetHUD", 1);		// called every respawn
	gmsgInitHUD = REG_USER_MSG("InitHUD", 0);		// called every time a new player joins the server
	gmsgShowGameTitle = REG_USER_MSG("GameTitle", 1);
	gmsgDeathMsg = REG_USER_MSG("DeathMsg", -1);
	gmsgScoreInfo = REG_USER_MSG("ScoreInfo", 9);
	gmsgTeamInfo = REG_USER_MSG("TeamInfo", -1);  // sets the name of a player's team
	gmsgTeamScore = REG_USER_MSG("TeamScore", -1);  // sets the score of a team on the scoreboard
	gmsgGameMode = REG_USER_MSG("GameMode", 1);
	gmsgMOTD = REG_USER_MSG("MOTD", -1);
	gmsgServerName = REG_USER_MSG("ServerName", -1);
	gmsgAmmoPickup = REG_USER_MSG("AmmoPickup", 2);
	gmsgWeapPickup = REG_USER_MSG("WeapPickup", 1);
	gmsgItemPickup = REG_USER_MSG("ItemPickup", -1);
	gmsgHideWeapon = REG_USER_MSG("HideWeapon", 1);
	gmsgSetFOV = REG_USER_MSG("SetFOV", 1);
	gmsgShowMenu = REG_USER_MSG("ShowMenu", -1);
	gmsgShake = REG_USER_MSG("ScreenShake", sizeof(ScreenShake));
	gmsgFade = REG_USER_MSG("ScreenFade", sizeof(ScreenFade));
	gmsgAmmoX = REG_USER_MSG("AmmoX", 2);
	gmsgTeamNames = REG_USER_MSG("TeamNames", -1);
	gmsgStatusText = REG_USER_MSG("StatusText", -1);
	gmsgStatusValue = REG_USER_MSG("StatusValue", 3);

	gmsgParticle = REG_USER_MSG("Particle", -1);
	gmsgKillPart = REG_USER_MSG("KillPart", 2);
	gmsgKillDecals = REG_USER_MSG("KillDecals", 2);
	gmsgCustomDecal = REG_USER_MSG("CustomDecal", -1);
	gmsgImpact = REG_USER_MSG("Impact", -1);
	gmsgSparks = REG_USER_MSG("Sparks", -1);
	gmsgStudioDecal = REG_USER_MSG("StudioDecal", -1);
	gmsgRainData = REG_USER_MSG("RainData", 16);
	gmsgMusicFade = REG_USER_MSG("MusicFade", 2);
	gmsgStatusIcon = REG_USER_MSG("StatusIcon", -1);
	gmsgSetupBones = REG_USER_MSG("SetupBones", -1);
	gmsgPostFxSettings = REG_USER_MSG("PostFxSettings", -1);
	gmsgEntDebug = REG_USER_MSG("EntDebug", -1);
	gmsgCaption = REG_USER_MSG("Caption", -1);
	gmsgSmoke = REG_USER_MSG("Smoke", -1);
	gmsgGameSound = REG_USER_MSG("GameSound", -1);	// game_sound: a sound without a place
	gmsgBreakModel = REG_USER_MSG("BreakModel", -1);
	gmsgDLight = REG_USER_MSG("DLight", -1);
	gmsgSpriteShot = REG_USER_MSG("SpriteShot", -1);
	gmsgStreaks = REG_USER_MSG("Streaks", -1);
	gmsgSplash = REG_USER_MSG("Splash", -1);
	gmsgFog = REG_USER_MSG("Fog", 20);
	gmsgWeatherVolume = REG_USER_MSG("WeatherVolume", -1);
	gmsgSkyClouds = REG_USER_MSG("SkyClouds", -1);
	gmsgWaterfall = REG_USER_MSG("Waterfall", -1);
	gmsgAurora = REG_USER_MSG("Aurora", -1);
	gmsgNightSky = REG_USER_MSG("NightSky", -1);
	gmsgSkyWeather = REG_USER_MSG("SkyWeather", -1);
	gmsgNightVision = REG_USER_MSG("NightVision", 1);
	gmsgInventory = REG_USER_MSG("Inventory", -1);
	gmsgHudHint = REG_USER_MSG("HudHint", -1);
	gmsgMessageBox = REG_USER_MSG("MessageBox", -1);
	gmsgJournal = REG_USER_MSG("Journal", -1);
	gmsgObjective = REG_USER_MSG("Objective", -1);
	gmsgInspect = REG_USER_MSG("Inspect", -1);
	gmsgDialogue = REG_USER_MSG("Dialogue", -1);
	gmsgTeamStatus = REG_USER_MSG("TeamStatus", -1);
	gmsgCoopExit = REG_USER_MSG("CoopExit", 4);	// players at the exit, players, seconds left
	gmsgCoopWatch = REG_USER_MSG("CoopWatch", -1);	// survival: the watched player
	gmsgStoryHud = REG_USER_MSG("StoryHud", 1);
	gmsgKeypad = REG_USER_MSG("Keypad", -1);
	gmsgStamina = REG_USER_MSG("Stamina", 1);
	gmsgNote = REG_USER_MSG("Note", -1);
	gmsgTeamOrders = REG_USER_MSG("TeamOrders", 1);
	gmsgWounds = REG_USER_MSG("Wounds", 1);
	gmsgBlow = REG_USER_MSG("Blow", 1);
	gmsgObjectHint = REG_USER_MSG("ObjectHint", -1);
	gmsgWeaponLimit = REG_USER_MSG("WeaponLimit", 4);
	gmsgVisualFx = REG_USER_MSG("VisualFx", -1);
	gmsgPressure = REG_USER_MSG("Pressure", -1);
	gmsgEnergyWave = REG_USER_MSG("EnergyWave", -1);
	gmsgLightning = REG_USER_MSG("Lightning", -1);
	gmsgAirDust = REG_USER_MSG("AirDust", 10);
}
void UTIL_EnergyWave( const energywave_params_t &wave )
{
	MESSAGE_BEGIN( MSG_ALL, gmsgEnergyWave );
		WRITE_COORD( wave.origin.x );
		WRITE_COORD( wave.origin.y );
		WRITE_COORD( wave.origin.z );
		WRITE_SHORT( (int)bound( 16.0f, wave.radius, 32000.0f ));
		WRITE_SHORT( (int)bound( 16.0f, wave.speed, 32000.0f ));
		WRITE_SHORT( (int)bound( 16.0f, wave.height, 32000.0f ));
		WRITE_BYTE( (int)( bound( 0.0f, wave.color.x, 1.0f ) * 255.0f ));
		WRITE_BYTE( (int)( bound( 0.0f, wave.color.y, 1.0f ) * 255.0f ));
		WRITE_BYTE( (int)( bound( 0.0f, wave.color.z, 1.0f ) * 255.0f ));
		WRITE_BYTE( (int)( bound( 0.0f, wave.opacity, 1.0f ) * 255.0f ));
		WRITE_SHORT( (int)bound( 0.0f, wave.column, 32000.0f ));
		WRITE_SHORT( (int)bound( 0.0f, wave.core, 32000.0f ));
		WRITE_BYTE( (int)( bound( 0.0f, wave.dust, 2.0f ) * 100.0f ));
		WRITE_BYTE( (int)( bound( 0.0f, wave.light, 5.0f ) * 50.0f ));
		WRITE_BYTE( wave.style );
		WRITE_BYTE( wave.tinted );
		WRITE_BYTE( wave.shape );
		WRITE_BYTE( wave.parts );
		WRITE_BYTE( (int)wave.spread );
		WRITE_SHORT( (int)wave.pitch );
		WRITE_SHORT( (int)wave.yaw );
		WRITE_SHORT( (int)( bound( -20.0f, wave.spin, 20.0f ) * 100.0f ));
		WRITE_BYTE( (int)( bound( 0.0f, wave.fog, 2.0f ) * 100.0f ));
		WRITE_SHORT( (int)bound( 0.0f, wave.orb, 32000.0f ));
	MESSAGE_END();
}

void UTIL_PressureWave( const Vector &origin, float size )
{
	if( size <= 0.0f )
		return;

	MESSAGE_BEGIN( MSG_BROADCAST, gmsgPressure );
		WRITE_COORD( origin.x );
		WRITE_COORD( origin.y );
		WRITE_COORD( origin.z );
		WRITE_BYTE( bound( 1, (int)( size * 10.0f ), 255 ));
	MESSAGE_END();
}
