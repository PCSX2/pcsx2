// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

PS_STATIC float manual_lod(float uv_w)
{
	float K = cb.lod_params.x;
	float L = cb.lod_params.y;
	float bias = cb.lod_params.z;
	float max_lod = cb.lod_params.w;
	float gs_lod = K - log2(abs(uv_w)) * L;
	return min(gs_lod, max_lod) - bias;
}

PS_STATIC float4 sample_c(float2 uv)
{
	float4 result;
	_IF_ (PS_TEX_IS_FB != 0)
		result = current_color;
	_ELIF_ (PS_REGION_RECT != 0)
		result = read_tex(uint2(uv));
	_ELSE_
	{
		_IF_ (PS_POINT_SAMPLER != 0)
		{
			// Weird issue with ATI/AMD cards on DX,
			// it looks like they add 127/128 of a texel to sampling coordinates
			// occasionally causing point sampling to erroneously round up.
			// I'm manually adjusting coordinates to the centre of texels here,
			// though the centre is just paranoia, the top left corner works fine.
			// As of 2018 this issue is still present.
			uv = (trunc(uv * cb.wh.zw) + float2(0.5, 0.5)) / cb.wh.zw;
		}
		_ENDIF_

		_IF_ (PS_ADJS == 0 && PS_ADJT == 0)
		{
			uv *= cb.st_scale;
		}
		_ELSE_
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
		_ENDIF_

		_IF_ (PS_SW_ANISO > 1)
			result = sample_c_af(uv, ps_in.t.w);
		_ELIF_ (PS_AUTOMATIC_LOD != 0)
			result = sample_tex(uv);
		_ELIF_ (PS_MANUAL_LOD != 0)
			result = sample_tex_lod(uv, manual_lod(ps_in.t.w));
		_ELSE_
			result = sample_tex_lod(uv, 0);
		_ENDIF_
	}
	_ENDIF_
	return result;
}

PS_STATIC float4 sample_p_norm(float u)
{
	return sample_p(uint(u * 255.5f));
}

PS_STATIC float4 clamp_wrap_uv(float4 uv)
{
	float4 tex_size = cb.wh.xyxy;

	_IF_ (PS_WMS == PS_WMT)
	{
		_IF_ (PS_REGION_RECT != 0 && PS_WMS == 0)
		{
			uv = frac(uv);
		}
		_ELIF_ (PS_REGION_RECT != 0 && PS_WMS == 1)
		{
			uv = saturate(uv);
		}
		_ELIF_ (PS_WMS == 2)
		{
			uv = clamp(uv, cb.uv_min_max.xyxy, cb.uv_min_max.zwzw);
		}
		_ELIF_ (PS_WMS == 3)
		{
			// wrap negative uv coords to avoid an off by one error that shifted
			// textures. Fixes Xenosaga's hair issue.
			if (PS_FST == 0)
				uv = frac(uv);

			uint4 uv_msk_fix = asuint(cb.uv_min_max);
			uv = float4((ushort4(uv * tex_size) & ushort4(uv_msk_fix.xyxy)) | ushort4(uv_msk_fix.zwzw)) / tex_size;
		}
		_ENDIF_
	}
	_ELSE_
	{
		_IF_ (PS_REGION_RECT != 0 && PS_WMS == 0)
		{
			uv.xz = frac(uv.xz);
		}
		_ELIF_ (PS_REGION_RECT != 0 && PS_WMS == 1)
		{
			uv.xz = saturate(uv.xz);
		}
		_ELIF_ (PS_WMS == 2)
		{
			uv.xz = clamp(uv.xz, cb.uv_min_max.xx, cb.uv_min_max.zz);
		}
		_ELIF_ (PS_WMS == 3)
		{
			if (PS_FST == 0)
				uv.xz = frac(uv.xz);

			uint4 uv_msk_fix = asuint(cb.uv_min_max);
			uv.xz = float2((ushort2(uv.xz * tex_size.xx) & ushort2(uv_msk_fix.xx)) | ushort2(uv_msk_fix.zz)) / tex_size.xx;
		}
		_ENDIF_

		_IF_ (PS_REGION_RECT != 0 && PS_WMT == 0)
		{
			uv.yw = frac(uv.yw);
		}
		_ELIF_ (PS_REGION_RECT != 0 && PS_WMT == 1)
		{
			uv.yw = saturate(uv.yw);
		}
		_ELIF_ (PS_WMT == 2)
		{
			uv.yw = clamp(uv.yw, cb.uv_min_max.yy, cb.uv_min_max.ww);
		}
		_ELIF_ (PS_WMT == 3)
		{
			if (PS_FST == 0)
				uv.yw = frac(uv.yw);

			uint4 uv_msk_fix = asuint(cb.uv_min_max);
			uv.yw = float2((ushort2(uv.yw * tex_size.yy) & ushort2(uv_msk_fix.yy)) | ushort2(uv_msk_fix.ww)) / tex_size.yy;
		}
		_ENDIF_
	}
	_ENDIF_

	_IF_ (PS_REGION_RECT != 0)
	{
		// Normalized -> Integer Coordinates.
		uv = clamp(uv * cb.wh.zwzw + cb.st_range.xyxy, cb.st_range.xyxy, cb.st_range.zwzw);
	}
	_ENDIF_

	return uv;
}

PS_STATIC float4x4 sample_4c(float4 uv)
{
	return float4x4(
		sample_c(uv.xy),
		sample_c(uv.zy),
		sample_c(uv.xw),
		sample_c(uv.zw)
	);
}

PS_STATIC uint4 sample_4_index(float4 uv)
{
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
	
	_IF_ (PS_RTA_SRC_CORRECTION != 0)
	{
		i = uint4(round(c * 128.25f)); // Denormalize value
	}
	_ELSE_
	{
		i = uint4(c * 255.5f); // Denormalize value
	}
	_ENDIF_
	
	_IF_ (PS_PAL_FMT == 1)
		i = i & 0xFu;
	_ELIF_ (PS_PAL_FMT == 2)
		i = i >> 4;
	_ENDIF_

	return i;
}

PS_STATIC float4x4 sample_4p(uint4 u)
{
	return float4x4(
		sample_p(u.x),
		sample_p(u.y),
		sample_p(u.z),
		sample_p(u.w)
	);
}

PS_STATIC float4 sample_color(float2 st)
{
	_IF_ (PS_TCOFFSETHACK != 0)
		st += cb.tc_offset;
	_ENDIF_

	float4 t;
	float4x4 c;
	float2 dd;

	_IF_ (PS_LTF == 0 && PS_AEM_FMT == FMT_32 && PS_PAL_FMT == 0 && PS_REGION_RECT == 0 && PS_WMS < 2 && PS_WMT < 2)
	{
		c[0] = sample_c(st);
	}
	_ELSE_
	{
		float4 uv;
		_IF_ (PS_LTF != 0)
		{
			uv = st.xyxy + cb.half_texel;
			dd = frac(uv.xy * cb.wh.zw);
			if (PS_FST == 0)
			{
				// Background in Shin Megami Tensei Lucifers
				// I suspect that uv isn't a standard number, so fract is outside of the [0;1] range
				dd = clamp(dd, splat2f(0.0f), splat2f(0.9999999f));
			}
		}
		_ELSE_
		{
			uv = st.xyxy;
		}
		_ENDIF_

		uv = clamp_wrap_uv(uv);

		_IF_ (PS_PAL_FMT != 0)
			c = sample_4p(sample_4_index(uv));
		_ELSE_
			c = sample_4c(uv);
		_ENDIF_
	}
	_ENDIF_

	UNROLL
	for (int i = 0; i < 4; i++)
	{
		_IF_ (PS_AEM_FMT == FMT_24)
			c[i].a = (PS_AEM == 0 || any_nonzero(c[i].rgb)) ? cb.ta.x : 0.f;
		_ELIF_ (PS_AEM_FMT == FMT_16)
			c[i].a = c[i].a >= 0.5 ? cb.ta.y : PS_AEM == 0 || any_nonzero(int3(c[i].rgb * 255.0f) & int(0xF8)) ? cb.ta.x : 0.f;
		_ENDIF_
	}

	_IF_ (PS_LTF != 0)
		t = lerp(lerp(c[0], c[1], dd.x), lerp(c[2], c[3], dd.x), dd.y);
	_ELSE_
		t = c[0];
	_ENDIF_

	_IF_ (PS_AEM_FMT == FMT_32 && PS_PAL_FMT == 0 && PS_RTA_SRC_CORRECTION != 0)
		t.a = t.a * (128.5f / 255.0f);
	_ENDIF_

	// The 0.05f helps to fix the overbloom of sotc
	// I think the issue is related to the rounding of texture coodinate. The linear (from fixed unit)
	// interpolation could be slightly below the correct one.
	
	return trunc(t * 255.f + 0.05f);
}

PS_STATIC ushort2 clamp_wrap_uv_depth(ushort2 uv)
{
	ushort2 uv_out = uv;
	// Keep the full precision
	// It allow to multiply the ScalingFactor before the 1/16 coeff
	uint4 uv_msk_fix = asuint(cb.uv_min_max);
	ushort4 mask = ushort4(uv_msk_fix << 4);

	_IF_ (PS_WMS == PS_WMT)
	{
		_IF_ (PS_WMS == 2)
			uv_out = clamp(uv, mask.xy, mask.zw);
		_ELIF_ (PS_WMS == 3)
			uv_out = (uv & mask.xy) | mask.zw;
		_ENDIF_
	}
	_ELSE_
	{
		_IF_ (PS_WMS == 2)
			uv_out.x = clamp(uv.x, mask.x, mask.z);
		_ELIF_ (PS_WMS == 3)
			uv_out.x = (uv.x & mask.x) | mask.z;
		_ENDIF_

		_IF_ (PS_WMT == 2)
			uv_out.y = clamp(uv.y, mask.y, mask.w);
		_ELIF_ (PS_WMT == 3)
			uv_out.y = (uv.y & mask.y) | mask.w;
		_ENDIF_
	}
	_ENDIF_

	return uv_out;
}

PS_STATIC float4 sample_depth(float2 st)
{
	float2 uv_f = float2(clamp_wrap_uv_depth(ushort2(st))) * splat2f(cb.scale_factor.x);

	_IF_ (PS_REGION_RECT != 0)
		uv_f = clamp(uv_f + cb.st_range.xy, cb.st_range.xy, cb.st_range.zw);
	_ENDIF_

	uint2 uv = uint2(uv_f);
	float4 t = splat4f(0.0f);

	_IF_ (PS_TALES_OF_ABYSS_HLE != 0)
	{
		// Warning: UV can't be used in channel effect
		uint depth = fetch_raw_depth();
		// Convert msb based on the palette
		t = sample_p((depth >> 8) & 0xFFu) * 255.f;
	}
	_ELIF_ (PS_URBAN_CHAOS_HLE != 0)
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
	_ELIF_ (PS_DEPTH_FMT == 1)
	{
		t = convert_depth32_rgba8(fetch_c(uv).r);
	}
	_ELIF_ (PS_DEPTH_FMT == 2)
	{
		t = convert_depth16_rgba8(fetch_c(uv).r);
	}
	_ELIF_ (PS_DEPTH_FMT == 3)
	{
		t = fetch_c(uv) * 255.f;
	}
	_ENDIF_

	_IF_ (PS_AEM_FMT == FMT_24)
		t.a = (PS_AEM == 0 || any_nonzero(t.rgb)) ? 255.f * cb.ta.x : 0.f;
	_ELIF_ (PS_AEM_FMT == FMT_16)
		t.a = t.a >= 128.f ? 255.f * cb.ta.y : (PS_AEM == 0 || any_nonzero(t.rgb)) ? 255.f * cb.ta.x : 0.f;
	_ELIF_ (PS_PAL_FMT != 0 && PS_TALES_OF_ABYSS_HLE == 0 && PS_URBAN_CHAOS_HLE == 0)
		t = trunc(sample_4p(uint4(t.aaaa))[0] * 255.0f + 0.05f);
	_ENDIF_

	return t;
}
