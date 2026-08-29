#include "Decision.h"
#include "InputSupport.h"

#include <array>
#include <iostream>
#include <string_view>

namespace
{
	struct TestCase
	{
		std::string_view name;
		QT::DecisionInput input;
		QT::Action expected;
	};
}

int main()
{
	using QT::Action;
	using QT::DecisionInput;

	constexpr DecisionInput validMerchant{
		.activationDown = true,
		.modifierHeld = true,
		.validActor = true,
		.playerTeammate = false,
		.unsafeState = false,
		.hasVendorFaction = true,
		.hasVendorBuySellList = true,
		.offersServicesNow = true
	};

	constexpr std::array cases{
		TestCase{ "valid merchant", validMerchant, Action::kOpenBarter },
		TestCase{ "release event", DecisionInput{ .modifierHeld = true, .validActor = true, .hasVendorFaction = true, .hasVendorBuySellList = true, .offersServicesNow = true }, Action::kForward },
		TestCase{ "modifier absent", DecisionInput{ .activationDown = true, .validActor = true, .hasVendorFaction = true, .hasVendorBuySellList = true, .offersServicesNow = true }, Action::kForward },
		TestCase{ "non actor", DecisionInput{ .activationDown = true, .modifierHeld = true, .hasVendorFaction = true, .hasVendorBuySellList = true, .offersServicesNow = true }, Action::kForward },
		TestCase{ "current follower", DecisionInput{ .activationDown = true, .modifierHeld = true, .validActor = true, .playerTeammate = true, .hasVendorFaction = true, .hasVendorBuySellList = true, .offersServicesNow = true }, Action::kForward },
		TestCase{ "non merchant", DecisionInput{ .activationDown = true, .modifierHeld = true, .validActor = true }, Action::kForward },
		TestCase{ "merchant without buy sell list", DecisionInput{ .activationDown = true, .modifierHeld = true, .validActor = true, .hasVendorFaction = true, .offersServicesNow = true }, Action::kForward },
		TestCase{ "merchant not offering services now", DecisionInput{ .activationDown = true, .modifierHeld = true, .validActor = true, .hasVendorFaction = true, .hasVendorBuySellList = true }, Action::kForward },
		TestCase{ "unsafe merchant", DecisionInput{ .activationDown = true, .modifierHeld = true, .validActor = true, .unsafeState = true, .hasVendorFaction = true, .hasVendorBuySellList = true, .offersServicesNow = true }, Action::kForward }
	};

	for (const auto& test : cases) {
		if (QT::Decide(test.input) != test.expected) {
			std::cerr << "FAILED: " << test.name << '\n';
			return 1;
		}
	}

	using namespace QT::InputSupport;
	static_assert(NormalizeHeldMouseButton(0) == 0);
	static_assert(NormalizeHeldMouseButton(7) == 7);
	static_assert(NormalizeHeldMouseButton(8) == kInvalidMouseButton);
	static_assert(NormalizeHeldMouseButton(9) == kInvalidMouseButton);
	static_assert(NormalizeHeldMouseButton(255) == kInvalidMouseButton);
	static_assert(UpdateMouseButtonState(0, 0, true) == 0x0001);
	static_assert(UpdateMouseButtonState(0x0001, 7, true) == 0x0081);
	static_assert(UpdateMouseButtonState(0x0081, 0, false) == 0x0080);
	static_assert(UpdateMouseButtonState(0x0080, 8, true) == 0x0080);

	std::cout << "Passed " << cases.size() << " decision cases and mouse input checks.\n";
	return 0;
}
