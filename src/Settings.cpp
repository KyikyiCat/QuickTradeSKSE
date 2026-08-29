#include "pch.h"

#include "Settings.h"

namespace QT::Settings
{
	namespace
	{
		std::atomic_bool g_loggingEnabled{ true };

		[[nodiscard]] std::filesystem::path GetConfigPath()
		{
			std::array<wchar_t, 32768> executablePath{};
			const auto length = ::GetModuleFileNameW(
				nullptr, executablePath.data(), static_cast<DWORD>(executablePath.size()));
			if (length == 0 || length >= executablePath.size()) {
				return std::filesystem::path{ L"Data" } / L"SKSE" / L"Plugins" / L"QuickTrade.ini";
			}

			return std::filesystem::path{ executablePath.data() }.parent_path() /
			       L"Data" / L"SKSE" / L"Plugins" / L"QuickTrade.ini";
		}

		[[nodiscard]] bool EqualsIgnoreCase(const wchar_t* a_left, const wchar_t* a_right)
		{
			return ::_wcsicmp(a_left, a_right) == 0;
		}
	}

	void Load()
	{
		const auto configPath = GetConfigPath();
		std::array<wchar_t, 16> value{};
		::GetPrivateProfileStringW(
			L"Logging",
			L"Enabled",
			L"false",
			value.data(),
			static_cast<DWORD>(value.size()),
			configPath.c_str());

		bool enabled = false;
		if (EqualsIgnoreCase(value.data(), L"true") || EqualsIgnoreCase(value.data(), L"on") ||
		    EqualsIgnoreCase(value.data(), L"yes") || EqualsIgnoreCase(value.data(), L"1")) {
			enabled = true;
		} else if (!EqualsIgnoreCase(value.data(), L"false") && !EqualsIgnoreCase(value.data(), L"off") &&
		           !EqualsIgnoreCase(value.data(), L"no") && !EqualsIgnoreCase(value.data(), L"0")) {
			logger::warn(
				"Invalid Logging.Enabled value '{}'; diagnostic logging remains disabled",
				std::filesystem::path{ value.data() }.string());
		}

		g_loggingEnabled.store(enabled, std::memory_order_relaxed);
		logger::info(
			"Diagnostic logging {} (config: {})",
			enabled ? "enabled" : "disabled",
			configPath.string());
	}

	bool LoggingEnabled() noexcept
	{
		return g_loggingEnabled.load(std::memory_order_relaxed);
	}
}
