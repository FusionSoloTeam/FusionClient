#version 450

// zenteon xenonbloom (daniel oren-ibarra "zenteon", 2024) - ldr adaptation. keeps the originals core: the frame is stretched into log reinhard-jodie space (ireinj with log_whitepoint = 10 -> whitepoint 1 + 2^-10) by xenon_stretch.frag into an rgba16f light map, averaged over the downsample pyramid with the per-level getbc weights exp(-level / (5 * width^2 + 0.01)), and blended back with the physical mode (lerp in that space, level = 0.5 * 0.33334 * intensity), plus the original ign dither on output. omitted: the lens-dirt texture term of getbc (no procdirt texture here, so its factor is 1) and the separate half/quarter-res upsample passes (levels are sampled directly instead). the pyramid (1/2 .. 1/16) is built by the backend with linear blits in rgba16f, mirroring the original downsample passes; all sampling here is therefore already in stretched space.

layout(set = 0, binding = 0) uniform sampler2D g_Source;
layout(set = 1, binding = 0) uniform sampler2D g_Level1;
layout(set = 2, binding = 0) uniform sampler2D g_Level2;
layout(set = 3, binding = 0) uniform sampler2D g_Level3;
layout(set = 4, binding = 0) uniform sampler2D g_Level4;
layout(push_constant) uniform SParams
{
	float m_Intensity;
	float m_Width;
	float m_Fisheye;
	float m_Aspect;
} g_Params;

layout(location = 0) noperspective in vec2 v_Uv;
layout(location = 0) out vec4 FragColor;

const float LOG_WHITE = 10.00140758; // log2(1025.0), from log_whitepoint = 10

vec3 ReinJ(vec3 Color)
{
	return pow(clamp(log2(Color + 1.0) / LOG_WHITE, 0.0, 1.0), vec3(1.0 / 2.2));
}

float LevelWeight(float Level, float Width)
{
	return exp(-Level / (5.0 * Width * Width + 0.01));
}

vec2 WarpUV(vec2 Uv)
{
	if(g_Params.m_Fisheye == 0.0)
		return Uv;
	vec2 Centered = Uv * 2.0 - 1.0;
	Centered.x *= g_Params.m_Aspect;
	const float RadiusNormSq = dot(Centered, Centered) / (1.0 + g_Params.m_Aspect * g_Params.m_Aspect);
	const float Factor = 1.0 - g_Params.m_Fisheye * 0.6 * RadiusNormSq;
	vec2 Warped = Centered * Factor;
	Warped.x /= g_Params.m_Aspect;
	return Warped * 0.5 + 0.5;
}

void main()
{
	const vec2 Uv = WarpUV(v_Uv);
	const float Width = g_Params.m_Width;
	vec3 Input = textureLod(g_Source, Uv, 0.0).rgb;

	vec3 Bloom = Input * LevelWeight(0.0, Width);
	float WeightSum = LevelWeight(0.0, Width);

	Bloom += textureLod(g_Level1, Uv, 0.0).rgb * LevelWeight(1.0, Width);
	WeightSum += LevelWeight(1.0, Width);
	Bloom += textureLod(g_Level2, Uv, 0.0).rgb * LevelWeight(2.0, Width);
	WeightSum += LevelWeight(2.0, Width);
	Bloom += textureLod(g_Level3, Uv, 0.0).rgb * LevelWeight(3.0, Width);
	WeightSum += LevelWeight(3.0, Width);
	Bloom += textureLod(g_Level4, Uv, 0.0).rgb * LevelWeight(4.0, Width);
	WeightSum += LevelWeight(4.0, Width);
	Bloom /= WeightSum;

	const float Level = 0.5 * 0.33334 * g_Params.m_Intensity;
	vec3 Color = ReinJ(mix(Input, Bloom, Level));

	const float Dither = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
	FragColor = vec4(Color + (Dither - 0.5) / 255.0, 1.0);
}
