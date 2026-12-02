#include "pch.h"

#include "QuickBarter.h"
#include "Settings.h"

#include <ranges>

using namespace REL::literals;

SKSEPluginInfo(
	.Version = "1.1.0.0"_v,
	.Name = "QuickTrade",
	.Author = "KyikyiCat",
	.StructCompatibility = SKSE::StructCompatibility::Dependent,
	.RuntimeCompatibility = {
		SKSE::RUNTIME_SSE_1_6_318, SKSE::RUNTIME_SSE_1_6_323,
		SKSE::RUNTIME_SSE_1_6_342, SKSE::RUNTIME_SSE_1_6_353, SKSE::RUNTIME_SSE_1_6_629, SKSE::RUNTIME_SSE_1_6_640,
		SKSE::RUNTIME_SSE_1_6_1130, SKSE::RUNTIME_SSE_1_6_1170, SKSE::RUNTIME_SSE_1_7_99,
		SKSE::RUNTIME_SSE_1_7_104, SKSE::RUNTIME_SSE_1_6_659_GOG, SKSE::RUNTIME_SSE_1_6_1179_GOG,
		REL::Version{} })

namespace
{
	void OnSKSEMessage(SKSE::MessagingInterface::Message* a_message)
	{
		if (!a_message) {
			return;
		}

		switch (a_message->type) {
		case SKSE::MessagingInterface::kInputLoaded:
			QT::QuickBarter::Install();
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			QT::QuickBarter::RefreshBindings();
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	if (!a_skse || a_skse->IsEditor()) {
		return false;
	}

	const auto runtime = a_skse->RuntimeVersion();
	const auto aeVersions = SKSEPlugin_Version.GetRuntimeCompatibility().GetCompatibleRuntimeVersions();
	const auto listedVersions = aeVersions | std::views::take_while([](REL::Version version) {
		return version != REL::Version{};
	});
	if (runtime != SKSE::RUNTIME_SSE_1_5_97 && runtime != SKSE::RUNTIME_VR_1_4_15 &&
	    std::ranges::none_of(listedVersions, [runtime](REL::Version version) { return version == runtime; })) {
		return false;
	}

	SKSE::Init(a_skse);
	QT::Settings::Load();

	auto* messaging = SKSE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener(OnSKSEMessage)) {
		logger::critical("Failed to register the SKSE message listener");
		return false;
	}

	logger::info("QuickTrade 1.1.0 loaded for Skyrim {}", runtime);
	return true;
}
