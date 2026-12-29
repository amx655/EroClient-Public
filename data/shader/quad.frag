#ifdef TW_QUAD_TEXTURED
uniform sampler2D gTextureSampler;
#endif

#ifndef TW_QUAD_GROUPED
uniform vec4 gVertColors[TW_MAX_QUADS];
#else
uniform vec4 gVertColors[1];
#endif

noperspective in vec4 QuadColor;
#ifndef TW_QUAD_GROUPED
flat in int QuadIndex;
#else
#define QuadIndex 0
#endif
#ifdef TW_QUAD_TEXTURED
noperspective in vec2 TexCoord;
#endif

out vec4 FragClr;
#if ERO_VARIANT != 0
uniform vec4 gClarity;
#endif
void main()
{
#ifdef TW_QUAD_TEXTURED
#if ERO_VARIANT == 0 || __VERSION__ < 130 || defined(TW_TILE_3D_TEXTURED)
	vec4 TexColor = texture(gTextureSampler, TexCoord);
#elif ERO_VARIANT == 2
	vec4 TexColor = textureLod(gTextureSampler, TexCoord, gClarity.w * 0.25 + 1.0);
#else
	vec4 TexColor;
	if(gClarity.w == 1.0)
	{
		vec2 dims = vec2(textureSize(gTextureSampler, 0).xy);
		vec2 center = (floor(TexCoord.xy * dims) + 0.5) / dims;
		TexColor = textureLod(gTextureSampler, center, 0.0);
	}
	else if(gClarity.w == 2.0)
		TexColor = texture(gTextureSampler, TexCoord.xy, 0.75);
	else
		TexColor = texture(gTextureSampler, TexCoord);
#endif
	FragClr = TexColor * QuadColor * gVertColors[QuadIndex];
#else
	FragClr = QuadColor * gVertColors[QuadIndex];
#endif
#if ERO_VARIANT != 0
	if(any(notEqual(gClarity.xyz, vec3(0.0))))
	{
		float light = dot(FragClr.rgb, vec3(0.2126, 0.7152, 0.0722));
		vec3 rgb = mix(vec3(light), FragClr.rgb, 1.0 + gClarity.z);
		FragClr.rgb = clamp((rgb - 0.5) * (1.0 + gClarity.y) + 0.5 + gClarity.x, 0.0, 1.0);
	}
#endif
}
