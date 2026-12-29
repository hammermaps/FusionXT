// The view of a badly hurt player (ai_wounds): the edges close in round and
// uneven, with veins like in a bloodshot eye which reach towards the middle.

uniform vec4 u_Wounds;	// how bad 0 to 1, strength, time
uniform sampler2D u_WoundMap;

float WoundHash(vec3 p)
{
	p = fract(p * 0.1031);
	p += dot(p, p.zyx + 31.32);
	return fract((p.x + p.y) * p.z);
}

float WoundNoise(vec3 p)
{
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(
		mix(mix(WoundHash(i), WoundHash(i + vec3(1.0, 0.0, 0.0)), f.x),
			mix(WoundHash(i + vec3(0.0, 1.0, 0.0)), WoundHash(i + vec3(1.0, 1.0, 0.0)), f.x), f.y),
		mix(mix(WoundHash(i + vec3(0.0, 0.0, 1.0)), WoundHash(i + vec3(1.0, 0.0, 1.0)), f.x),
			mix(WoundHash(i + vec3(0.0, 1.0, 1.0)), WoundHash(i + vec3(1.0, 1.0, 1.0)), f.x), f.y), f.z);
}

vec3 ApplyWounds(vec3 color, vec2 uv)
{
	float amount = u_Wounds.x;
	if (amount <= 0.0)
		return color;

	// 0 in the middle, 1 at the middle of the edges, a rounded frame
	vec2 p = uv * 2.0 - 1.0;
	float r = pow(pow(abs(p.x), 2.6) + pow(abs(p.y), 2.6), 1.0 / 2.6);
	float inner = 1.08 - 0.45 * amount;
	if (r < inner - 0.38)
		return color;

	vec2 dir = p / max(length(p), 0.0001);
	float uneven = WoundNoise(vec3(dir * 2.6, u_Wounds.z * 0.25)) - 0.5;
	float border = r + 0.22 * uneven;

	float edge = smoothstep(inner - 0.04, inner + 0.42, border);
	color = mix(color, color * vec3(0.8, 0.16, 0.12) + vec3(0.11, 0.0, 0.0), edge * u_Wounds.y);

	// the veins of the picture (make_wound_veins.py), from the rim further in the worse it is
	float reach = clamp((border - (inner - 0.34)) / 0.4, 0.0, 1.0);
	vec2 wobble = vec2(uneven, -uneven) * 0.012;
	float veins = texture(u_WoundMap, uv + wobble).r;
	color = mix(color, vec3(0.3, 0.0, 0.012), clamp(veins * 1.35, 0.0, 1.0) * reach * u_Wounds.y * (0.3 + 0.65 * amount));

	// the outermost rim goes dark
	return color * (1.0 - 0.55 * smoothstep(0.98, 1.32, border) * amount * u_Wounds.y);
}
