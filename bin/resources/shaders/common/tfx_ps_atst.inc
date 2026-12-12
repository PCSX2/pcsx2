// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

// TEMP/AI GENERATED: Restructured to avoid early returns (old GL drivers). Needs proper testing.
PS_STATIC bool atst(float4 C)
{
#if TFX_STUB_ATST
	return true;
#else
	float a = C.a;
	bool pass = true;

	__IF__ (PS_ATST == PS_ATST_LEQUAL)
		pass = a <= cb.aref;
	__ELIF__ (PS_ATST == PS_ATST_GEQUAL)
		pass = a >= cb.aref;
	__ELIF__ (PS_ATST == PS_ATST_EQUAL)
		pass = abs(a - cb.aref) <= 0.5f;
	__ELIF__ (PS_ATST == PS_ATST_NOTEQUAL)
		pass = abs(a - cb.aref) >= 0.5f;
	__ENDIF__

	return pass;
#endif
}
