#pragma once

/*************************************************************************
 * 				 _____ _   _ ____ ___    _    _   _                      *
 * 				| ____| \ | |  _ \_ _|  / \  | \ | |                     *
 * 				|  _| |  \| | | | | |  / _ \ |  \| |                     *
 * 				| |___| |\  | |_| | | / ___ \| |\  |                     *
 * 				|_____|_| \_|____/___/_/   \_\_| \_|                     *
 * 				                                                         *
 *		 Compile-time byte-order detection and conversion.               *
 *************************************************************************/

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace byte
{
	/*
	 * Identifies the byte layout used for a value.
	 */
	enum class byte_order : std::uint8_t
	{
		little,
		big
	};

	/*
	 * Determines the native byte order of the running system.
	 *
	 * The integer 0x01 is examined through a byte array. In a little-endian
	 * system the first byte is 0x01; in a big-endian system it is 0x00.
	 */
	[[nodiscard]] constexpr inline byte_order system_byte_order() noexcept
	{
		const std::uint16_t num{0x01};
		const auto bytes{std::bit_cast<std::array<std::uint8_t, sizeof(std::uint16_t)>>(num)};
		return (bytes.front() == 0) ? byte_order::big : byte_order::little;
	}

	/*
	 * Reports whether the native byte order is little-endian.
	 */
	constexpr inline bool is_little_endian() noexcept
	{
		const std::uint16_t num{0x01};
		const auto bytes{std::bit_cast<std::array<std::uint8_t, sizeof(std::uint16_t)>>(num)};
		return bytes.front() == 1;
	}

	/*
	 * Constrains byte swapping to non-boolean integral types larger than one
	 * byte. Booleans and single-byte types have no meaningful byte pair to
	 * reverse, and floating-point, pointer, and user-defined types are excluded.
	 */
	template <typename T>
	concept byte_swappable = (std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) > 1);

	/*
	 * Reverses the byte representation of an integral value.
	 *
	 * The value is copied into a byte array, the array is reversed in place,
	 * and the resulting bytes are bit-cast back into T. This function does not
	 * perform arithmetic sign conversion or numeric rounding.
	 */
	template <byte_swappable T>
	constexpr inline T byte_swap(T value) noexcept
	{
		auto bytes = std::bit_cast<std::array<std::byte, sizeof(T)>>(value);
		const std::size_t size{sizeof(T)};
		for (std::size_t i{0}; i < size / 2; i++)
		{
			std::swap(bytes[i], bytes[size - i - 1]);
		}
		return std::bit_cast<T>(bytes);
	}

	/*
	 * Converts an integral value to the requested byte order.
	 *
	 * The value is unchanged when it already matches the native system order.
	 * Otherwise byte_swap() reverses its complete byte representation. The
	 * operation is constexpr and noexcept for types satisfying byte_swappable.
	 */
	template <byte_swappable T>
	constexpr inline T order_bytes(T value, byte_order order) noexcept
	{
		auto system_order = (is_little_endian() ? byte_order::little : byte_order::big);

		if (system_order == order)
		{
			return value;
		}

		return byte_swap<T>(value);
	}
} // namespace byte