#version 460
// brings the occlusion to full size along the edges of the scene (gl_ssao.cpp)
layout( binding = 0 ) uniform sampler2D	u_DepthMap;
layout( binding = 1 ) uniform sampler2D	u_Occlusion;	// occlusion, distance at half size

layout( location = 0 ) uniform vec4	u_View;		// tangent of half the field of view (x, y), near, far
layout( location = 1 ) uniform vec4	u_Fog;		// density, start

layout( location = 0 ) out vec4	out_Color;

void main( void )
{
	ivec2 pixel = ivec2( gl_FragCoord.xy );
	float z = u_View.z * u_View.w / ( u_View.w - texelFetch( u_DepthMap, pixel, 0 ).r * ( u_View.w - u_View.z ));

	// the four texels of half size around the pixel, texel i lies on pixel i * 2
	vec2 at = vec2( pixel ) * 0.5;
	ivec2 base = ivec2( floor( at ));
	vec2 part = fract( at );
	ivec2 size = textureSize( u_Occlusion, 0 );
	float sum = 0.0, total = 0.0;

	for( int i = 0; i < 4; i++ )
	{
		ivec2 offset = ivec2( i & 1, i >> 1 );
		vec2 value = texelFetch( u_Occlusion, min( base + offset, size - 1 ), 0 ).rg;
		vec2 share = mix( 1.0 - part, part, vec2( offset ));
		float weight = ( share.x * share.y + 0.001 ) * exp( -abs( value.g - z ) / ( z * 0.02 ));
		sum += value.r * weight;
		total += weight;
	}

	float occlusion = total > 0.00001 ? sum / total : 1.0;

	// no dark corners shining through fog or far away
	float visible = exp2( -u_Fog.x * max( z - u_Fog.y, 0.0 )) * ( 1.0 - smoothstep( 1500.0, 2500.0, z ));
	out_Color = vec4( vec3( mix( 1.0, occlusion, clamp( visible, 0.0, 1.0 ))), 1.0 );
}
