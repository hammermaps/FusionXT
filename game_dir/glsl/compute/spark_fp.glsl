#version 460
// glowing streak, added to the scene
layout( location = 0 ) in vec2	var_Corner;
layout( location = 1 ) in vec3	var_Color;

layout( location = 0 ) out vec4	out_Color;

void main( void )
{
	float across = max( 1.0 - var_Corner.y * var_Corner.y, 0.0 );
	float ends = max( 1.0 - var_Corner.x * var_Corner.x * var_Corner.x * var_Corner.x, 0.0 );
	out_Color = vec4( var_Color * across * ends, 1.0 );
}
