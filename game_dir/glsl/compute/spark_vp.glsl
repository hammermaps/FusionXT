#version 460
// a streak per spark, from the buffer of spark_update_cs.glsl
struct Spark
{
	vec4	position;	// w: time left
	vec4	velocity;	// w: whole life
	vec4	color;		// w: width
	vec4	motion;		// gravity, 1 = cools down to red
};

layout( std430, binding = 0 ) readonly buffer Sparks
{
	Spark	sparks[];
};

layout( location = 0 ) uniform vec4	u_Origin;	// w: near
layout( location = 1 ) uniform vec4	u_Forward;	// w: far
layout( location = 2 ) uniform vec4	u_Right;	// w: tangent of half the field of view
layout( location = 3 ) uniform vec4	u_Up;		// w: the same
layout( location = 4 ) uniform vec4	u_Fog;		// density, start

layout( location = 0 ) out vec2	var_Corner;
layout( location = 1 ) out vec3	var_Color;

vec3 View( vec3 world )
{
	vec3 seen = world - u_Origin.xyz;
	return vec3( dot( seen, u_Right.xyz ), dot( seen, u_Up.xyz ), dot( seen, u_Forward.xyz ));
}

void main( void )
{
	const vec2 corners[6] = vec2[]( vec2( 0, -1 ), vec2( 1, -1 ), vec2( 1, 1 ), vec2( 0, -1 ), vec2( 1, 1 ), vec2( 0, 1 ));
	Spark spark = sparks[gl_VertexID / 6];

	gl_Position = vec4( 0.0, 0.0, 2.0, 1.0 );	// clipped away
	var_Corner = vec2( 0.0 );
	var_Color = vec3( 0.0 );

	if( spark.position.w <= 0.0 )
		return;

	// the tail shows where the spark came from
	vec3 head = View( spark.position.xyz );
	vec3 tail = View( spark.position.xyz - spark.velocity.xyz * 0.025 );
	if( head.z < u_Origin.w || tail.z < u_Origin.w )
		return;

	vec2 along = head.xy / head.z - tail.xy / tail.z;
	float len = length( along );
	along = len > 0.00001 ? along / len : vec2( 0.0, 1.0 );
	vec2 side = vec2( -along.y, along.x );

	vec2 corner = corners[gl_VertexID % 6];
	vec3 at = corner.x > 0.5 ? head : tail;
	float width = spark.color.w;
	at.xy += side * ( corner.y * width ) + along * (( corner.x > 0.5 ? 1.0 : -1.0 ) * width );

	float near = u_Origin.w, far = u_Forward.w;
	gl_Position = vec4( at.x / u_Right.w, at.y / u_Up.w, ( at.z * ( far + near ) - 2.0 * far * near ) / ( far - near ), at.z );

	var_Corner = vec2( corner.x * 2.0 - 1.0, corner.y );
	float left = clamp( spark.position.w / spark.velocity.w, 0.0, 1.0 );
	float fog = exp2( -u_Fog.x * max( at.z - u_Fog.y, 0.0 ));
	// hot metal cools down from yellow to red, other sparks only fade
	vec3 cooling = mix( vec3( left ), vec3( 1.0, 0.35 + 0.65 * left, left ), spark.motion.y );
	var_Color = spark.color.rgb * cooling * smoothstep( 0.0, 0.25, left ) * fog;
}
