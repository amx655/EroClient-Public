#ifdef TW_TEXTURED
uniform sampler2D gTextureSampler;
#endif

uniform vec4 gVerticesColor;

noperspective in vec2 texCoord;
noperspective in vec4 vertColor;

out vec4 FragClr;
#if ERO_VARIANT != 0
uniform vec4 gClarity;
#endif
void main()
{
#ifdef TW_TEXTURED
	vec4 tex = texture(gTextureSampler, texCoord);
	FragClr = tex * vertColor * gVerticesColor;
#else
	FragClr = vertColor * gVerticesColor;
#endif
#if ERO_VARIANT != 0
	if(gClarity.w < 0.0)
		FragClr.rgb = vec3(gClarity.w == -1.0 ? 1.0 : 0.0);
	else
	if(any(notEqual(gClarity.xyz, vec3(0.0))))
	{
		float light = dot(FragClr.rgb, vec3(0.2126, 0.7152, 0.0722));
		vec3 rgb = mix(vec3(light), FragClr.rgb, 1.0 + gClarity.z);
		FragClr.rgb = clamp((rgb - 0.5) * (1.0 + gClarity.y) + 0.5 + gClarity.x, 0.0, 1.0);
	}
#endif
}
