#version 460
// one triangle over the whole picture
void main( void )
{
	gl_Position = vec4( vec2( gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0 ), 0.0, 1.0 );
}
