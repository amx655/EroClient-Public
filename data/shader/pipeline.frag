#ifdef TW_TEXTURED
#ifdef TW_3D_TEXTURED
uniform sampler3D gTextureSampler;
#else
uniform sampler2DArray gTextureSampler;
#endif
#endif

#ifdef TW_MODERN_GL
#ifdef TW_TEXTURED
noperspective in vec3 oTexCoord;
#endif
noperspective in vec4 oVertColor;
out vec4 FragClr;
#endif

#ifndef TW_MODERN_GL
uniform vec4 gClarity;
#endif

void main()
{
#ifdef TW_MODERN_GL
#ifdef TW_TEXTURED
	vec4 TexColor = texture(gTextureSampler, oTexCoord.xyz).rgba;
	FragClr = TexColor.rgba * oVertColor.rgba;
#else
	FragClr = oVertColor.rgba;
#endif
#else
#ifdef TW_TEXTURED
	vec4 TexColor = texture(gTextureSampler, gl_TexCoord[0].xyz).rgba;
	gl_FragColor = TexColor.rgba * gl_Color.rgba;
#else
	gl_FragColor = gl_Color.rgba;
#endif
	if(any(notEqual(gClarity.xyz, vec3(0.0))))
	{
		float light = dot(gl_FragColor.rgb, vec3(0.2126, 0.7152, 0.0722));
		vec3 rgb = mix(vec3(light), gl_FragColor.rgb, 1.0 + gClarity.z);
		gl_FragColor.rgb = clamp((rgb - 0.5) * (1.0 + gClarity.y) + 0.5 + gClarity.x, 0.0, 1.0);
	}
#endif
}

