#pragma once

extern int giPrecacheGrunt;
extern int gmsgShake;
extern int gmsgFade;
extern int gmsgSelAmmo;
extern int gmsgFlashlight;
extern int gmsgFlashBattery;
extern int gmsgResetHUD;
extern int gmsgInitHUD;
extern int gmsgShowGameTitle;
extern int gmsgCurWeapon;
extern int gmsgWeapons;
extern int gmsgHealth;
extern int gmsgDamage;
extern int gmsgBattery;
extern int gmsgTrain;
extern int gmsgLogo;
extern int gmsgWeaponList;
extern int gmsgAmmoX;
extern int gmsgHudText;
extern int gmsgHudColors;	// colors of the player template
extern int gmsgMonsterInfo;
extern int gmsgDeathMsg;
extern int gmsgScoreInfo;
extern int gmsgTeamInfo;
extern int gmsgTeamScore;
extern int gmsgGameMode;
extern int gmsgMOTD;
extern int gmsgServerName;
extern int gmsgAmmoPickup;
extern int gmsgWeapPickup;
extern int gmsgItemPickup;
extern int gmsgHideWeapon;
extern int gmsgSetCurWeap;
extern int gmsgSayText;
extern int gmsgTextMsg;
extern int gmsgSetFOV;
extern int gmsgShowMenu;
extern int gmsgGeigerRange;
extern int gmsgTeamNames;
extern int gmsgStatusText;
extern int gmsgStatusValue;

// g-cont. begin custom Xash messages
extern int gmsgParticle;
extern int gmsgKillPart;
extern int gmsgCustomDecal;
extern int gmsgImpact;
extern int gmsgSparks;
extern int gmsgStudioDecal;
extern int gmsgKillDecals;
extern int gmsgMusicFade;
extern int gmsgRainData;
extern int gmsgStatusIcon;
extern int gmsgSetupBones;
extern int gmsgPostFxSettings;
extern int gmsgEntDebug;
extern int gmsgCaption;
extern int gmsgSmoke;
extern int gmsgGameSound;
extern int gmsgBreakModel;
extern int gmsgDLight;
extern int gmsgSpriteShot;
extern int gmsgStreaks;
extern int gmsgSplash;
extern int gmsgFog;
extern int gmsgWeatherVolume;
extern int gmsgSkyClouds;
extern int gmsgAurora;
extern int gmsgNightSky;
extern int gmsgSkyWeather;
extern int gmsgNightVision;
extern int gmsgVisualFx;
extern int gmsgPressure;
extern int gmsgAirDust;
extern int gmsgEnergyWave;
extern int gmsgLightning;
void UTIL_EnergyWave( const struct energywave_params_t &wave );	// shows one, without any effect on the game

// ringing ears, blurred sight and shaken view around the place; size 1 is a grenade
void UTIL_PressureWave( const Vector &origin, float size );
extern int gmsgWeaponLimit;
extern int gmsgInventory;
extern int gmsgHudHint;
extern int gmsgMessageBox;
extern int gmsgJournal;
extern int gmsgObjective;
extern int gmsgDialogue;
extern int gmsgTeamStatus;
extern int gmsgCoopExit;
extern int gmsgCoopWatch;
extern int gmsgStoryHud;
extern int gmsgTeamOrders;
extern int gmsgBlow;
extern int gmsgWounds;
extern int gmsgObjectHint;

void LinkUserMessages();
