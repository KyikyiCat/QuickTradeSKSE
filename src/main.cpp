#include "pch.h"

#include "QuickBarter.h"
#include "Settings.h"

using namespace REL::literals;

SKSEPluginInfo(
	.Version = "1.0.7.0"_v,
	.Name = "QuickTrade",
	.Author = "Akarnan",
	.StructCompatibility = SKSE::StructCompatibility::Dependent,
	.RuntimeCompatibility = { "1.6.1170.0"_v },
	.MinimumSKSEVersion = "2.2.8.0"_v)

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
	SKSE::Init(a_skse);
	QT::Settings::Load();

	auto* messaging = SKSE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener(OnSKSEMessage)) {
		logger::critical("Failed to register the SKSE message listener");
		return false;
	}

	logger::info("QuickTrade 1.0.7 loaded for Skyrim 1.6.1170");
	return true;
}
