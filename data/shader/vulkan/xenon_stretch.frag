#version 450

// xenon bloom pre-pass (bloommap in zenteon_xenonbloom.fx): stretch the captured ldr frame into the log reinhard-jodie space and store it in the rgba16f light map the bloom pyramid is built from. doing the stretch before downsampling is what makes bright pixels dominate the coarse levels; stretching after averaging (8-bit pyramid) dilutes them away.

#ifdef TW_MSAA
layout(set = 0, binding = 0) uniform sampler2DMS g_SourceMS;
layout(push_constant) uniform SMSAAParams
{
	int m_Samples;
} g_MSAAPush;
#else
layout(set = 0, binding = 0) uniform sampler2D g_Source;
#endif

layout(location = 0) noperspective in vec2 v_Uv;
layout(location = 0) out vec4 FragColor;

const float LOG_WHITE = 10.00140758; // log2(1025.0), from log_whitepoint = 10

void main()
{
#ifdef TW_MSAA
	// average the samples after stretching: resolving first would blend a 1px white line into grey and crush its stretched brightness
	const ivec2 Coord = ivec2(gl_FragCoord.xy);
	const int Samples = g_MSAAPush.m_Samples;
	vec3 Color = vec3(0.0);
	for(int i = 0; i < Samples; ++i)
		Color += exp2(pow(texelFetch(g_SourceMS, Coord, i).rgb, vec3(2.2)) * LOG_WHITE) - 1.0;
	FragColor = vec4(Color / float(Samples), 1.0);
#else
	vec3 Color = textureLod(g_Source, v_Uv, 0.0).rgb;
	FragColor = vec4(exp2(pow(Color, vec3(2.2)) * LOG_WHITE) - 1.0, 1.0);
#endif
}
