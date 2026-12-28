#version 450
#extension GL_ARB_separate_shader_objects : enable

#ifdef TW_TILE_TEXTURED
layout(binding = 0) uniform sampler2DArray gTextureSampler;
#endif

layout(push_constant) uniform SVertexColorBO {
	layout(offset = 64) uniform vec4 gVertColor;
	layout(offset = 80) vec4 gControls;
} gColorBO;
#define gClarity gColorBO.gControls

#ifdef TW_TILE_TEXTURED
layout (location = 0) noperspective in vec3 TexCoord;
#endif

layout (location = 0) out vec4 FragClr;
void main()
{
#ifdef TW_TILE_TEXTURED
#if __VERSION__ >= 130 && !defined(TW_TILE_3D_TEXTURED)
	vec4 TexColor;
	if(gClarity.w >= 4.0)
	{
		// Four bilinear taps implement the separable [1 2 1] kernel on a reduced mip.
		float level = floor(gClarity.w * 0.25);
		vec2 d = exp2(level) * 0.5 / vec2(textureSize(gTextureSampler, 0).xy);
		TexColor = 0.25 * (
			textureLod(gTextureSampler, vec3(TexCoord.xy + d, TexCoord.z), level) +
			textureLod(gTextureSampler, vec3(TexCoord.xy - d, TexCoord.z), level) +
			textureLod(gTextureSampler, vec3(TexCoord.xy + vec2(d.x, -d.y), TexCoord.z), level) +
			textureLod(gTextureSampler, vec3(TexCoord.xy - vec2(d.x, -d.y), TexCoord.z), level));
	}
	else if(gClarity.w == 1.0)
	{
		vec2 dims = vec2(textureSize(gTextureSampler, 0).xy);
		vec2 center = (floor(TexCoord.xy * dims) + 0.5) / dims;
		TexColor = textureLod(gTextureSampler, vec3(center, TexCoord.z), 0.0);
	}
	else if(gClarity.w == 2.0)
		TexColor = texture(gTextureSampler, vec3(TexCoord.xy, TexCoord.z), 0.75);
	else
		TexColor = texture(gTextureSampler, TexCoord.xyz);
#else
	vec4 TexColor = texture(gTextureSampler, TexCoord.xyz);
#endif
	FragClr = TexColor * gColorBO.gVertColor;
#else
	FragClr = gColorBO.gVertColor;
#endif
	if(any(notEqual(gClarity.xyz, vec3(0.0))))
	{
		float light = dot(FragClr.rgb, vec3(0.2126, 0.7152, 0.0722));
		vec3 rgb = mix(vec3(light), FragClr.rgb, 1.0 + gClarity.z);
		FragClr.rgb = clamp((rgb - 0.5) * (1.0 + gClarity.y) + 0.5 + gClarity.x, 0.0, 1.0);
	}
}
