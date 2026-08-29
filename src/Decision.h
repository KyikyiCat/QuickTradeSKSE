#pragma once

namespace QT
{
	enum class Action
	{
		kForward,
		kOpenBarter
	};

	struct DecisionInput
	{
		bool activationDown{ false };
		bool modifierHeld{ false };
		bool validActor{ false };
		bool playerTeammate{ false };
		bool unsafeState{ false };
		bool hasVendorFaction{ false };
		bool hasVendorBuySellList{ false };
		bool offersServicesNow{ false };
	};

	[[nodiscard]] constexpr Action Decide(const DecisionInput& a_input) noexcept
	{
		if (!a_input.activationDown || !a_input.modifierHeld || !a_input.validActor) {
			return Action::kForward;
		}
		if (a_input.playerTeammate ||
		    a_input.unsafeState ||
		    !a_input.hasVendorFaction ||
		    !a_input.hasVendorBuySellList ||
		    !a_input.offersServicesNow) {
			return Action::kForward;
		}
		return Action::kOpenBarter;
	}
}
