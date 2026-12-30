/*
skybox_fp.glsl - draw sun & skycolor
Copyright (C) 2014 Uncle Mike

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#include "const.h"
#include "mathlib.h"
#include "texfetch.h"
#include "fog.h"

#if defined( SKYBOX_CUBEMAP )
uniform samplerCube		u_ColorMap;	// all sides, filtered across the edges
#else
uniform sampler2D		u_ColorMap;
#endif

uniform vec3		u_LightDir;
uniform vec3		u_LightDiffuse;
uniform vec3		u_ViewOrigin;
uniform vec4		u_FogParams;
uniform float		u_SkyGround;	// height of the eye above the land of the sky, 0 without

// drifting clouds, see gl_sky_clouds.cpp
uniform sampler2D	u_CloudMap;
uniform vec4		u_CloudParams;	// coverage, darkness, overcast, 1 / size
uniform vec4		u_CloudOffset;	// near layer, far layer
uniform vec4		u_CloudColor;	// tint, start above the horizon
uniform vec4		u_CloudFlash;	// direction, strength

// polar lights of env_aurora, see gl_sky_aurora.cpp
uniform vec4		u_AuroraParams;	// strength, direction of the curtains, drift
uniform vec4		u_AuroraLower;	// color, start above the horizon
uniform vec3		u_AuroraUpper;

// night sky of env_nightsky, see gl_sky_night.cpp
uniform vec4		u_NightParams;	// stars, milky way, turn of the sky, time
uniform vec4		u_Moon;		// direction, brightness
uniform vec2		u_MoonShape;	// radius as angle, phase
uniform vec4		u_MeteorFrom;	// direction, age from 0 to 1
uniform vec4		u_MeteorTo;	// direction, strength

float NightHash( vec3 p )
{
	p = fract( p * vec3( 0.1031, 0.1030, 0.0973 ));
	p += dot( p, p.yxz + 33.33 );
	return fract(( p.x + p.y ) * p.z );
}

// one star at most in each cell of the faces of a cube around the eye
float Stars( vec3 dir, float cells, float share, float time )
{
	vec3 size = abs( dir );
	float face;
	vec2 uv;
	if( size.x >= size.y && size.x >= size.z )
	{
		face = dir.x > 0.0 ? 0.0 : 1.0;
		uv = dir.yz / size.x;
	}
	else if( size.y >= size.z )
	{
		face = dir.y > 0.0 ? 2.0 : 3.0;
		uv = dir.xz / size.y;
	}
	else
	{
		face = dir.z > 0.0 ? 4.0 : 5.0;
		uv = dir.xy / size.z;
	}
	vec2 p = uv * cells;
	vec3 cell = vec3( floor( p ), face );
	float chance = NightHash( cell );
	if( chance > share )
		return 0.0;
	vec2 place = 0.2 + 0.6 * vec2( NightHash( cell + 17.0 ), NightHash( cell + 41.0 ));
	// in pixels, so that a star stays a point at every resolution
	float pixel = max( length( fwidth( dir )) * cells * 0.7, 0.0001 );
	float spot = smoothstep( 1.6, 0.3, length( fract( p ) - place ) / pixel );
	float bright = pow( NightHash( cell + 73.0 ), 4.0 ) * 1.4 + 0.12;
	float twinkle = 0.8 + 0.2 * sin( time * ( 2.0 + 5.0 * NightHash( cell + 5.0 )) + chance * 6283.0 );
	return spot * bright * twinkle;
}

vec3 ApplyNight( vec3 sky, vec3 dir )
{
	// only against a dark sky
	float dark = 1.0 - smoothstep( 0.04, 0.3, dot( sky, vec3( 0.2126, 0.7152, 0.0722 )));
	float up = smoothstep( -0.02, 0.12, dir.z );
	float amount = dark * up;

	if( amount > 0.0 && ( u_NightParams.x > 0.0 || u_NightParams.y > 0.0 ))
	{
		// the sky turns around an axis which leans to the north
		vec3 axis = vec3( 0.0, 0.64, 0.768 );
		float c = cos( u_NightParams.z ), s = sin( u_NightParams.z );
		vec3 turned = dir * c + cross( axis, dir ) * s + axis * dot( axis, dir ) * ( 1.0 - c );

		// the milky way is a band with clouds of dust, full of faint stars
		vec3 pole = vec3( 0.766, 0.41, -0.492 );
		float across = dot( turned, pole );
		float band = exp( -across * across * 22.0 ) * u_NightParams.y;
		if( band > 0.01 )
		{
			vec2 along = vec2( atan( dot( turned, vec3( -0.472, 0.882, 0.0 )), dot( turned, vec3( 0.434, 0.232, 0.871 ))) * 0.3183, across );
			float cloud = texture2D( u_CloudMap, along * vec2( 1.0, 1.7 )).r;
			float dust = texture2D( u_CloudMap, along * vec2( 3.0, 4.0 ) + 0.37 ).r;
			float glow = band * ( 0.35 + cloud ) * ( 1.0 - 0.7 * smoothstep( 0.45, 0.85, dust ) * exp( -across * across * 90.0 ));
			sky += vec3( 0.045, 0.05, 0.07 ) * glow * amount;
			sky += vec3( 0.6, 0.65, 0.8 ) * Stars( turned, 340.0, 0.24 * band, u_NightParams.w ) * 0.35 * amount;
		}

		float stars = Stars( turned, 90.0, 0.13, u_NightParams.w ) + Stars( turned, 210.0, 0.055, u_NightParams.w ) * 0.45;
		vec3 tint = mix( vec3( 1.0, 0.86, 0.7 ), vec3( 0.75, 0.84, 1.0 ), NightHash( floor( turned * 90.0 )));
		sky += tint * stars * u_NightParams.x * amount;
	}

	// a shooting star with its tail
	if( u_MeteorTo.w > 0.0 && amount > 0.0 )
	{
		float age = u_MeteorFrom.w;
		vec3 head = normalize( mix( u_MeteorFrom.xyz, u_MeteorTo.xyz, age ));
		vec3 tail = normalize( mix( u_MeteorFrom.xyz, u_MeteorTo.xyz, max( age - 0.35, 0.0 )));
		vec3 line = head - tail;
		float along = clamp( dot( dir - tail, line ) / max( dot( line, line ), 0.000001 ), 0.0, 1.0 );
		float away = length( dir - tail - line * along );
		float large = step( 1.5, u_MeteorTo.w );
		float width = mix( 0.0012, 0.004, large );
		float fade = smoothstep( 0.0, 0.1, age ) * ( 1.0 - smoothstep( 0.7, 1.0, age ));
		float streak = exp( -away * away / ( width * width )) * along * along;
		vec3 color = mix( vec3( 0.75, 0.85, 1.0 ), vec3( 1.0, 0.75, 0.45 ), large * ( 1.0 - along * 0.5 ));
		sky += color * streak * u_MeteorTo.w * fade * amount;
		// a fireball lights the sky around it
		float off = length( dir - head );
		sky += vec3( 1.0, 0.7, 0.4 ) * large * fade * amount * ( exp( -off * off * 1200.0 ) * 1.5 + exp( -off * 5.0 ) * 0.08 );
	}

	if( u_Moon.w > 0.0 )
	{
		float radius = u_MoonShape.x;
		float off = length( dir - u_Moon.xyz );
		// the halo grows with the lit part
		float lit_share = 0.5 - 0.5 * cos( u_MoonShape.y * 6.2831853 );
		sky += vec3( 0.45, 0.52, 0.7 ) * u_Moon.w * lit_share * up * ( exp( -off / ( radius * 3.0 )) * 0.07 );
		if( off < radius * 1.05 )
		{
			vec3 right = normalize( cross( u_Moon.xyz, vec3( 0.0, 0.0, 1.0 )));
			vec3 above = cross( right, u_Moon.xyz );
			vec2 p = vec2( dot( dir, right ), dot( dir, above )) / radius;
			float edge = 1.0 - smoothstep( 0.96, 1.02, length( p ));
			// a ball, lit from the side of the phase
			vec3 normal = vec3( p, sqrt( max( 1.0 - dot( p, p ), 0.0 )));
			float phase = u_MoonShape.y * 6.2831853;
			float lit = smoothstep( -0.04, 0.16, dot( normal, vec3( sin( phase ), 0.0, -cos( phase ))));
			vec2 uv = normal.xy / ( 1.6 + normal.z );
			float seas = smoothstep( 0.45, 0.75, texture2D( u_CloudMap, uv * 0.55 + 0.21 ).r );
			float craters = texture2D( u_CloudMap, uv * 2.3 + 0.63 ).r;
			vec3 surface = vec3( 0.85, 0.86, 0.9 ) * ( 1.0 - 0.38 * seas ) * ( 0.8 + 0.4 * craters ) * ( 0.65 + 0.35 * normal.z );
			// the dark part hides the stars and shows a bit of the light of the earth
			vec3 face = surface * lit + vec3( 0.012, 0.014, 0.02 ) * dark;
			sky = mix( sky, mix( sky + face * u_Moon.w * ( 1.0 - dark ) * 0.5, face * u_Moon.w, dark ), edge * up );
		}
	}
	return sky;
}

#define AURORA_STEPS	16

vec3 ApplyAurora( vec3 sky, vec3 dir )
{
	float start = u_AuroraLower.w;
	float visible = smoothstep( start, start + 0.12, dir.z );
	// only against a dark sky
	visible *= 1.0 - smoothstep( 0.04, 0.3, dot( sky, vec3( 0.2126, 0.7152, 0.0722 )));
	if( visible <= 0.0 )
		return sky;

	vec2 toward = u_AuroraParams.yz;
	vec2 aside = vec2( -toward.y, toward.x );
	vec3 sum = vec3( 0.0 );
	// shifts the layers from pixel to pixel, else they show as stripes
	float jitter = fract( 52.9829189 * fract( dot( gl_FragCoord.xy, vec2( 0.06711056, 0.00583715 )))) - 0.5;
	// each step is a layer higher up, the curtains are the ridges of the noise in it
	for( int i = 0; i < AURORA_STEPS; i++ )
	{
		float level = ( float( i ) + 0.5 + jitter ) / float( AURORA_STEPS );
		vec2 p = dir.xy * ( 1.0 + level * 0.4 ) / ( dir.z + 0.25 );
		vec2 uv = vec2( dot( p, aside ) * 0.11, dot( p, toward ) * 0.3 );
		float bend = texture2D( u_CloudMap, vec2( uv.x * 0.7 + u_AuroraParams.w, uv.y * 0.2 )).r;
		float ridge = texture2D( u_CloudMap, vec2( uv.x * 0.35 - u_AuroraParams.w, uv.y + bend * 0.35 )).r;
		float curtain = pow( max( 1.0 - abs( ridge * 2.0 - 1.0 ), 0.0 ), 14.0 );
		float rays = 0.55 + 0.9 * texture2D( u_CloudMap, vec2( uv.x * 4.0 + bend, u_AuroraParams.w * 3.0 )).r;
		// bright at the lower edge, fading upwards
		sum += mix( u_AuroraLower.rgb * ( 1.0 - level ), u_AuroraUpper * 0.9, smoothstep( 0.2, 0.7, level )) * curtain * rays
			* ( 1.0 - level * 0.75 ) * smoothstep( 0.0, 0.12, level );
	}

	float facing = 0.35 + 0.65 * smoothstep( -0.4, 0.7, dot( normalize( dir.xy + vec2( 0.0001 )), toward ));
	return sky + sum * ( visible * facing * u_AuroraParams.x * 1.6 / float( AURORA_STEPS ));
}

vec3 ApplyClouds( vec3 sky, vec3 dir )
{
	// the light of the sky far above, free of mountains on the horizon
#if defined( SKYBOX_CUBEMAP )
	vec3 above = ConvertSRGBToLinear( textureCube( u_ColorMap, vec3( dir.xy * 0.4, 1.0 )).rgb );
#else
	vec3 above = sky;
#endif
	float light = dot( above, vec3( 0.2126, 0.7152, 0.0722 )) * 1.2 + 0.05;
	float visible = smoothstep( u_CloudColor.w, u_CloudColor.w + 0.2, dir.z );

	// an overcast sky is grey, also down to the horizon
	float low = smoothstep( -0.05, 0.25, dir.z );
	sky = mix( sky, u_CloudColor.rgb * light, u_CloudParams.z * low );

	// project onto a flat dome, closer together towards the horizon
	vec2 dome = dir.xy / ( max( dir.z, 0.0 ) + 0.18 ) * u_CloudParams.w;
	float near = texture2D( u_CloudMap, dome * 0.22 + u_CloudOffset.xy ).r;
	float far = texture2D( u_CloudMap, dome * 0.53 + u_CloudOffset.zw ).r;
	float density = near + ( far - 0.5 ) * 0.45;
	float border = 1.0 - u_CloudParams.x * 1.25;
	float cloud = smoothstep( border, border + 0.45, density ) * visible * step( 0.001, u_CloudParams.x );
	float thick = smoothstep( border + 0.15, border + 0.9, density );

	vec3 color = u_CloudColor.rgb * light * mix( 1.35, 1.0 - 0.45 * u_CloudParams.y, thick );
	sky = mix( sky, color, cloud * 0.95 );

	// lightning lights up the clouds from behind
	float toward = max( dot( dir, u_CloudFlash.xyz ), 0.0 );
	sky += vec3( 0.55, 0.62, 0.85 ) * u_CloudFlash.w * ( 0.03 + pow( toward, 10.0 ) * 0.45 ) * ( 0.15 + cloud );
	return sky;
}

// env_skyweather, see gl_sky_weather.cpp
uniform vec4		u_SkyStorm;	// direction of the sandstorm, rainbow, height of the sandstorm
uniform vec4		u_SkyFlash;	// direction of the flash, unused, strength
uniform vec4		u_SkyDrift;	// billowing of the sand, shape of the flash

// colors of a bow from violet (0) to red (1)
vec3 Spectrum( float t )
{
	vec3 color = clamp( 1.5 - abs( t * 4.0 - vec3( 3.0, 2.0, 1.0 )), 0.0, 1.0 );
	return color * smoothstep( -0.3, 0.15, t ) * ( 1.0 - smoothstep( 0.85, 1.3, t ));
}

vec3 ApplyRainbow( vec3 sky, vec3 dir, vec3 sun )
{
	// opposite of the sun; a high sun is lowered, else the bow is below the horizon
	float height = min( asin( clamp( sun.z, -1.0, 1.0 )), 0.44 );
	vec3 axis = -vec3( normalize( sun.xy + vec2( 0.0001, 0.0 )) * cos( height ), sin( height ));
	float angle = degrees( acos( clamp( dot( dir, axis ), -1.0, 1.0 )));
	vec3 bow = Spectrum(( angle - 40.4 ) / 2.2 ) + Spectrum(( 53.6 - angle ) / 3.0 ) * 0.35;
	// the sky inside of the bow is a bit brighter
	bow += vec3( 0.12 ) * smoothstep( 30.0, 40.4, angle ) * ( 1.0 - smoothstep( 40.4, 41.0, angle ));
	return sky + bow * u_SkyStorm.z * 0.55 * smoothstep( 0.0, 0.1, dir.z ) * step( 0.0, sun.z );
}

vec3 ApplyHeatLightning( vec3 sky, vec3 dir )
{
	float toward = max( dot( normalize( dir.xy + vec2( 0.0001, 0.0 )), u_SkyFlash.xy ), 0.0 );
	float low = exp( -max( dir.z - 0.05, 0.0 ) * 5.0 ) * smoothstep( -0.04, 0.01, dir.z );
	float patches = texture2D( u_CloudMap, vec2( atan( dir.y, dir.x ) * 0.64 + u_SkyDrift.y, dir.z * 2.5 )).r;
	return sky + vec3( 0.45, 0.5, 0.85 ) * ( u_SkyFlash.w * pow( toward, 5.0 ) * low * ( 0.15 + patches * patches * 3.0 ));
}

// returns how much of the pixel the wall covers
float ApplySandstorm( inout vec3 sky, vec3 dir )
{
	float amount = u_SkyStorm.w;
	float toward = dot( normalize( dir.xy + vec2( 0.0001, 0.0 )), u_SkyStorm.xy );
	float spread = smoothstep( mix( 0.6, -0.6, amount ), 1.0, toward );
	float around = atan( dir.y, dir.x ) * 0.3183;
	float billow = texture2D( u_CloudMap, vec2( around * 2.0 + u_SkyDrift.x, dir.z * 1.5 - u_SkyDrift.x )).r;
	float detail = texture2D( u_CloudMap, vec2( around * 6.0 - u_SkyDrift.x, dir.z * 5.0 - u_SkyDrift.x * 3.0 )).r;
	float top = amount * ( 0.55 * ( 0.35 + 0.65 * spread ) + ( billow - 0.5 ) * 0.3 + ( detail - 0.5 ) * 0.1 );
	float wall = ( 1.0 - smoothstep( top - 0.04, top + 0.02, dir.z )) * smoothstep( 0.0, 0.25, spread ) * smoothstep( 0.0, 0.05, amount );
	if( wall <= 0.0 )
		return 0.0;

#if defined( SKYBOX_CUBEMAP )
	vec3 above = ConvertSRGBToLinear( textureCube( u_ColorMap, vec3( dir.xy * 0.4, 1.0 )).rgb );
#else
	vec3 above = sky;
#endif
	float light = dot( above, vec3( 0.2126, 0.7152, 0.0722 )) * 0.8 + 0.04;
	// darker at the foot, the billows catch the light
	float shade = ( 0.45 + 0.9 * billow ) * ( 0.8 + 0.4 * detail ) * ( 0.65 + 0.35 * smoothstep( 0.0, 0.3, dir.z ));
	sky = mix( sky, vec3( 0.5, 0.26, 0.11 ) * light * shade, wall * 0.98 );
	return wall;
}

varying vec4		var_Vertex;
varying vec2		var_TexCoord;

void main()
{
#if defined( SKYBOX_CUBEMAP )
	vec3 sky_color = ConvertSRGBToLinear( textureCube( u_ColorMap, var_Vertex.xyz - u_ViewOrigin ).rgb );
#else
	vec3 sky_color = colormap2D( u_ColorMap, var_TexCoord ).rgb;
#endif
	vec3 eye = normalize( u_ViewOrigin - var_Vertex.xyz );
	vec3 sun = normalize( -u_LightDir );
		
	float day_factor = max( sun.z, 0.0 ) + 0.1;
	float dotv = max( -dot( eye, sun ), 0.0 );
	vec3 sun_color = vec3( u_LightDiffuse * 3.0);

	// Sun flare with a soft halo and glow so it fades in/out while rotating
	// instead of popping as a hard-edged disc. Keep the core small, widen the
	// falloff progressively and fade smoothly below the horizon.
	float sun_core = pow( dotv, 1536.0 );
	float sun_halo = pow( dotv, 96.0 ) * 0.35;
	float sun_glow = pow( dotv, 12.0 ) * 0.12;
	float sun_factor = clamp( sun_core + sun_halo + sun_glow, 0.0, 1.0 );
	sun_factor *= smoothstep( -0.5, 0.05, sun.z );
#ifdef SKYBOX_DAYTIME
	sky_color *= day_factor;
#endif
	if( u_NightParams.x > 0.0 || u_NightParams.y > 0.0 || u_Moon.w > 0.0 || u_MeteorTo.w > 0.0 )
		sky_color = ApplyNight( sky_color, -eye );
	if( u_AuroraParams.x > 0.0 )
		sky_color = ApplyAurora( sky_color, -eye );
	if( u_CloudParams.x > 0.0 || u_CloudParams.z > 0.0 )
		sky_color = ApplyClouds( sky_color, -eye );
	if( u_SkyStorm.z > 0.0 )
		sky_color = ApplyRainbow( sky_color, -eye, sun );
	if( u_SkyFlash.w > 0.0 )
		sky_color = ApplyHeatLightning( sky_color, -eye );
	if( u_SkyStorm.w > 0.0 )
		sun_factor *= 1.0 - 0.9 * ApplySandstorm( sky_color, -eye );

	vec3 diffuse = sky_color + sun_color * sun_factor;

	if( u_FogRange.y > 0.0 )
	{
		// painted land below the horizon gets the fog of real land at its distance
		if( u_SkyGround > 0.0 && eye.z > 0.0 )
			diffuse = CalculateFog( diffuse, u_FogParams, u_SkyGround / max( eye.z, 0.0001 ));
		else
			diffuse = CalculateSkyFog( diffuse, u_FogParams, -eye );
	}
	else if( bool( u_FogParams.w != 0.0 ))
	{
		float fogFactor = saturate( exp2(( -u_FogParams.w * 0.5 ) * ( gl_FragCoord.z / gl_FragCoord.w )));
		diffuse.rgb = mix( u_FogParams.xyz, diffuse.rgb, fogFactor );
	}

	gl_FragColor = vec4(diffuse, 1.0);
}