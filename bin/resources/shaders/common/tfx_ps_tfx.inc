// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

PS_STATIC float4 tfx(float4 T, float4 C)
{
	float4 C_out;
	float4 FxT = trunc((C * T) / 128.f);
	if (PS_TFX == 0)
		C_out = FxT;
	else if (PS_TFX == 1)
		C_out = T;
	else if (PS_TFX == 2)
		C_out = float4(FxT.rgb, T.a) + C.a;
	else if (PS_TFX == 3)
		C_out = float4(FxT.rgb + C.a, T.a);
	else
		C_out = C;

	if (PS_TCC == 0)
		C_out.a = C.a;

	// Clamp only when it is useful
	if (PS_TFX == 0 || PS_TFX == 2 || PS_TFX == 3)
		C_out = min(C_out, 255.f);

	return floor(C_out);
}
