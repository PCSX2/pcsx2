// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

PS_STATIC uint fetch_raw_depth()
{
#if TFX_STUB_FETCH
	return 0u;
#else
	return uint(read_tex(uint2(ps_in.p.xy + cb.channel_shuffle_offset)).x * EXP2_POS_32);
#endif
}

PS_STATIC float4 fetch_raw_color()
{
#if TFX_STUB_FETCH
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	__IF__ (PS_TEX_IS_FB != 0)
		return current_color;
	__ELSE__
		return read_tex(uint2(ps_in.p.xy + cb.channel_shuffle_offset));
	__ENDIF__
#endif
}

PS_STATIC float4 fetch_c(uint2 uv)
{
#if TFX_STUB_FETCH
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	__IF__ (PS_TEX_IS_FB != 0)
		return current_color;
	__ELSE__
		return read_tex(uv);
	__ENDIF__
#endif
}

PS_STATIC float4 fetch_red()
{
#if TFX_STUB_FETCH
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	float rt = PS_TEX_IS_DEPTH ? float(fetch_raw_depth() & 0xFFu) / 255.f : fetch_raw_color().r;
	return sample_p_norm(rt) * 255.f;
#endif
}

PS_STATIC float4 fetch_green()
{
#if TFX_STUB_FETCH
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	float rt = PS_TEX_IS_DEPTH ? float((fetch_raw_depth() >> 8) & 0xFFu) / 255.f : fetch_raw_color().g;
	return sample_p_norm(rt) * 255.f;
#endif
}

PS_STATIC float4 fetch_blue()
{
#if TFX_STUB_FETCH
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	float rt = PS_TEX_IS_DEPTH ? float((fetch_raw_depth() >> 16) & 0xFFu) / 255.f : fetch_raw_color().b;
	return sample_p_norm(rt) * 255.f;
#endif
}

PS_STATIC float4 fetch_alpha()
{
#if TFX_STUB_FETCH
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	return sample_p_norm(fetch_raw_color().a) * 255.f;
#endif
}

PS_STATIC float4 fetch_rgb()
{
#if TFX_STUB_FETCH
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	float4 rt = fetch_raw_color();
	return float4(sample_p_norm(rt.r).r, sample_p_norm(rt.g).g, sample_p_norm(rt.b).b, 1) * 255.f;
#endif
}

PS_STATIC float4 fetch_gXbY()
{
#if TFX_STUB_FETCH
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
#else
	__IF__ (PS_TEX_IS_DEPTH)
	{
		uint depth = fetch_raw_depth();
		uint bg = (depth >> (8u + cb.channel_shuffle_green_shift)) & 0xFFu;
		return splat4(float(bg));
	}
	__ELSE__
	{
		uint4 rt = uint4(fetch_raw_color() * 255.0f);
		uint green = (rt.g >> cb.channel_shuffle_green_shift) & cb.channel_shuffle_green_mask;
		uint blue  = (rt.b << cb.channel_shuffle_blue_shift)  & cb.channel_shuffle_blue_mask;
		return splat4(float(green | blue));
	}
	__ENDIF__
#endif
}
