// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "common/Pcsx2Defs.h"

#ifndef __has_builtin
	#define __has_builtin(x) 0
#endif

#if !__has_builtin(__builtin_mul_overflow)
	#include <intrin.h>
#endif

#if !__has_builtin(__builtin_mul_overflow) || !__has_builtin(__builtin_add_overflow) || !__has_builtin(__builtin_sub_overflow)
	#include <type_traits>
#endif

namespace Common
{
	template <typename T> [[nodiscard]]
	static constexpr inline __fi bool CheckedMul(T a, T b, T* c)
	{
#if __has_builtin(__builtin_mul_overflow)
		return !__builtin_mul_overflow(a, b, c);
#else
		static_assert(sizeof(T) <= sizeof(u64));
		if constexpr (sizeof(T) == sizeof(u64))
		{
			if constexpr (std::is_signed_v<T>)
			{
				s64 ch = __mulh(a, b);
				*c = a * b;
				return ch == *c >> 63;
			}
			else
			{
				u64 ch = __umulh(a, b);
				*c = a * b;
				return !ch;
			}
		}
		else
		{
			using i64 = std::conditional_t<std::is_signed_v<T>, s64, u64>;
			i64 c64 = static_cast<i64>(a) * static_cast<i64>(b);
			*c = static_cast<T>(c64);
			return *c == c64;
		}
#endif
	}

	template <typename T> [[nodiscard]]
	static constexpr inline __fi bool CheckedAdd(T a, T b, T* c)
	{
#if __has_builtin(__builtin_add_overflow)
		return !__builtin_add_overflow(a, b, c);
#else
		if constexpr (std::is_signed_v<T>)
		{
			if constexpr (sizeof(T) >= sizeof(u64))
			{
				using UT = std::make_unsigned_t<T>;
				UT ua = static_cast<UT>(a);
				UT ub = static_cast<UT>(b);
				UT uc = ua + ub;
				UT highbit = static_cast<UT>(1) << (sizeof(T) * 8 - 1);
				*c = static_cast<UT>(uc);
				return !((~(ua ^ ub) & (ua ^ uc)) & highbit);
			}
			else
			{
				s64 c64 = static_cast<s64>(a) + static_cast<s64>(b);
				*c = static_cast<T>(c64);
				return *c == c64;
			}
		}
		else
		{
			*c = a + b;
			return *c >= a;
		}
#endif
	}

	template <typename T> [[nodiscard]]
	static constexpr inline __fi bool CheckedSub(T a, T b, T* c)
	{
#if __has_builtin(__builtin_sub_overflow)
		return !__builtin_sub_overflow(a, b, c);
#else
		if constexpr (std::is_signed_v<T>)
		{
			if constexpr (sizeof(T) >= sizeof(u64))
			{
				using UT = std::make_unsigned_t<T>;
				UT ua = static_cast<UT>(a);
				UT ub = static_cast<UT>(b);
				UT uc = ua - ub;
				UT highbit = static_cast<UT>(1) << (sizeof(T) * 8 - 1);
				*c = static_cast<T>(uc);
				return !(((ua ^ ub) & (ua ^ uc)) & highbit);
			}
			else
			{
				s64 c64 = static_cast<s64>(a) - static_cast<s64>(b);
				*c = static_cast<T>(c64);
				return *c == c64;
			}
		}
		else
		{
			*c = a - b;
			return a >= b;
		}
#endif
	}
} // namespace Common
