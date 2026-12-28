#ifdef TW_TILE_TEXTURED
#ifdef TW_TILE_3D_TEXTURED
uniform sampler3D gTextureSampler;
#else
uniform sampler2DArray gTextureSampler;
#endif
#endif

uniform vec4 gVertColor;

#ifdef TW_TILE_TEXTURED
noperspective centroid in vec3 TexCoord;
#endif

out vec4 FragClr;

#if ERO_VARIANT != 0
uniform vec4 gClarity;
#endif
void main()
{
#ifdef TW_TILE_TEXTURED
	vec3 realTexCoords = vec3(fract(TexCoord.xy), TexCoord.z);
	vec2 dx = dFdx(TexCoord.xy);
	vec2 dy = dFdy(TexCoord.xy);
	vec4 tex = textureGrad(gTextureSampler, realTexCoords, dx, dy);
	FragClr = tex * gVertColor;
#else
	FragClr = gVertColor;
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
