#version 450
#extension GL_ARB_separate_shader_objects : enable

#ifdef TW_QUAD_TEXTURED
layout (set = 0, binding = 0) uniform sampler2D gTextureSampler;
#endif

#ifdef TW_QUAD_TEXTURED
#define UBOSetIndex 1
#else
#define UBOSetIndex 0
#endif

struct SQuadUniformEl {
	vec4 gVertColor;
	vec2 gOffset;
	float gRotation;
};

#ifndef TW_QUAD_GROUPED
#define TW_MAX_QUADS 256

layout (std140, set = UBOSetIndex, binding = 1) uniform SOffBO {
	uniform SQuadUniformEl gUniEls[TW_MAX_QUADS];
} gQuadBO;
#else
#define gQuadBO gPosBO
#define QuadIndex 0
#endif

layout(push_constant) uniform SPosBO {
	layout(offset = 0) uniform mat4x2 gPos;
#ifdef TW_QUAD_GROUPED
	layout(offset = 32) uniform SQuadUniformEl gUniEls[1];
#else
	layout(offset = 32) uniform int gQuadOffset;
#endif
	layout(offset = 80) vec4 gControls;
} gPosBO;
#define gClarity gPosBO.gControls

layout (location = 0) noperspective in vec4 QuadColor;
#ifndef TW_QUAD_GROUPED
layout (location = 1) flat in int QuadIndex;
#endif
#ifdef TW_QUAD_TEXTURED
#ifndef TW_QUAD_GROUPED
layout (location = 2) noperspective in vec2 TexCoord;
#else
layout (location = 1) noperspective in vec2 TexCoord;
#endif
#endif

layout (location = 0) out vec4 FragClr;
layout(constant_id = 0) const int ClarityVariant = 0;
void main()
{
#ifdef TW_QUAD_TEXTURED
	vec4 TexColor;
	if(ClarityVariant == 2)
		TexColor = textureLod(gTextureSampler, TexCoord, gClarity.w * 0.25 + 1.0);
	else if(ClarityVariant == 1 && gClarity.w == 1.0)
	{
		vec2 dims = vec2(textureSize(gTextureSampler, 0).xy);
		vec2 center = (floor(TexCoord.xy * dims) + 0.5) / dims;
		TexColor = textureLod(gTextureSampler, center, 0.0);
	}
	else if(ClarityVariant == 1 && gClarity.w == 2.0)
		TexColor = texture(gTextureSampler, TexCoord.xy, 0.75);
	else
		TexColor = texture(gTextureSampler, TexCoord);
	FragClr = TexColor * QuadColor * gQuadBO.gUniEls[QuadIndex].gVertColor;
#else
	FragClr = QuadColor * gQuadBO.gUniEls[QuadIndex].gVertColor;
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
