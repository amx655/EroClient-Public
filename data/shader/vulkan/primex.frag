#version 450
#extension GL_ARB_separate_shader_objects : enable

#ifdef TW_TEXTURED
layout(binding = 0) uniform sampler2D gTextureSampler;
#endif

layout(push_constant) uniform SVertexColorBO {
	layout(offset = 48) vec4 gVerticesColor;
	layout(offset = 80) vec4 gControls;
} gColorBO;
#define gClarity gColorBO.gControls

layout (location = 0) noperspective in vec2 texCoord;
layout (location = 1) noperspective in vec4 vertColor;

layout (location = 0) out vec4 FragClr;
layout(constant_id = 0) const int ClarityVariant = 0;
void main()
{
#ifdef TW_TEXTURED
	vec4 tex = texture(gTextureSampler, texCoord);
	FragClr = tex * vertColor * gColorBO.gVerticesColor;
#else
	FragClr = vertColor * gColorBO.gVerticesColor;
#endif
	if(ClarityVariant == 0)
		return;
	if(gClarity.w < 0.0)
		FragClr.rgb = vec3(gClarity.w == -1.0 ? 1.0 : 0.0);
	else
	if(any(notEqual(gClarity.xyz, vec3(0.0))))
	{
		float light = dot(FragClr.rgb, vec3(0.2126, 0.7152, 0.0722));
		vec3 rgb = mix(vec3(light), FragClr.rgb, 1.0 + gClarity.z);
		FragClr.rgb = clamp((rgb - 0.5) * (1.0 + gClarity.y) + 0.5 + gClarity.x, 0.0, 1.0);
	}
}
