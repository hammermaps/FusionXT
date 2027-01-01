#version 460
// smooths the occlusion over its 4x4 pattern without crossing edges (gl_ssao.cpp)
layout( local_size_x = 8, local_size_y = 8 ) in;

layout( binding = 0 ) uniform sampler2D	u_Occlusion;	// occlusion, distance
layout( binding = 0, rgba16f ) writeonly uniform image2D	u_Result;

void main( void )
{
	ivec2 pixel = ivec2( gl_GlobalInvocationID.xy );
	ivec2 size = imageSize( u_Result );
	if( any( greaterThanEqual( pixel, size )))
		return;

	vec2 center = texelFetch( u_Occlusion, pixel, 0 ).rg;
	float sum = 0.0, total = 0.0;

	for( int x = -2; x < 2; x++ )
	{
		for( int y = -2; y < 2; y++ )
		{
			vec2 value = texelFetch( u_Occlusion, clamp( pixel + ivec2( x, y ), ivec2( 0 ), size - 1 ), 0 ).rg;
			float weight = exp( -abs( value.g - center.g ) / ( center.g * 0.02 ));
			sum += value.r * weight;
			total += weight;
		}
	}

	imageStore( u_Result, pixel, vec4( sum / max( total, 0.0001 ), center.g, 0.0, 0.0 ));
}
