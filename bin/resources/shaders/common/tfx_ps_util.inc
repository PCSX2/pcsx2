// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

PS_STATIC void discard_all()
{
	_IF_ (PS_ROV_COLOR != 0 || PS_ROV_DEPTH != PS_ROV_DEPTH_NONE)
		color_discarded = depth_discarded = true;
	_ELSE_
		discard;
	_ENDIF_
}

PS_STATIC void discard_color(IN_OUT_PARAM(float4, color))
{
	_IF_ (PS_ROV_COLOR != 0)
		color_discarded = true;
	_ELSE_
		color = current_color;
	_ENDIF_
}

PS_STATIC void discard_depth(IN_OUT_PARAM(float, depth))
{
	_IF_ (PS_ROV_DEPTH == PS_ROV_DEPTH_READ_WRITE)
		depth_discarded = true;
	_ELSE_
		depth = current_depth;
	_ENDIF_
}
