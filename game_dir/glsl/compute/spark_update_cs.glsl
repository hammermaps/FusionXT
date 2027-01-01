#version 460
// moves the sparks and lets them bounce off the surfaces the camera sees (gl_gpu_particles.cpp)
layout( local_size_x = 64 ) in;

struct Spark
{
	vec4	position;	// w: time left
	vec4	velocity;	// w: whole life
	vec4	color;		// w: width
	vec4	motion;		// gravity, 1 = cools down to red
};

layout( std430, binding = 0 ) buffer Sparks
{
	Spark	sparks[];
};

layout( binding = 0 ) uniform sampler2D	u_DepthMap;

layout( location = 0 ) uniform vec4	u_Origin;	// w: near
layout( location = 1 ) uniform vec4	u_Forward;	// w: far
layout( location = 2 ) uniform vec4	u_Right;	// w: tangent of half the field of view
layout( location = 3 ) uniform vec4	u_Up;		// w: the same
layout( location = 4 ) uniform vec4	u_Step;		// seconds

ivec2 g_Size;

// distance of what the camera sees at this pixel
float SceneDistance( ivec2 pixel )
{
	float depth = texelFetch( u_DepthMap, clamp( pixel, ivec2( 0 ), g_Size - 1 ), 0 ).r;
	return u_Origin.w * u_Forward.w / ( u_Forward.w - depth * ( u_Forward.w - u_Origin.w ));
}

vec3 ScenePoint( ivec2 pixel )
{
	float z = SceneDistance( pixel );
	vec2 ndc = ( vec2( pixel ) + 0.5 ) / vec2( g_Size ) * 2.0 - 1.0;
	return u_Origin.xyz + ( u_Forward.xyz + u_Right.xyz * ( ndc.x * u_Right.w ) + u_Up.xyz * ( ndc.y * u_Up.w )) * z;
}

void main( void )
{
	uint i = gl_GlobalInvocationID.x;
	if( i >= sparks.length() || sparks[i].position.w <= 0.0 )
		return;

	Spark spark = sparks[i];
	float dt = u_Step.x;

	g_Size = textureSize( u_DepthMap, 0 );
	spark.velocity.z -= spark.motion.x * dt;
	spark.velocity.xyz *= max( 1.0 - 0.6 * dt, 0.0 );
	vec3 next = spark.position.xyz + spark.velocity.xyz * dt;

	vec3 seen = next - u_Origin.xyz;
	float z = dot( seen, u_Forward.xyz );
	vec2 ndc = vec2( dot( seen, u_Right.xyz ) / u_Right.w, dot( seen, u_Up.xyz ) / u_Up.w ) / max( z, 0.001 );
	bool hit = false;

	if( z > u_Origin.w && all( lessThan( abs( ndc ), vec2( 0.999 ))))
	{
		ivec2 pixel = ivec2(( ndc * 0.5 + 0.5 ) * vec2( g_Size ));
		float behind = z - SceneDistance( pixel );

		// a spark far behind a surface only passes it, seen from the camera
		if( behind > 0.0 && behind < 24.0 )
		{
			vec3 P = ScenePoint( pixel );
			vec3 right = ScenePoint( pixel + ivec2( 2, 0 )) - P, left = P - ScenePoint( pixel - ivec2( 2, 0 ));
			vec3 above = ScenePoint( pixel + ivec2( 0, 2 )) - P, below = P - ScenePoint( pixel - ivec2( 0, 2 ));
			vec3 dx = dot( right, right ) < dot( left, left ) ? right : left;
			vec3 dy = dot( above, above ) < dot( below, below ) ? above : below;
			vec3 N = normalize( cross( dx, dy ));
			if( dot( N, u_Origin.xyz - P ) < 0.0 )
				N = -N;

			float towards = dot( spark.velocity.xyz, N );
			if( towards < 0.0 )
			{
				// bounces with less speed along and away from the surface
				spark.velocity.xyz = ( spark.velocity.xyz - N * towards ) * 0.7 - N * ( towards * 0.45 );
				next = spark.position.xyz;
				hit = true;
			}
		}
	}

	spark.position.xyz = next;
	spark.position.w -= dt * ( hit ? 1.5 : 1.0 );
	sparks[i] = spark;
}
