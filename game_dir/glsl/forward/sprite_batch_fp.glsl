/*
sprite_batch_fp.glsl - sprites and soft, lit and procedural particles of one draw call
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later

The colours leave premultiplied, so that blending and adding light share one state.
*/

#include "view_matrices.h"
#include "mathlib.h"
#include "fog.h"

layout( binding = 0 ) uniform sampler2D	u_Textures[14];
layout( binding = 14 ) uniform sampler2D	u_SceneDepth;
layout( binding = 15 ) uniform sampler2D	u_SceneScreen;
uniform vec2	u_ScreenSizeInv;
uniform vec4	u_FogParams;

in vec4		var_TexCoord;	// place in the quad, age 0 - 1, random number
in vec4		var_Color;
flat in uint	var_Data;
flat in vec2	var_Params;	// shape, soft distance

// the texture of this quad. An array of samplers must not be indexed with a value which differs
// between quads, and inside of a branch the derivatives have to be given
vec4 ColorMap( vec2 uv )
{
	vec2 dx = dFdx( uv );
	vec2 dy = dFdy( uv );

	switch( var_Data & 15u )
	{
	case 0u: return textureGrad( u_Textures[0], uv, dx, dy );
	case 1u: return textureGrad( u_Textures[1], uv, dx, dy );
	case 2u: return textureGrad( u_Textures[2], uv, dx, dy );
	case 3u: return textureGrad( u_Textures[3], uv, dx, dy );
	case 4u: return textureGrad( u_Textures[4], uv, dx, dy );
	case 5u: return textureGrad( u_Textures[5], uv, dx, dy );
	case 6u: return textureGrad( u_Textures[6], uv, dx, dy );
	case 7u: return textureGrad( u_Textures[7], uv, dx, dy );
	case 8u: return textureGrad( u_Textures[8], uv, dx, dy );
	case 9u: return textureGrad( u_Textures[9], uv, dx, dy );
	case 10u: return textureGrad( u_Textures[10], uv, dx, dy );
	case 11u: return textureGrad( u_Textures[11], uv, dx, dy );
	case 12u: return textureGrad( u_Textures[12], uv, dx, dy );
	default: return textureGrad( u_Textures[13], uv, dx, dy );
	}
}

float Hash( vec2 p )
{
	p = fract( p * vec2( 0.1031, 0.1030 ));
	p += dot( p, p.yx + 33.33 );
	return fract(( p.x + p.y ) * p.x );
}

float Noise( vec2 p )
{
	vec2 i = floor( p );
	vec2 f = fract( p );
	f = f * f * ( 3.0 - 2.0 * f );
	return mix( mix( Hash( i ), Hash( i + vec2( 1.0, 0.0 )), f.x ),
		mix( Hash( i + vec2( 0.0, 1.0 )), Hash( i + vec2( 1.0, 1.0 )), f.x ), f.y );
}

float Fbm( vec2 p )
{
	return Noise( p ) * 0.57 + Noise( p * 2.13 + 7.1 ) * 0.29 + Noise( p * 4.37 + 3.7 ) * 0.14;
}

// distance along the view of a depth value
float Distance( float depth )
{
	return view_Projection[3][2] / ( depth * 2.0 - 1.0 + view_Projection[2][2] );
}

void main( void )
{
	bool additive = ( var_Data & 256u ) != 0u;

	// a sprite is its texture times the colour, without fog
	if(( var_Data & 512u ) != 0u )
	{
		vec4 sprite = ColorMap( var_TexCoord.xy ) * var_Color;
		out_FragColor = vec4( sprite.rgb * sprite.a, additive ? 0.0 : sprite.a );
		return;
	}

	float shape = var_Params.x;
	float soft = var_Params.y;
	float age = var_TexCoord.z;
	float seed = var_TexCoord.w;
	vec2 uv = var_TexCoord.xy;
	vec2 p = uv * 2.0 - 1.0;
	vec4 color = var_Color;

	if( shape < 0.5 )
	{
		color *= ColorMap( uv );
	}
	else if( shape < 1.5 )
	{
		// smoke: a cloud with a ragged border which changes while it ages
		float n = Fbm( uv * 3.5 + vec2( seed * 31.0, seed * 17.0 - age * 1.2 ));
		float body = length( p ) + ( n - 0.5 ) * 1.3;
		color.a *= ( 1.0 - smoothstep( 0.3, 1.0, body )) * ( 0.4 + 0.9 * n ) * ( 1.0 - smoothstep( 0.85, 1.0, length( p )));
		color.rgb *= 0.65 + 0.7 * n;
	}
	else if( shape < 2.5 )
	{
		// fire: a flame which burns upwards, hot inside
		float n = Fbm( vec2( uv.x * 4.0 + seed * 23.0, uv.y * 3.0 - age * 5.0 - seed * 9.0 ));
		vec2 flame = vec2( p.x * ( 1.15 + max( p.y, 0.0 )), p.y * 0.85 );
		float heat = saturate( 1.0 - length( flame ) + ( n - 0.55 ) * 1.4 ) * ( 1.0 - smoothstep( 0.8, 1.0, length( p )));
		vec3 ramp = mix( vec3( 0.55, 0.04, 0.0 ), vec3( 1.0, 0.42, 0.04 ), smoothstep( 0.05, 0.4, heat ));
		ramp = mix( ramp, vec3( 1.0, 0.92, 0.6 ), smoothstep( 0.4, 0.85, heat ));
		color.rgb *= ramp;
		color.a *= smoothstep( 0.0, 0.3, heat );
	}
	else if( shape < 3.5 )
	{
		// flash: a glow with a white core
		float glow = saturate( 1.0 - length( p ));
		color.rgb = mix( color.rgb, vec3( 1.0 ), glow * glow ) * 1.5;
		color.a *= glow * glow;
	}
	else if( shape > 8.5 )
	{
		// A cloud of the sheet gives the outline and a hint of its light. Turbulence which drifts
		// while it ages tears the border and breaks up the body, so that it reads as smoke, not as a solid
		vec2 drift = vec2( seed * 31.0, seed * 17.0 - age * 1.6 );
		vec2 swirl = vec2( Noise( uv * 14.0 + drift ), Noise( uv * 14.0 - drift.yx + 5.2 )) - 0.5;
		vec4 cloud = ColorMap( uv + swirl * ( 0.016 + 0.02 * age ));
		float body = Noise( uv * 13.0 + drift * 0.7 );
		float gone = age * 0.3;
		float density = saturate(( cloud.a - gone ) / ( 1.0 - gone ));
		color.rgb *= mix( 1.15, cloud.rgb.r * 2.1, 0.35 ) * ( 0.92 + 0.16 * body );
		// soft towards the border of the square as well, so that single clouds do not stand out
		color.a *= pow( density, 1.4 ) * ( 0.7 + 0.5 * body ) * ( 1.0 - smoothstep( 0.55, 1.05, length( p )));
	}
	else if( shape > 7.5 )
	{
		// footprint, the seed tells the shape ( 0 boot, 1 claw, 2 paw ) and the foot
		float kind = floor( seed * 0.5 + 0.25 );
		float side = mod( floor( seed + 0.5 ), 2.0 ) > 0.5 ? 1.0 : -1.0;
		float body;
		if( kind < 0.5 )
		{
			// sole and heel of a boot with the grooves of the tread
			vec2 q = vec2( p.x * side - 0.12 * ( 1.0 - p.y * p.y ), p.y );
			float sole = length(( q - vec2( 0.0, 0.36 )) / vec2( 0.82, 0.60 ));
			float heel = length(( q - vec2( 0.0, -0.62 )) / vec2( 0.68, 0.34 ));
			float tread = smoothstep( 0.25, 0.45, abs( fract( q.y * 4.5 + abs( q.x )) - 0.5 ));
			body = ( 1.0 - smoothstep( 0.8, 1.0, min( sole, heel ))) * ( 0.65 + 0.35 * tread );
		}
		else if( kind < 1.5 )
		{
			// claw: a pad with three toes which end in a point
			vec2 q = vec2( p.x * side, p.y );
			float shapes = length(( q - vec2( 0.0, -0.45 )) / vec2( 0.34, 0.36 ));
			for( int toe = -1; toe <= 1; toe++ )
			{
				vec2 way = vec2( float( toe ) * 0.62, toe == 0 ? 1.30 : 0.95 );
				vec2 from = q - vec2( 0.0, -0.40 );
				float along = clamp( dot( from, way ) / dot( way, way ), 0.0, 1.0 );
				shapes = min( shapes, length( from - way * along ) / ( 0.19 * ( 1.15 - along )));
			}
			body = 1.0 - smoothstep( 0.75, 1.0, shapes );
		}
		else
		{
			// paw: a pad with four toes
			vec2 q = vec2( p.x * side, p.y );
			float shapes = length(( q - vec2( 0.0, -0.32 )) / vec2( 0.55, 0.45 ));
			shapes = min( shapes, length( q - vec2( -0.62, 0.20 )) / 0.21 );
			shapes = min( shapes, length( q - vec2( -0.23, 0.55 )) / 0.23 );
			shapes = min( shapes, length( q - vec2( 0.23, 0.55 )) / 0.23 );
			shapes = min( shapes, length( q - vec2( 0.62, 0.20 )) / 0.21 );
			body = 1.0 - smoothstep( 0.75, 1.0, shapes );
		}
		color.a *= body;
	}
	else if( shape > 6.5 )
	{
		// plain: the colour of the quad, no texture
	}
	else if( shape > 5.5 )
	{
		// lightning: bright in the middle of the strip, the same all along
		float across = saturate( 1.0 - abs( p.y ));
		color.rgb = mix( color.rgb, vec3( 1.0 ), pow( across, 6.0 )) * 1.6;
		color.a *= across * across;
	}
	else if( shape > 4.5 )
	{
		// energy wave: the texture flows, green is its body and red its glow
		vec2 flow = vec2( sin( uv.y * 17.0 + age * 9.0 ), sin( uv.x * 23.0 - age * 7.0 )) * 0.012;
		// around a shell the strip repeats, from its top to its foot it ends
		vec2 place = vec2( uv.x + flow.x, clamp( uv.y + flow.y, 0.01, 0.99 ));
		vec4 tex = ColorMap( place );
		// a second layer running the other way makes it boil
		vec4 other = ColorMap( vec2( place.x * 0.5 - age * 0.35, place.y ));
		tex.rg = tex.rg * ( 0.65 + 0.9 * other.g );
		if( var_TexCoord.w > 0.5 )
		{
			// a texture with its own colours, black adds nothing
			color.rgb *= ColorMap( place ).rgb * ( 0.75 + 0.7 * max( other.r, other.b ));
		}
		else
		{
			color.rgb = color.rgb * tex.g + vec3( tex.r * tex.r * 0.35 );
			color.a *= tex.a;
		}
	}
	else
	{
		// shock wave: a ring which shows the picture behind it, pushed outwards
		float radius = length( p );
		float ring = smoothstep( 0.5, 0.82, radius ) * ( 1.0 - smoothstep( 0.82, 1.0, radius ));
		vec2 outwards = vec2( dFdx( radius ), dFdy( radius ));
		outwards *= inversesqrt( max( dot( outwards, outwards ), 1e-12 ));
		float push = ring * var_Color.a * 26.0;
		color.rgb = texture( u_SceneScreen, ( gl_FragCoord.xy - outwards * push ) * u_ScreenSizeInv ).rgb * ( 1.0 + 0.25 * ring * var_Color.a );
		color.a = saturate( ring * 2.0 );
	}

	float dist = Distance( gl_FragCoord.z );

	if( soft > 0.0 )
	{
		float scene = Distance( texture( u_SceneDepth, gl_FragCoord.xy * u_ScreenSizeInv ).r );
		color.a *= saturate(( scene - dist ) / soft ) * saturate(( dist - 4.0 ) / soft );
	}

	if( color.a <= 0.002 )
		discard;

	// the picture behind a shock wave already has its fog
	if( additive )
		color.rgb *= FogVisibility( u_FogParams, dist );
	else if( shape < 3.5 || shape > 4.5 )
		color.rgb = CalculateFog( color.rgb, u_FogParams, dist );

	out_FragColor = vec4( color.rgb * color.a, additive ? 0.0 : color.a );
}
