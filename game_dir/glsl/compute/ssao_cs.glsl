#version 460
// ambient occlusion from the depth of the scene at half size (gl_ssao.cpp)
layout( local_size_x = 8, local_size_y = 8 ) in;

layout( binding = 0 ) uniform sampler2D	u_DepthMap;
layout( binding = 1 ) uniform sampler2D	u_SkyDepthMap;
layout( binding = 0, rgba16f ) writeonly uniform image2D	u_Result;	// occlusion, distance

layout( location = 0 ) uniform vec4	u_View;		// tangent of half the field of view (x, y), near, far
layout( location = 1 ) uniform vec4	u_Params;	// radius, strength, there is a sky depth

#define SAMPLES	12

ivec2 g_Size;

float Distance( ivec2 pixel )
{
	pixel = clamp( pixel, ivec2( 0 ), g_Size - 1 );
	return u_View.z * u_View.w / ( u_View.w - texelFetch( u_DepthMap, pixel, 0 ).r * ( u_View.w - u_View.z ));
}

// position in view space: right, up, forward
vec3 Position( ivec2 pixel )
{
	float z = Distance( pixel );
	vec2 ndc = ( vec2( pixel ) + 0.5 ) / vec2( g_Size ) * 2.0 - 1.0;
	return vec3( ndc * u_View.xy * z, z );
}

// sky faces have a depth of their own, nothing else was drawn where it is still there
bool IsSky( ivec2 pixel )
{
	float depth = texelFetch( u_DepthMap, pixel, 0 ).r;
	if( depth >= 1.0 )
		return true;
	return u_Params.z > 0.0 && depth >= texelFetch( u_SkyDepthMap, pixel, 0 ).r;
}

void main( void )
{
	ivec2 target = ivec2( gl_GlobalInvocationID.xy );
	if( any( greaterThanEqual( target, imageSize( u_Result ))))
		return;

	g_Size = textureSize( u_DepthMap, 0 );
	ivec2 pixel = min( target * 2, g_Size - 1 );
	vec3 P = Position( pixel );

	// radius on the screen
	float pixels = min( u_Params.x * 0.5 * float( g_Size.y ) / ( u_View.y * P.z ), 0.12 * float( g_Size.y ));
	if( pixels < 2.0 || IsSky( pixel ))
	{
		imageStore( u_Result, target, vec4( 1.0, P.z, 0.0, 0.0 ));
		return;
	}

	// normal of the surface, from the neighbours which belong to it
	vec3 right = Position( pixel + ivec2( 1, 0 )) - P;
	vec3 left = P - Position( pixel - ivec2( 1, 0 ));
	vec3 up = Position( pixel + ivec2( 0, 1 )) - P;
	vec3 down = P - Position( pixel - ivec2( 0, 1 ));
	vec3 dx = abs( right.z ) < abs( left.z ) ? right : left;
	vec3 dy = abs( up.z ) < abs( down.z ) ? up : down;
	vec3 N = normalize( cross( dy, dx ));

	// the pattern repeats after 4x4 pixels, which the blur removes
	float turn = float(( target.x & 3 ) * 4 + ( target.y & 3 )) * ( 6.2831853 / 16.0 ) * 5.0;
	float radius = u_Params.x;
	float occlusion = 0.0;

	for( int i = 0; i < SAMPLES; i++ )
	{
		float angle = float( i ) * 2.3999632 + turn;
		float reach = sqrt(( float( i ) + 0.5 ) / float( SAMPLES )) * pixels;
		ivec2 other = pixel + ivec2( round( vec2( cos( angle ), sin( angle )) * reach ));
		vec3 V = Position( other ) - P;
		float length2 = max( dot( V, V ), 0.01 );
		// the bias hides the steps of the depth buffer on flat surfaces
		float above = max( dot( N, V ) * inversesqrt( length2 ) - 0.08, 0.0 );
		occlusion += above * max( 1.0 - length2 / ( radius * radius ), 0.0 );
	}

	occlusion = clamp( 1.0 - occlusion * u_Params.y * ( 2.0 / float( SAMPLES )), 0.0, 1.0 );
	imageStore( u_Result, target, vec4( occlusion, P.z, 0.0, 0.0 ));
}
