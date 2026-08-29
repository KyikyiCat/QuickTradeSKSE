#pragma once

#include <cstdint>
#include <limits>

namespace QT::InputSupport
{
	inline constexpr std::uint32_t kMouseButtonCount = 8;
	inline constexpr std::uint32_t kInvalidMouseButton = std::numeric_limits<std::uint32_t>::max();

	[[nodiscard]] constexpr std::uint32_t NormalizeHeldMouseButton(
		std::uint32_t a_mappedInput) noexcept
	{
		return a_mappedInput < kMouseButtonCount ? a_mappedInput : kInvalidMouseButton;
	}

	[[nodiscard]] constexpr std::uint16_t MouseButtonBit(std::uint32_t a_button) noexcept
	{
		return a_button < kMouseButtonCount ?
		           static_cast<std::uint16_t>(1u << a_button) :
		           0;
	}

	[[nodiscard]] constexpr std::uint16_t UpdateMouseButtonState(
		std::uint16_t a_state,
		std::uint32_t a_button,
		bool a_pressed) noexcept
	{
		const auto bit = MouseButtonBit(a_button);
		if (bit == 0) {
			return a_state;
		}

		return a_pressed ?
		           static_cast<std::uint16_t>(a_state | bit) :
		           static_cast<std::uint16_t>(a_state & static_cast<std::uint16_t>(~bit));
	}
}
