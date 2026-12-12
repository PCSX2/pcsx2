// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

PS_STATIC float manual_lod(float uv_w)
{
#if TFX_STUB_SAMPLE
	return 0.0f;
#else
	float K = cb.lod_params.x;
	float L = cb.lod_params.y;
	float bias = cb.lod_params.z;
	float max_lod = cb.lod_params.w;
	float gs_lod = K - log2(abs(uv_w)) * L;
	return min(gs_lod, max_lod) - bias;
#endif
}

// TEMP/AI GENERATED: Restructured to avoid early returns (old GL drivers). Needs proper testing.
PS_STATIC float4 sample_c(float2 uv)
{
#if TFX_STUB_SAMPLE
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	float4 result;
	__IF__ (PS_TEX_IS_FB != 0)
		result = current_color;
	__ELIF__ (PS_REGION_RECT != 0)
		result = read_tex(uint2(uv));
	__ELSE__
	{
		__IF__ (PS_POINT_SAMPLER != 0)
		{
			// Weird issue with ATI/AMD cards on DX,
			// it looks like they add 127/128 of a texel to sampling coordinates
			// occasionally causing point sampling to erroneously round up.
			// I'm manually adjusting coordinates to the centre of texels here,
			// though the centre is just paranoia, the top left corner works fine.
			// As of 2018 this issue is still present.
			uv = (trunc(uv * cb.wh.zw) + float2(0.5, 0.5)) / cb.wh.zw;
		}
		__ENDIF__

		__IF__ (PS_ADJS == 0 && PS_ADJT == 0)
		{
			uv *= cb.st_scale;
		}
		__ELSE__
		{
			if (PS_ADJS != 0)
				uv.x = (uv.x - cb.st_range.x) * cb.st_range.z;
			else
				uv.x = uv.x * cb.st_scale.x;
			if (PS_ADJT != 0)
				uv.y = (uv.y - cb.st_range.y) * cb.st_range.w;
			else
				uv.y = uv.y * cb.st_scale.y;
		}
		__ENDIF__

		__IF__ (PS_SW_ANISO > 1)
			result = sample_c_af(uv, ps_in.t.w);
		__ELIF__ (PS_AUTOMATIC_LOD != 0)
			result = sample_tex(uv);
		__ELIF__ (PS_MANUAL_LOD != 0)
			result = sample_tex_lod(uv, manual_lod(ps_in.t.w));
		__ELSE__
			result = sample_tex_lod(uv, 0);
		__ENDIF__
	}
	__ENDIF__
	return result;
#endif
}

PS_STATIC float4 sample_p_norm(float u)
{
#if TFX_STUB_SAMPLE
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	return sample_p(uint(u * 255.5f));
#endif
}

PS_STATIC float4 clamp_wrap_uv(float4 uv)
{
#if TFX_STUB_SAMPLE
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	float4 tex_size = cb.wh.xyxy;

	__IF__ (PS_WMS == PS_WMT)
	{
		__IF__ (PS_REGION_RECT != 0 && PS_WMS == 0)
		{
			uv = frac(uv);
		}
		__ELIF__ (PS_REGION_RECT != 0 && PS_WMS == 1)
		{
			uv = saturate(uv);
		}
		__ELIF__ (PS_WMS == 2)
		{
			uv = clamp(uv, cb.uv_min_max.xyxy, cb.uv_min_max.zwzw);
		}
		__ELIF__ (PS_WMS == 3)
		{
			// wrap negative uv coords to avoid an off by one error that shifted
			// textures. Fixes Xenosaga's hair issue.
			if (PS_FST == 0)
				uv = frac(uv);

			uint4 uv_msk_fix = asuint(cb.uv_min_max);
			uv = float4((ushort4(uv * tex_size) & ushort4(uv_msk_fix.xyxy)) | ushort4(uv_msk_fix.zwzw)) / tex_size;
		}
		__ENDIF__
	}
	__ELSE__
	{
		__IF__ (PS_REGION_RECT != 0 && PS_WMS == 0)
		{
			uv.xz = frac(uv.xz);
		}
		__ELIF__ (PS_REGION_RECT != 0 && PS_WMS == 1)
		{
			uv.xz = saturate(uv.xz);
		}
		__ELIF__ (PS_WMS == 2)
		{
			uv.xz = clamp(uv.xz, cb.uv_min_max.xx, cb.uv_min_max.zz);
		}
		__ELIF__ (PS_WMS == 3)
		{
			if (PS_FST == 0)
				uv.xz = frac(uv.xz);

			uint4 uv_msk_fix = asuint(cb.uv_min_max);
			uv.xz = float2((ushort2(uv.xz * tex_size.xx) & ushort2(uv_msk_fix.xx)) | ushort2(uv_msk_fix.zz)) / tex_size.xx;
		}
		__ENDIF__

		__IF__ (PS_REGION_RECT != 0 && PS_WMT == 0)
		{
			uv.yw = frac(uv.yw);
		}
		__ELIF__ (PS_REGION_RECT != 0 && PS_WMT == 1)
		{
			uv.yw = saturate(uv.yw);
		}
		__ELIF__ (PS_WMT == 2)
		{
			uv.yw = clamp(uv.yw, cb.uv_min_max.yy, cb.uv_min_max.ww);
		}
		__ELIF__ (PS_WMT == 3)
		{
			if (PS_FST == 0)
				uv.yw = frac(uv.yw);

			uint4 uv_msk_fix = asuint(cb.uv_min_max);
			uv.yw = float2((ushort2(uv.yw * tex_size.yy) & ushort2(uv_msk_fix.yy)) | ushort2(uv_msk_fix.ww)) / tex_size.yy;
		}
		__ENDIF__
	}
	__ENDIF__

	__IF__ (PS_REGION_RECT != 0)
	{
		// Normalized -> Integer Coordinates.
		uv = clamp(uv * cb.wh.zwzw + cb.st_range.xyxy, cb.st_range.xyxy, cb.st_range.zwzw);
	}
	__ENDIF__

	return uv;
#endif
}

PS_STATIC float4x4 sample_4c(float4 uv)
{
#if TFX_STUB_SAMPLE
	return float4x4(float4(0.0f, 0.0f, 0.0f, 0.0f), float4(0.0f, 0.0f, 0.0f, 0.0f), float4(0.0f, 0.0f, 0.0f, 0.0f), float4(0.0f, 0.0f, 0.0f, 0.0f));
#else
	return float4x4(
		sample_c(uv.xy),
		sample_c(uv.zy),
		sample_c(uv.xw),
		sample_c(uv.zw)
	);
#endif
}

PS_STATIC uint4 sample_4_index(float4 uv)
{
#if TFX_STUB_SAMPLE
	return uint4(0u, 0u, 0u, 0u);
#else
	float4 c;

	// Either GS will send a texture that contains a single alpha channel
	// Or we have an old RT (ie RGBA8) that contains index (4/8) in the alpha channel

	// Note: texture gather can't be used because of special clamping/wrapping
	// Also it doesn't support lod
	c.x = sample_c(uv.xy).a;
	c.y = sample_c(uv.zy).a;
	c.z = sample_c(uv.xw).a;
	c.w = sample_c(uv.zw).a;
	
	uint4 i;
	
	__IF__ (PS_RTA_SRC_CORRECTION != 0)
	{
		i = uint4(round(c * 128.25f)); // Denormalize value
	}
	__ELSE__
	{
		i = uint4(c * 255.5f); // Denormalize value
	}
	__ENDIF__
	
	// TEMP/AI GENERATED: No early returns (old GL drivers). Needs proper testing.
	__IF__ (PS_PAL_FMT == 1)
		i = i & 0xFu;
	__ELIF__ (PS_PAL_FMT == 2)
		i = i >> 4;
	__ENDIF__

	return i;
#endif
}

PS_STATIC float4x4 sample_4p(uint4 u)
{
#if TFX_STUB_SAMPLE
	return float4x4(float4(0.0f, 0.0f, 0.0f, 0.0f), float4(0.0f, 0.0f, 0.0f, 0.0f), float4(0.0f, 0.0f, 0.0f, 0.0f), float4(0.0f, 0.0f, 0.0f, 0.0f));
#else
	return float4x4(
		sample_p(u.x),
		sample_p(u.y),
		sample_p(u.z),
		sample_p(u.w)
	);
#endif
}

PS_STATIC float4 sample_color(float2 st)
{
#if TFX_STUB_SAMPLE
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	__IF__ (PS_TCOFFSETHACK != 0)
		st += cb.tc_offset;
	__ENDIF__

	float4 t;
	float4x4 c;
	float2 dd;

	__IF__ (PS_LTF == 0 && PS_AEM_FMT == FMT_32 && PS_PAL_FMT == 0 && PS_REGION_RECT == 0 && PS_WMS < 2 && PS_WMT < 2)
	{
		c[0] = sample_c(st);
	}
	__ELSE__
	{
		float4 uv;
		__IF__ (PS_LTF != 0)
		{
			uv = st.xyxy + cb.half_texel;
			dd = frac(uv.xy * cb.wh.zw);
			if (PS_FST == 0)
			{
				// Background in Shin Megami Tensei Lucifers
				// I suspect that uv isn't a standard number, so fract is outside of the [0;1] range
				dd = clamp(dd, splat2(0.0f), splat2(0.9999999f));
			}
		}
		__ELSE__
		{
			uv = st.xyxy;
		}
		__ENDIF__

		uv = clamp_wrap_uv(uv);

		__IF__ (PS_PAL_FMT != 0)
			c = sample_4p(sample_4_index(uv));
		__ELSE__
			c = sample_4c(uv);
		__ENDIF__
	}
	__ENDIF__

	UNROLL
	for (int i = 0; i < 4; i++)
	{
		__IF__ (PS_AEM_FMT == FMT_24)
			c[i].a = (PS_AEM == 0 || any_nonzero(c[i].rgb)) ? cb.ta.x : 0.f;
		__ELIF__ (PS_AEM_FMT == FMT_16)
			c[i].a = c[i].a >= 0.5 ? cb.ta.y : PS_AEM == 0 || any_nonzero(int3(c[i].rgb * 255.0f) & int(0xF8)) ? cb.ta.x : 0.f;
		__ENDIF__
	}

	__IF__ (PS_LTF != 0)
		t = lerp(lerp(c[0], c[1], dd.x), lerp(c[2], c[3], dd.x), dd.y);
	__ELSE__
		t = c[0];
	__ENDIF__

	__IF__ (PS_AEM_FMT == FMT_32 && PS_PAL_FMT == 0 && PS_RTA_SRC_CORRECTION != 0)
		t.a = t.a * (128.5f / 255.0f);
	__ENDIF__

	// The 0.05f helps to fix the overbloom of sotc
	// I think the issue is related to the rounding of texture coodinate. The linear (from fixed unit)
	// interpolation could be slightly below the correct one.
	
	return trunc(t * 255.f + 0.05f);
#endif
}

PS_STATIC ushort2 clamp_wrap_uv_depth(ushort2 uv)
{
#if TFX_STUB_SAMPLE
	return ushort2(0u, 0u);
#else
	ushort2 uv_out = uv;
	// Keep the full precision
	// It allow to multiply the ScalingFactor before the 1/16 coeff
	uint4 uv_msk_fix = asuint(cb.uv_min_max);
	ushort4 mask = ushort4(uv_msk_fix << 4);

	__IF__ (PS_WMS == PS_WMT)
	{
		__IF__ (PS_WMS == 2)
			uv_out = clamp(uv, mask.xy, mask.zw);
		__ELIF__ (PS_WMS == 3)
			uv_out = (uv & mask.xy) | mask.zw;
		__ENDIF__
	}
	__ELSE__
	{
		__IF__ (PS_WMS == 2)
			uv_out.x = clamp(uv.x, mask.x, mask.z);
		__ELIF__ (PS_WMS == 3)
			uv_out.x = (uv.x & mask.x) | mask.z;
		__ENDIF__

		__IF__ (PS_WMT == 2)
			uv_out.y = clamp(uv.y, mask.y, mask.w);
		__ELIF__ (PS_WMT == 3)
			uv_out.y = (uv.y & mask.y) | mask.w;
		__ENDIF__
	}
	__ENDIF__

	return uv_out;
#endif
}

PS_STATIC float4 sample_depth(float2 st)
{
#if TFX_STUB_SAMPLE
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	float2 uv_f = float2(clamp_wrap_uv_depth(ushort2(st))) * splat2(cb.scale_factor.x);

	__IF__ (PS_REGION_RECT != 0)
		uv_f = clamp(uv_f + cb.st_range.xy, cb.st_range.xy, cb.st_range.zw);
	__ENDIF__

	uint2 uv = uint2(uv_f);
	float4 t = splat4(0.0f);

	__IF__ (PS_TALES_OF_ABYSS_HLE != 0)
	{
		// Warning: UV can't be used in channel effect
		uint depth = fetch_raw_depth();
		// Convert msb based on the palette
		t = sample_p((depth >> 8) & 0xFFu) * 255.f;
	}
	__ELIF__ (PS_URBAN_CHAOS_HLE != 0)
	{
		// Depth buffer is read as a RGB5A1 texture. The game try to extract the green channel.
		// So it will do a first channel trick to extract lsb, value is right-shifted.
		// Then a new channel trick to extract msb which will shifted to the left.
		// OpenGL uses a FLOAT32 format for the depth so it requires a couple of conversion.
		// To be faster both steps (msb&lsb) are done in a single pass.

		// Warning: UV can't be used in channel effect
		uint depth = fetch_raw_depth();

		// Convert lsb based on the palette
		t = sample_p(depth & 0xFFu) * 255.f;

		// Msb is easier
		float green = float((depth >> 8) & 0xFFu) * 36.f;
		green = min(green, 255.0f);

		t.g += green;
	}
	__ELIF__ (PS_DEPTH_FMT == 1)
	{
		t = convert_depth32_rgba8(fetch_c(uv).r);
	}
	__ELIF__ (PS_DEPTH_FMT == 2)
	{
		t = convert_depth16_rgba8(fetch_c(uv).r);
	}
	__ELIF__ (PS_DEPTH_FMT == 3)
	{
		t = fetch_c(uv) * 255.f;
	}
	__ENDIF__

	__IF__ (PS_AEM_FMT == FMT_24)
		t.a = (PS_AEM == 0 || any_nonzero(t.rgb)) ? 255.f * cb.ta.x : 0.f;
	__ELIF__ (PS_AEM_FMT == FMT_16)
		t.a = t.a >= 128.f ? 255.f * cb.ta.y : (PS_AEM == 0 || any_nonzero(t.rgb)) ? 255.f * cb.ta.x : 0.f;
	__ELIF__ (PS_PAL_FMT != 0 && PS_TALES_OF_ABYSS_HLE == 0 && PS_URBAN_CHAOS_HLE == 0)
		t = trunc(sample_4p(uint4(t.aaaa))[0] * 255.0f + 0.05f);
	__ENDIF__

	return t;
#endif
}
