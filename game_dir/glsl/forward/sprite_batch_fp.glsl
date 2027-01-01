/*
sprite_batch_fp.glsl - texture times color, premultiplied so that blending and adding light share one state
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

layout( binding = 0 ) uniform sampler2D	u_Textures[16];

in vec2		var_TexCoord;
in vec4		var_Color;
flat in uint	var_Data;

void main( void )
{
	// the derivatives before the branch, inside of it they are undefined
	vec2 dx = dFdx( var_TexCoord );
	vec2 dy = dFdy( var_TexCoord );
	vec4 color;

	// an array of samplers must not be indexed with a value which differs between pixels
	switch( var_Data & 15u )
	{
	case 0u: color = textureGrad( u_Textures[0], var_TexCoord, dx, dy ); break;
	case 1u: color = textureGrad( u_Textures[1], var_TexCoord, dx, dy ); break;
	case 2u: color = textureGrad( u_Textures[2], var_TexCoord, dx, dy ); break;
	case 3u: color = textureGrad( u_Textures[3], var_TexCoord, dx, dy ); break;
	case 4u: color = textureGrad( u_Textures[4], var_TexCoord, dx, dy ); break;
	case 5u: color = textureGrad( u_Textures[5], var_TexCoord, dx, dy ); break;
	case 6u: color = textureGrad( u_Textures[6], var_TexCoord, dx, dy ); break;
	case 7u: color = textureGrad( u_Textures[7], var_TexCoord, dx, dy ); break;
	case 8u: color = textureGrad( u_Textures[8], var_TexCoord, dx, dy ); break;
	case 9u: color = textureGrad( u_Textures[9], var_TexCoord, dx, dy ); break;
	case 10u: color = textureGrad( u_Textures[10], var_TexCoord, dx, dy ); break;
	case 11u: color = textureGrad( u_Textures[11], var_TexCoord, dx, dy ); break;
	case 12u: color = textureGrad( u_Textures[12], var_TexCoord, dx, dy ); break;
	case 13u: color = textureGrad( u_Textures[13], var_TexCoord, dx, dy ); break;
	case 14u: color = textureGrad( u_Textures[14], var_TexCoord, dx, dy ); break;
	default: color = textureGrad( u_Textures[15], var_TexCoord, dx, dy ); break;
	}

	color *= var_Color;
	out_FragColor = vec4( color.rgb * color.a, ( var_Data & 256u ) != 0u ? 0.0 : color.a );
}
