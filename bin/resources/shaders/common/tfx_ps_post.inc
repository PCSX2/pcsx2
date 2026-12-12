// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

PS_STATIC void ps_fbmask(IN_OUT_PARAM(float4, C))
{
#if TFX_STUB_POST
#else
	__IF__ (PS_FBMASK != 0)
	{
		float multi_rgb = (PS_COLCLIP_HW != 0) ? 65535.f : 255.f;
		float multi_a = (PS_RTA_CORRECTION != 0) ? 128.0f : 255.0f;
		float4 RT = current_color;
		RT.rgb = trunc(RT.rgb * multi_rgb + splat3(0.1f));
		RT.a = round(RT.a * multi_a);
		C = float4((uint4(int4(C)) & ~cb.fbmask) | (uint4(RT) & cb.fbmask));
	}
	__ENDIF__
#endif
}

// TEMP/AI GENERATED: Restructured to avoid early returns (old GL drivers). Needs proper testing.
PS_STATIC void ps_dither(IN_OUT_PARAM(float4, C), float As)
{
#if TFX_STUB_POST
#else
	__IF__ (PS_DITHER != 0 && PS_DITHER != 3)
	{
		ushort2 fpos;
		__IF__ (PS_DITHER == 2)
			fpos = ushort2(ps_in.p.xy);
		__ELSE__
			fpos = ushort2(ps_in.p.xy * splat2(cb.scale_factor.y));
		__ENDIF__
		float value = MAT_GET(cb.dither_matrix, fpos.x & 3u, fpos.y & 3u);

		// The idea here is we add on the dither amount adjusted by the alpha before it goes to the hw blend
		// so after the alpha blend the resulting value should be the same as (Cs - Cd) * As + Cd + Dither.
		__IF__ (PS_DITHER_ADJUST != 0)
		{
			float Alpha = PS_BLEND_C == 2 ? cb.alpha_fix : As;
			value *= Alpha > 0.f ? min(1.f / Alpha, 1.f) : 1.f;
		}
		__ENDIF__

		__IF__ (PS_ROUND_INV != 0)
			C.rgb -= value;
		__ELSE__
			C.rgb += value;
		__ENDIF__
	}
	__ENDIF__
#endif
}

PS_STATIC void ps_color_clamp_wrap(IN_OUT_PARAM(float4, C))
{
#if TFX_STUB_POST
#else
	// When dithering the bottom 3 bits become meaningless and cause lines in the picture
	// so we need to limit the color depth on dithered items
	__IF__ (SW_BLEND || (PS_DITHER > 0 && PS_DITHER < 3) || PS_FBMASK != 0)
	{
		__IF__ (PS_DST_FMT == FMT_16 && PS_BLEND_MIX == 0 && PS_ROUND_INV != 0)
			C.rgb += 7.f; // Need to round up, not down since the shader will invert
		__ENDIF__

		// Correct the Color value based on the output format
		__IF__ (PS_COLCLIP == 0 && PS_COLCLIP_HW == 0)
			C.rgb = clamp(C.rgb, 0.f, 255.f); // Standard Clamp
		__ENDIF__

		// FIXME rouding of negative float?
		// compiler uses trunc but it might need floor

		// Warning: normally blending equation is mult(A, B) = A * B >> 7. GPU have the full accuracy
		// GS: Color = 1, Alpha = 255 => output 1
		// GPU: Color = 1/255, Alpha = 255/255 * 255/128 => output 1.9921875
		// In 16 bits format, only 5 bits of colors are used. It impacts shadows computation of Castlevania
		__IF__ (PS_DST_FMT == FMT_16 && PS_DITHER != 3 && (PS_BLEND_MIX == 0 || PS_DITHER != 0))
			C.rgb = float3(short3(C.rgb) & short(0xF8));
		__ELIF__ (PS_COLCLIP == 1 || PS_COLCLIP_HW == 1)
			C.rgb = float3(short3(C.rgb) & short(0xFF));
		__ENDIF__
	}
	__ELIF__ (PS_DST_FMT == FMT_16 && PS_DITHER != 3 && PS_BLEND_MIX == 0 && PS_BLEND_HW == 0)
		C.rgb = float3(short3(C.rgb) & short(0xF8));
	__ENDIF__
#endif
}

PS_STATIC void ps_alpha_correct(IN_OUT_PARAM(float4, C))
{
#if TFX_STUB_POST
#else
	__IF__ (PS_DST_FMT == FMT_16)
	{
		float A_one = 128.f;
		C.a = (PS_FBA != 0) ? A_one : step(128.f, C.a) * A_one;
	}
	__ELIF__ (PS_DST_FMT == FMT_32 && PS_FBA != 0)
	{
		if (C.a < 128.f)
			C.a += 128.f;
	}
	__ENDIF__
#endif
}
