// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#if defined(PCSX2_VULKAN) == defined(PCSX2_OPENGL)
	ERROR: Exactly one of PCSX2_VULKAN or PCSX2_OPENGL should be defined.
#endif

// TEMP/AI GENERATED: Debug stub switches for narrowing down GL driver crashes.
// Set a switch to 1 to replace every function body in that file with a dummy return.
// Rendering will be wrong; this is only for finding which code crashes the driver.
// Shaders are read from resources/shaders at runtime unless BAKE_SHADERS_IN_CPP is on,
// so these can be edited without rebuilding. Disable the shader cache while testing.
#define TFX_STUB_SAMPLE_AF  0 // tfx_ps_sample_af.inc: software anisotropic filtering
#define TFX_STUB_FETCH      0 // tfx_ps_fetch.inc: channel shuffle fetches
#define TFX_STUB_SAMPLE     0 // tfx_ps_sample.inc: texture/palette/depth sampling
#define TFX_STUB_TFX        0 // tfx_ps_tfx.inc: texture function
#define TFX_STUB_ATST       0 // tfx_ps_atst.inc: alpha test
#define TFX_STUB_FOG        0 // tfx_ps_fog.inc: fog
#define TFX_STUB_COLOR      0 // tfx_ps_color.inc: ps_color()
#define TFX_STUB_POST       0 // tfx_ps_post.inc: fbmask, dither, clamp/wrap, alpha correct
#define TFX_STUB_BLEND      0 // tfx_ps_blend.inc: software/hardware blend
#define TFX_STUB_SHUFFLE    0 // tfx_ps_main.inc: ps_shuffle()
#define TFX_STUB_PS_MAIN    0 // tfx_ps_main.inc: ps_main_impl() (stubs out the whole common PS)
#define TFX_STUB_VS         0 // tfx_vs.inc: vs_main_impl(), load_vertex(), load_index()
#define TFX_STUB_VS_EXPAND  0 // tfx_vs.inc: vertex expand (points/lines/sprites/AA1)

/// Start helper macros for shared shader code

#define PCSX2_GLSL

// Types
#define float2 vec2
#define float3 vec3
#define float4 vec4
#define float2x2 mat2x2
#define float2x4 mat2x4
#define float4x4 mat4x4
#define uint2 uvec2
#define uint3 uvec3
#define uint4 uvec4
#define int2 ivec2
#define int3 ivec3
#define int4 ivec4
#define ushort uint
#define ushort2 uvec2
#define ushort3 uvec3
#define ushort4 uvec4
#define short int
#define short2 ivec2
#define short3 ivec3
#define short4 ivec4
#define bool2 bvec2
#define bool3 bvec3
#define bool4 bvec4

// Builtin keywords/functions
#define static
#define ddx dFdx
#define ddy dFdy
#define rsqrt(X) inversesqrt(X)
#define saturate(X) clamp((X), 0.0f, 1.0f)
#define asuint(X) floatBitsToUint(X)
#define MAT_MUL(X, Y) ((X) * (Y))
#define MAT_GET(MAT, X, Y) MAT[Y][X]
#define frac(X) fract(X)
#define lerp mix
// TEMP/AI GENERATED: Use constructors instead of scalar swizzles for old GL drivers. Needs proper testing.
vec2 splat2(float x) { return vec2(x); }
vec3 splat3(float x) { return vec3(x); }
vec4 splat4(float x) { return vec4(x); }
ivec2 splat2(int x) { return ivec2(x); }
ivec3 splat3(int x) { return ivec3(x); }
ivec4 splat4(int x) { return ivec4(x); }
uvec2 splat2(uint x) { return uvec2(x); }
uvec3 splat3(uint x) { return uvec3(x); }
uvec4 splat4(uint x) { return uvec4(x); }
#define IN_PARAM(TYPE, NAME) TYPE NAME
#define IN_OUT_PARAM(TYPE, NAME) inout TYPE NAME
#define IS_NAN_OR_INF_4(X) bool4(int4(isinf(X)) | int4(isnan(X)))
#define UNROLL

// Constants
#define PRIMID_MAX 0x7FFFFFFF
#define VS_Y_FLIP 1.0f
#define EXP2_NEG_32 exp2(-32.0f)
#define EXP2_POS_32 exp2(32.0f)

// Vertex shader helpers
#if PCSX2_VULKAN
	#define VS_SCALE_RAW_Z(Z) (float(Z) * EXP2_NEG_32)
#elif PCSX2_OPENGL
	#define VS_SCALE_RAW_Z(Z) ((HAS_CLIP_CONTROL != 0) ? (float(Z) * EXP2_NEG_32) : ((float(Z) * EXP2_NEG_32) * 2.0f - 1.0f))
#endif
#define VS_LOAD_VERTEX(IDX) vertex_buffer[IDX]
#define VS_LOAD_INDEX(IDX) index_buffer[IDX]
#define VS_NEEDS_EXPAND (VS_EXPAND_TYPE != VS_EXPAND_NONE)

// Pixel shader helpers
#define PS_STATIC
// Unused in VK/GL
#define PS_POINT_SAMPLER 0
#define BROKEN_SHADER_DEPTH 0

/// End helper macros for shared shader code

#include "tfx_defs.inc"
#include "tfx_uniforms.inc"

#ifdef VERTEX_SHADER

// VS input layout as a struct
struct VSInput
{
	float2 st;
	uint4  c;
	float  q;
	uint2  p;
	uint   z;
	uint2  uv;
	float4 f;
};

#if VS_EXPAND_TYPE != VS_EXPAND_NONE

// VS constants for determining base vertex/index in expand shader.
#if PCSX2_VULKAN
layout(push_constant) uniform cb2
#elif PCSX2_OPENGL
layout(std140, binding = 4) uniform cb22
#endif
{
	#define X(TYPE, NAME) TYPE NAME;
		VS_PUSH_CONSTANTS(X)
	#undef X
};

// Vertex buffer for expand shaders (sprites, upscaled lines, AA1 edges, etc.)
#if PCSX2_VULKAN
layout(std140, set = 0, binding = 2)
#elif PCSX2_OPENGL
layout(std140, binding = 2)
#endif
readonly buffer VertexBuffer
{
	VSRawVertex vertex_buffer[];
};

#if HAS_INDEX_BUFFER
	// Index buffer for rearranging vertices in AA1 expand shader.
	// Warning: use std430 instead of std140 so that the ints are tightly packed.
	#if PCSX2_VULKAN
	layout(std430, set = 0, binding = 3) 
	#elif PCSX2_OPENGL
	layout(std430, binding = 3)
	#endif
	readonly buffer IndexBuffer
	{
		uint index_buffer[];
	};
#else
	uint index_buffer[1];
#endif

#endif // VS_EXPAND_TYPE

// Note: vertex/index buffers must be defined before common code is included.
#include "tfx_vs.inc"

// Vertex shader outputs
#if PCSX2_VULKAN
layout(location = 0) out VSOutput
#elif PCSX2_OPENGL
out SHADER
#endif
{
	vec4 t;
	vec4 ti;
	#if VS_IIP != 0
		vec4 c;
	#else
		flat vec4 c;
	#endif
	float inv_cov; // We use the inverse to make it simpler to interpolate.
	flat uint interior; // 1 for triangle interior; 0 for edge;
} vsOut;

// Write real VS outputs from shared code ouput.
void WriteVSOutput(VSOutputGeneric v)
{
	gl_Position = v.p;
	vsOut.t = v.t;
	vsOut.ti = v.ti;
	vsOut.c = v.c;
	vsOut.inv_cov = v.inv_cov;
	vsOut.interior = v.interior;
	#if VS_POINT_SIZE
		gl_PointSize = v.point_size;
	#endif
}

#if VS_EXPAND_TYPE == VS_EXPAND_NONE

// Note: VK and GL have different layouts as GL uses the same layout
// for convert shaders and TFX shaders, and thus has more attributes.
#if PCSX2_VULKAN
	layout(location = 0) in vec2  a_st;
	layout(location = 1) in uvec4 a_c;
	layout(location = 2) in float a_q;
	layout(location = 3) in uvec2 a_p;
	layout(location = 4) in uint  a_z;
	layout(location = 5) in uvec2 a_uv;
	layout(location = 6) in vec4  a_f;
#elif PCSX2_OPENGL
	layout(location = 0) in vec2  a_st;
	layout(location = 2) in uvec4 a_c;
	layout(location = 3) in float a_q;
	layout(location = 4) in uvec2 a_p;
	layout(location = 5) in uint  a_z;
	layout(location = 6) in uvec2 a_uv;
	layout(location = 7) in vec4  a_f;
#endif

// Get VS inputs for shared code.
VSInput GetVSInput()
{
	VSInput vin;
	vin.st = a_st;
	vin.c = a_c;
	vin.q = a_q;
	vin.p = a_p;
	vin.z = a_z;
	vin.uv = a_uv;
	vin.f = a_f;
	return vin;
}

void main()
{
	VSInput vin = GetVSInput();
	VSOutputGeneric vout = vs_main_impl(vin);
	WriteVSOutput(vout);
}

#else // VS_EXPAND_TYPE

void main()
{
	#if PCSX2_VULKAN
		uint vid = uint(gl_VertexIndex);
	#elif PCSX2_OPENGL
		uint vid = uint(gl_VertexID);
	#endif
	VSOutputGeneric vout = vs_expand_impl(vid);
	WriteVSOutput(vout);
}

#endif // VS_EXPAND_TYPE

#endif // VERTEX_SHADER

#ifdef FRAGMENT_SHADER

#define USE_FEEDBACK_SAMPLER (DISABLE_TEXTURE_BARRIER || HAS_FEEDBACK_LOOP_LAYOUT)

// Pixel shader inputs
#if PCSX2_VULKAN
layout(location = 0) in VSOutput
#elif PCSX2_OPENGL
in SHADER
#endif
{
	vec4 t;
	vec4 ti;
	#if PS_IIP != 0
		vec4 c;
	#else
		flat vec4 c;
	#endif
	float inv_cov; // We use the inverse to make it simpler to interpolate.
	flat uint interior; // 1 for triangle interior; 0 for edge;
} vsIn;

#define TARGET_0_QUALIFIER out

// OpenGL: Framebuffer fetch macros
#if PCSX2_OPENGL && HAS_FRAMEBUFFER_FETCH && NEEDS_RT
	// We need to force the colour to be defined here, to read from it.
	// Basically the only scenario where this'll happen is RGBA masked and DATE is active.
	#undef PS_NO_COLOR
	#define PS_NO_COLOR 0
	#if defined(GL_EXT_shader_framebuffer_fetch)
		#undef TARGET_0_QUALIFIER
		#define TARGET_0_QUALIFIER inout
		#define LAST_FRAG_COLOR o_col0
	#elif defined(GL_ARM_shader_framebuffer_fetch)
		#define LAST_FRAG_COLOR gl_LastFragColorARM
	#endif
#endif

// Pixel shader outputs
#if PS_RETURN_COLOR
	#if !PS_NO_COLOR1
		layout(location = 0, index = 0) TARGET_0_QUALIFIER vec4 o_col0;
		layout(location = 0, index = 1) out vec4 o_col1;
	#elif !PS_NO_COLOR
		layout(location = 0) TARGET_0_QUALIFIER vec4 o_col0;
	#endif
#endif

#if SW_DEPTH && PS_NO_COLOR1 && !(PS_ROV_COLOR || PS_ROV_DEPTH) && (PS_DEPTH_FEEDBACK_SUPPORT == 2)
	#if PCSX2_VULKAN
		#if !PS_NO_COLOR || PS_DATE >= 5
			// Color target occupies location 1.
			layout(location = 1) out float o_col1;
		#else
			// No color target.
			layout(location = 0) out float o_col1;
		#endif
	#elif PCSX2_OPENGL
		// Use FB fetch for the feedback if it's available.
		#if HAS_FRAMEBUFFER_FETCH
			layout(location = 1) inout float o_col1;
		#else
			layout(location = 1) out float o_col1;
		#endif
	#endif
#endif

// Pixels shader resource declarations.
#if PCSX2_VULKAN
	#if NEEDS_TEX
		layout(set = 1, binding = 0) uniform sampler2D Texture;
		layout(set = 1, binding = 1) uniform texture2D Palette;
	#endif
	#if PS_DATE == 3
		layout(set = 1, binding = 4) uniform texture2D PrimMinTexture;
	#endif
	#if PS_ROV_COLOR
		layout(set = 1, binding = 2, rgba8) uniform restrict coherent image2D RtImageRov;
	#endif
	#if PS_ROV_COLOR
		layout(set = 1, binding = 3, r32f) uniform restrict coherent image2D DepthImageRov;
	#endif

	#if USE_FEEDBACK_SAMPLER
		#if (NEEDS_RT && !PS_ROV_COLOR)
			layout(set = 1, binding = 2) uniform texture2D RtSampler;
		#endif
		#if (SW_DEPTH && !PS_ROV_DEPTH)
			layout(set = 1, binding = 3) uniform texture2D DepthSampler;
		#endif
	#else
		// Must consider each case separately since the input attachment indices must be consecutive.
		#if (NEEDS_RT && !PS_ROV_COLOR) && (SW_DEPTH && !PS_ROV_DEPTH)
			layout(input_attachment_index = 0, set = 1, binding = 2) uniform subpassInput RtSampler;
			layout(input_attachment_index = 1, set = 1, binding = 3) uniform subpassInput DepthSampler;
		#elif (NEEDS_RT && !PS_ROV_COLOR)
			layout(input_attachment_index = 0, set = 1, binding = 2) uniform subpassInput RtSampler;
		#elif (SW_DEPTH && !PS_ROV_DEPTH)
			layout(input_attachment_index = 0, set = 1, binding = 3) uniform subpassInput DepthSampler;
		#endif
	#endif
#elif PCSX2_OPENGL
	#if NEEDS_TEX
		layout(binding = 0) uniform sampler2D Texture;
		layout(binding = 1) uniform sampler2D Palette;
	#endif
	#if !HAS_FRAMEBUFFER_FETCH && NEEDS_RT
		layout(binding = 2) uniform sampler2D RtSampler;
	#endif
	#if PS_DATE == 3
		layout(binding = 3) uniform sampler2D PrimMinTexture;
	#endif
	#if (PS_DEPTH_FEEDBACK_SUPPORT == 1 || (PS_DEPTH_FEEDBACK_SUPPORT == 2 && !HAS_FRAMEBUFFER_FETCH)) && SW_DEPTH
		layout(binding = 4) uniform sampler2D DepthSampler;
	#endif
#endif

#if ZWRITE && PS_HAS_CONSERVATIVE_DEPTH && !SW_DEPTH
	layout(depth_less) out float gl_FragDepth;
#endif

#if PS_ROV_COLOR || PS_ROV_DEPTH
	layout(pixel_interlock_ordered) in;
#endif

#if PS_ROV_EARLYDEPTHSTENCIL
	layout(early_fragment_tests) in;
#endif

vec4 RtLoad(ivec2 xy)
{
#if PCSX2_VULKAN
	#if PS_ROV_COLOR
		return imageLoad(RtImageRov, xy);
	#elif NEEDS_RT && USE_FEEDBACK_SAMPLER
		return texelFetch(RtSampler, xy, 0);
	#elif NEEDS_RT
		return subpassLoad(RtSampler);
	#else
		return vec4(0.0f);
	#endif
#elif PCSX2_OPENGL
	#if !NEEDS_RT
		return vec4(0.0f);
	#elif HAS_FRAMEBUFFER_FETCH
		return LAST_FRAG_COLOR;
	#else
		return texelFetch(RtSampler, xy, 0);
	#endif
#endif
}

float DepthLoad(ivec2 xy)
{
#if PCSX2_VULKAN
	#if PS_ROV_DEPTH
		return imageLoad(DepthImageRov, xy).r;
	#elif SW_DEPTH && USE_FEEDBACK_SAMPLER
		return texelFetch(DepthSampler, xy, 0).r;
	#elif SW_DEPTH
		return subpassLoad(DepthSampler).r;
	#else
		return 0.0f;
	#endif
#elif PCSX2_OPENGL
	#if !SW_DEPTH
		return 0.0f;
	#elif HAS_FRAMEBUFFER_FETCH && (PS_DEPTH_FEEDBACK_SUPPORT == 2)
		return o_col1;
	#else
		return texelFetch(DepthSampler, xy, 0).r;
	#endif
#endif
}

void RtWrite(int2 xy, float4 c)
{
#if PS_ROV_COLOR
	imageStore(RtImageRov, xy, c);
#endif
}

void DepthWrite(int2 xy, float d)
{
#if PS_ROV_DEPTH
	imageStore(DepthImageRov, xy, vec4(d, 0, 0, 1.0f));
#endif
}

vec4 sample_tex(vec2 uv)
{
#if NEEDS_TEX
	return texture(Texture, uv);
#else
	return vec4(0);
#endif
}

vec4 sample_tex_lod(vec2 uv, float lod)
{
#if NEEDS_TEX
	return textureLod(Texture, uv, lod);
#else
	return vec4(0);
#endif
}

vec4 read_tex(uvec2 pos)
{
#if NEEDS_TEX
	return texelFetch(Texture, int2(pos), 0);
#else
	return vec4(0);
#endif
}

uvec2 get_tex_dims()
{
#if NEEDS_TEX
	return uvec2(textureSize(Texture, 0));
#else
	return uvec2(0);
#endif
}

float read_primid(uvec2 pos)
{
#if PS_DATE == 3
	return texelFetch(PrimMinTexture, int2(pos), 0).r;
#else
	return 0.0f;
#endif
}

vec4 sample_p(uint idx)
{
#if NEEDS_TEX
	return texelFetch(Palette, int2(idx, 0), 0);
#else
	return vec4(0);
#endif
}

// Get pixel shader inputs for shared code.
PSInputGeneric GetPSInput()
{
	PSInputGeneric ps_in;
	ps_in.p = gl_FragCoord;
	ps_in.t = vsIn.t;
	ps_in.ti = vsIn.ti;
	ps_in.c = vsIn.c;
	ps_in.inv_cov = vsIn.inv_cov;
	ps_in.interior = vsIn.interior;
	return ps_in;
}

// Pixel shader global state
// TEMP/AI GENERATED: Initializer restored (Mesa warns about ps_in being used uninitialized without it). Needs proper testing.
PSInputGeneric ps_in = PSInputGeneric(
	vec4(0.0f), // p
	vec4(0.0f), // t
	vec4(0.0f), // ti
	vec4(0.0f), // c
	0.0f,       // inv_cov
	0u          // interior
);
vec4 current_color = vec4(0, 0, 0, 0);
float current_depth = 0.0f;
uint prim_id = 0u;
bool color_discarded = false;
bool depth_discarded = false;

#if PCSX2_OPENGL
	// TEMP/AI GENERATED: Do the actual discard in main() instead of a helper function (old GL drivers).
	// ps_main_impl() only sets a flag (no early return) and main() discards. Needs proper testing.
	bool ps_discard_all = false;
	#define PS_DISCARD_ALL() { ps_discard_all = true; }
#endif

// Include the common PS implementation code
#include "tfx_ps.inc"

void main()
{
	ps_in = GetPSInput();
	// TEMP/AI GENERATED: Only read gl_PrimitiveID when needed (old Intel drivers). Needs proper testing.
	#if NEED_PRIMID
		prim_id = uint(gl_PrimitiveID);
	#endif

	ivec2 coord = ivec2(ps_in.p.xy);

	#if PS_ROV_COLOR || PS_ROV_DEPTH
		beginInvocationInterlockARB();
	#endif

	current_depth = DepthLoad(coord);

	current_color = RtLoad(coord);

	PSOutputGeneric psout = ps_main_impl();

	#if PCSX2_OPENGL
		if (ps_discard_all)
			discard;
	#endif

	#if PS_RETURN_COLOR
		o_col0 = psout.c0;
		#if !PS_NO_COLOR1
			o_col1 = psout.c1;
		#endif
	#elif PS_RETURN_COLOR_ROV
		if (!color_discarded)
			RtWrite(coord, psout.c0);
	#endif
	
	// Writing back depth
	#if PS_RETURN_DEPTH
		gl_FragDepth = psout.depth;
		#if SW_DEPTH && PS_NO_COLOR1 && (PS_DEPTH_FEEDBACK_SUPPORT == 2)
			// Depth as color write. For depth as color feedback we write to both
			// color copy and real depth to avoid having to copy back to real depth.
			// Warning: do not write o_col1 until the end since the value might
			// be needed for FB fetch in sample_from_depth().
			o_col1 = psout.depth;
		#endif
	#elif PS_RETURN_DEPTH_ROV
		if (!depth_discarded)
			DepthWrite(coord, psout.depth);
	#endif

	#if PS_ROV_COLOR || PS_ROV_DEPTH
		endInvocationInterlockARB();
	#endif
}

#endif
