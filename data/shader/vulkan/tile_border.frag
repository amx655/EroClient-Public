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
layout (location = 0) noperspective centroid in vec3 TexCoord;
#endif

layout (location = 0) out vec4 FragClr;
layout(constant_id = 0) const int ClarityVariant = 0;
void main()
{
#ifdef TW_TILE_TEXTURED
	vec3 realTexCoords = vec3(fract(TexCoord.xy), TexCoord.z);
	vec2 dx = dFdx(TexCoord.xy);
	vec2 dy = dFdy(TexCoord.xy);
	vec4 tex;
	if(ClarityVariant == 1 && gClarity.w == 1.0)
	{
		vec2 dims = vec2(textureSize(gTextureSampler, 0).xy);
		vec2 center = (floor(realTexCoords.xy * dims) + 0.5) / dims;
		tex = textureLod(gTextureSampler, vec3(center, TexCoord.z), 0.0);
	}
	else if(ClarityVariant == 1 && gClarity.w == 2.0)
		tex = textureGrad(gTextureSampler, realTexCoords, dx * 1.68179, dy * 1.68179);
	else
		tex = textureGrad(gTextureSampler, realTexCoords, dx, dy);
	FragClr = tex * gColorBO.gVertColor;
#else
	FragClr = gColorBO.gVertColor;
#endif
	if(ClarityVariant == 0)
		return;
	if(any(notEqual(gClarity.xyz, vec3(0.0))))
	{
		float light = dot(FragClr.rgb, vec3(0.2126, 0.7152, 0.0722));
		vec3 rgb = mix(vec3(light), FragClr.rgb, 1.0 + gClarity.z);
		FragClr.rgb = clamp((rgb - 0.5) * (1.0 + gClarity.y) + 0.5 + gClarity.x, 0.0, 1.0);
	}
}
