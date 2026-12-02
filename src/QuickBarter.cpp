#include "pch.h"

#include "Decision.h"
#include "InputSupport.h"
#include "QuickBarter.h"
#include "Settings.h"

#define QT_DIAGNOSTIC(...)                         \
	do {                                             \
		if (Settings::LoggingEnabled()) {              \
			logger::info(__VA_ARGS__);                   \
		}                                              \
	} while (false)

namespace QT::QuickBarter
{
	namespace
	{
		constexpr std::uint32_t kGamepadOffset = 266;
		constexpr std::uint32_t kGamepadButtonCount = 16;
		constexpr auto kFirstVRController = RE::INPUT_DEVICE::kVivePrimary;
		constexpr auto kVRControllerCount = RE::INPUT_DEVICE::kWMRSecondary - kFirstVRController + 1;

		using ProcessButton_t = void(RE::ActivateHandler*, RE::ButtonEvent*, RE::PlayerControlsData*);

		ProcessButton_t* g_originalProcessButton{ nullptr };
		bool g_hookInstalled{ false };
		bool g_inputSinkInstalled{ false };
		bool g_menuSinkInstalled{ false };
		std::atomic_uint32_t g_sprintKeyboardDik{ 0 };
		std::atomic_uint32_t g_sprintMouseButton{ InputSupport::kInvalidMouseButton };
		std::atomic_uint32_t g_sprintGamepadKey{ 0 };
		std::atomic_uint32_t g_activateKeyboardDik{ 0 };
		std::atomic_uint32_t g_activateMouseInput{ InputSupport::kInvalidMouseButton };
		std::atomic_uint32_t g_activateGamepadKey{ 0 };
		std::atomic_uint16_t g_mouseButtonState{ 0 };
		std::atomic_uint16_t g_gamepadButtonState{ 0 };
		std::array<std::atomic_uint32_t, kVRControllerCount> g_vrSprintKeys{};
		std::atomic_uint32_t g_vrSprintState{ 0 };

		[[nodiscard]] bool IsSprintHeld();
		[[nodiscard]] bool IsRawActivate(const RE::ButtonEvent* a_button);

		class InputStateSink final : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			static InputStateSink* GetSingleton()
			{
				static InputStateSink singleton;
				return std::addressof(singleton);
			}

			RE::BSEventNotifyControl ProcessEvent(
				RE::InputEvent* const* a_events,
				RE::BSTEventSource<RE::InputEvent*>*) override
			{
				if (!a_events) {
					return RE::BSEventNotifyControl::kContinue;
				}

				for (auto* event = *a_events; event; event = event->next) {
					auto* button = event->AsButtonEvent();
					if (!button) {
						continue;
					}

					if (button->GetDevice() == RE::INPUT_DEVICE::kMouse) {
						const auto bit = InputSupport::MouseButtonBit(button->GetIDCode());
						if (bit != 0) {
							if (button->IsPressed()) {
								g_mouseButtonState.fetch_or(bit, std::memory_order_relaxed);
							} else {
								g_mouseButtonState.fetch_and(
									static_cast<std::uint16_t>(~bit), std::memory_order_relaxed);
							}
						}
					} else if (button->GetDevice() == RE::INPUT_DEVICE::kGamepad) {
						const auto skseKey = SKSE::InputMap::GamepadMaskToKeycode(button->GetIDCode());
						if (skseKey >= kGamepadOffset && skseKey < kGamepadOffset + kGamepadButtonCount) {
							const auto bit = static_cast<std::uint16_t>(1u << (skseKey - kGamepadOffset));
							if (button->IsDown()) {
								g_gamepadButtonState.fetch_or(bit, std::memory_order_relaxed);
							} else if (button->IsUp()) {
								g_gamepadButtonState.fetch_and(
									static_cast<std::uint16_t>(~bit), std::memory_order_relaxed);
							}
						}
					}

					const auto device = button->GetDevice();
					if (REL::Module::IsVR() && device >= kFirstVRController && device <= RE::INPUT_DEVICE::kWMRSecondary) {
						const auto index = static_cast<std::size_t>(device - kFirstVRController);
						if (button->GetIDCode() == g_vrSprintKeys[index].load(std::memory_order_relaxed)) {
							const auto bit = 1u << index;
							if (button->IsPressed()) {
								g_vrSprintState.fetch_or(bit, std::memory_order_relaxed);
							} else {
								g_vrSprintState.fetch_and(~bit, std::memory_order_relaxed);
							}
						}
					}

					if (button->IsDown() && IsRawActivate(button)) {
						QT_DIAGNOSTIC(
							"Raw Activate input: device={} id={} sprintHeld={} userEvent='{}'",
							static_cast<std::uint32_t>(button->GetDevice()),
							button->GetIDCode(),
							IsSprintHeld(),
							button->GetUserEvent().c_str());
					}
				}

				return RE::BSEventNotifyControl::kContinue;
			}
		};

		class BindingsRefreshSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
		{
		public:
			static BindingsRefreshSink* GetSingleton()
			{
				static BindingsRefreshSink singleton;
				return std::addressof(singleton);
			}

			RE::BSEventNotifyControl ProcessEvent(
				const RE::MenuOpenCloseEvent* a_event,
				RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
			{
				if (a_event && !a_event->opening && a_event->menuName == RE::JournalMenu::MENU_NAME) {
					RefreshBindings();
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		[[nodiscard]] bool IsDikKeyDown(std::uint32_t a_dikScanCode)
		{
			if (a_dikScanCode == 0) {
				return false;
			}

			const auto baseScan = a_dikScanCode & 0x7Fu;
			const bool extended = (a_dikScanCode & 0x80u) != 0;
			UINT win32ScanCode = baseScan;
			if (extended) {
				win32ScanCode |= 0xE000u;
			}

			const auto virtualKey = ::MapVirtualKeyA(win32ScanCode, MAPVK_VSC_TO_VK_EX);
			return virtualKey != 0 && (::GetAsyncKeyState(static_cast<int>(virtualKey)) & 0x8000) != 0;
		}

		[[nodiscard]] bool IsGamepadKeyDown(std::uint32_t a_skseKey)
		{
			if (a_skseKey < kGamepadOffset || a_skseKey >= kGamepadOffset + kGamepadButtonCount) {
				return false;
			}
			const auto bit = static_cast<std::uint16_t>(1u << (a_skseKey - kGamepadOffset));
			return (g_gamepadButtonState.load(std::memory_order_relaxed) & bit) != 0;
		}

		[[nodiscard]] bool IsMouseButtonDown(std::uint32_t a_mouseButton)
		{
			const auto bit = InputSupport::MouseButtonBit(a_mouseButton);
			return bit != 0 &&
			       (g_mouseButtonState.load(std::memory_order_relaxed) & bit) != 0;
		}

		[[nodiscard]] bool IsSprintHeld()
		{
			return IsDikKeyDown(g_sprintKeyboardDik.load(std::memory_order_relaxed)) ||
			       IsMouseButtonDown(g_sprintMouseButton.load(std::memory_order_relaxed)) ||
			       IsGamepadKeyDown(g_sprintGamepadKey.load(std::memory_order_relaxed)) ||
			       g_vrSprintState.load(std::memory_order_relaxed) != 0;
		}

		[[nodiscard]] bool IsRawActivate(const RE::ButtonEvent* a_button)
		{
			if (!a_button) {
				return false;
			}

			if (a_button->GetDevice() == RE::INPUT_DEVICE::kKeyboard &&
			    g_activateKeyboardDik.load(std::memory_order_relaxed) != 0 &&
			    a_button->GetIDCode() == g_activateKeyboardDik.load(std::memory_order_relaxed)) {
				return true;
			}
			if (a_button->GetDevice() == RE::INPUT_DEVICE::kMouse &&
			    g_activateMouseInput.load(std::memory_order_relaxed) != InputSupport::kInvalidMouseButton &&
			    a_button->GetIDCode() == g_activateMouseInput.load(std::memory_order_relaxed)) {
				return true;
			}
			if (a_button->GetDevice() == RE::INPUT_DEVICE::kGamepad) {
				const auto key = SKSE::InputMap::GamepadMaskToKeycode(a_button->GetIDCode());
				if (g_activateGamepadKey.load(std::memory_order_relaxed) != 0 &&
				    key == g_activateGamepadKey.load(std::memory_order_relaxed)) {
					return true;
				}
			}

			auto* userEvents = RE::UserEvents::GetSingleton();
			return userEvents && a_button->GetUserEvent() == userEvents->activate;
		}

		[[nodiscard]] RE::NiPointer<RE::Actor> GetCrosshairActor()
		{
			auto* crosshair = RE::CrosshairPickData::GetSingleton();
			if (!crosshair) {
				QT_DIAGNOSTIC("Crosshair resolution: data=unavailable");
				return {};
			}

			const auto activeTarget = crosshair->GetActiveTarget();
			if (!activeTarget) {
				QT_DIAGNOSTIC("Crosshair resolution: activeTarget=none");
				return {};
			}
			QT_DIAGNOSTIC(
				"Crosshair resolution: activeHandle={:08X}", activeTarget.native_handle());

			RE::NiPointer<RE::TESObjectREFR> reference;
			RE::LookupReferenceByHandle(activeTarget.native_handle(), reference);
			if (!reference) {
				QT_DIAGNOSTIC("Crosshair resolution: activeHandle lookup failed");
				return {};
			}
			if (reference->GetFormType() != RE::FormType::ActorCharacter) {
				QT_DIAGNOSTIC(
					"Crosshair resolution: formID={:08X} formType={} is not an Actor",
					reference->GetFormID(),
					static_cast<std::uint32_t>(reference->GetFormType()));
				return {};
			}

			RE::NiPointer<RE::Actor> actor{ static_cast<RE::Actor*>(reference.get()) };
			const bool deleted = actor->IsDeleted();
			const bool referenceDisabled = actor->IsDisabled();
			const bool formDisabled = static_cast<const RE::TESForm*>(actor.get())->IsDisabled();
			const bool loaded3D = actor->Is3DLoaded();
			const bool dead = actor->IsDead();
			QT_DIAGNOSTIC(
				"Actor validity: formID={:08X} name='{}' formType={} formFlags=0x{:08X} "
				"deleted={} referenceDisabled={} formDisabled={} loaded3D={} dead={}",
				actor->GetFormID(),
				actor->GetName(),
				static_cast<std::uint32_t>(actor->GetFormType()),
				actor->GetFormFlags(),
				deleted,
				referenceDisabled,
				formDisabled,
				loaded3D,
				dead);
			if (deleted || referenceDisabled || !loaded3D || dead) {
				return {};
			}
			return actor;
		}

		struct VendorEvaluation
		{
			RE::TESFaction* faction{ nullptr };
			bool offersServices{ false };
			bool invertsBuySellList{ false };
			bool serviceCommandAvailable{ false };
			bool serviceCommandExecuted{ false };
			double serviceCommandResult{ 0.0 };

			[[nodiscard]] bool CanOfferBarter() const noexcept
			{
				return faction &&
				       offersServices &&
				       serviceCommandAvailable &&
				       serviceCommandExecuted &&
				       serviceCommandResult != 0.0;
			}
		};

		void EvaluateCurrentServiceState(RE::Actor* a_actor, VendorEvaluation& a_evaluation)
		{
			static auto* command = RE::SCRIPT_FUNCTION::LocateScriptCommand("GetOffersServicesNow");
			a_evaluation.serviceCommandAvailable = command && command->conditionFunction;
			if (!a_actor || !a_evaluation.serviceCommandAvailable) {
				return;
			}

			a_evaluation.serviceCommandExecuted = command->conditionFunction(
				a_actor,
				nullptr,
				nullptr,
				a_evaluation.serviceCommandResult);
		}

		[[nodiscard]] VendorEvaluation EvaluateVendor(RE::Actor* a_actor)
		{
			if (!a_actor) {
				return {};
			}

			// CommonLib 6.1.0 calculates and caches the current vendor faction on the
			// first call but returns the pre-calculation local value. Read it again so
			// the first shortcut press works for actors whose cache was initially empty.
			auto* vendorFaction = a_actor->GetVendorFaction();
			if (!vendorFaction) {
				vendorFaction = a_actor->GetVendorFaction();
			}

			if (!vendorFaction) {
				return {};
			}

			VendorEvaluation evaluation{
				.faction = vendorFaction,
				.offersServices = vendorFaction->OffersServices(),
				.invertsBuySellList = vendorFaction->vendorData.vendorValues.notBuySell
			};
			EvaluateCurrentServiceState(a_actor, evaluation);
			return evaluation;
		}

		[[nodiscard]] std::string_view GetUnsafeStateReason(
			RE::Actor* a_actor,
			RE::PlayerCharacter* a_player)
		{
			if (!a_actor) {
				return "actor_unavailable";
			}
			if (!a_player) {
				return "player_unavailable";
			}
			if (a_actor->IsDeleted()) {
				return "actor_deleted";
			}
			if (a_actor->IsDisabled()) {
				return "actor_disabled";
			}
			if (!a_actor->Is3DLoaded()) {
				return "actor_3d_unloaded";
			}
			if (a_actor->IsDead()) {
				return "actor_dead";
			}
			if (a_actor->IsActivationBlocked()) {
				return "activation_blocked";
			}
			if (a_actor->IsInCombat()) {
				return "actor_in_combat";
			}
			if (a_actor->IsHostileToActor(a_player)) {
				return "actor_hostile";
			}
			if (auto* state = a_actor->AsActorState(); state && state->IsBleedingOut()) {
				return "actor_bleeding_out";
			}
			if (auto* state = a_actor->AsActorState(); state && state->IsUnconscious()) {
				return "actor_unconscious";
			}
			if (auto* state = a_actor->AsActorState();
			    state && state->GetKnockState() != RE::KNOCK_STATE_ENUM::kNormal) {
				return "actor_knocked_down";
			}
			if (auto* state = a_actor->AsActorState(); state && state->actorState2.talkingToPlayer != 0) {
				return "actor_talking_to_player";
			}
			if (a_actor->GetCurrentScene()) {
				return "actor_in_scene";
			}

			auto* ui = RE::UI::GetSingleton();
			if (!ui) {
				return "ui_unavailable";
			}
			if (ui->GameIsPaused()) {
				return "game_paused";
			}
			if (ui->IsItemMenuOpen()) {
				return "item_menu_open";
			}
			if (ui->IsModalMenuOpen()) {
				return "modal_menu_open";
			}
			if (ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) {
				return "dialogue_menu_open";
			}
			if (ui->IsMenuOpen(RE::ContainerMenu::MENU_NAME)) {
				return "container_menu_open";
			}
			if (ui->IsMenuOpen(RE::BarterMenu::MENU_NAME)) {
				return "barter_menu_open";
			}
			return {};
		}

		[[nodiscard]] bool TryOpenBarter(RE::ButtonEvent* a_event)
		{
			if (!a_event || !a_event->IsDown()) {
				return false;
			}

			const bool sprintHeld = IsSprintHeld();
			QT_DIAGNOSTIC(
				"Activate hook reached: device={} id={} sprintHeld={}",
				static_cast<std::uint32_t>(a_event->GetDevice()),
				a_event->GetIDCode(),
				sprintHeld);
			if (!sprintHeld) {
				QT_DIAGNOSTIC("Forwarded Activate: reason=modifier_not_held");
				return false;
			}

			auto target = GetCrosshairActor();
			if (!target) {
				QT_DIAGNOSTIC("Forwarded Sprint+Activate: reason=no_valid_crosshair_actor");
				return false;
			}
			QT_DIAGNOSTIC(
				"Crosshair actor: formID={:08X} name='{}' teammate={}",
				target->GetFormID(),
				target->GetName(),
				target->IsPlayerTeammate());

			// Current followers are deliberately outside this plugin's scope. Forward
			// them to FEC when present, or to vanilla activation otherwise.
			if (target->IsPlayerTeammate()) {
				QT_DIAGNOSTIC("Forwarded Sprint+Activate: reason=player_teammate");
				return false;
			}

			auto* player = RE::PlayerCharacter::GetSingleton();
			const auto unsafeReason = GetUnsafeStateReason(target.get(), player);
			if (!unsafeReason.empty()) {
				QT_DIAGNOSTIC("Forwarded Sprint+Activate: reason={}", unsafeReason);
				return false;
			}

			const auto vendor = EvaluateVendor(target.get());
			if (vendor.faction) {
				QT_DIAGNOSTIC(
					"Vendor evaluation: faction={:08X} name='{}' hasBuySellList={} "
					"invertsBuySellList={} offersServicesNowCommandAvailable={} "
					"offersServicesNowCommandExecuted={} offersServicesNowResult={} canOfferBarter={}",
					vendor.faction->GetFormID(),
					vendor.faction->GetName(),
					vendor.offersServices,
					vendor.invertsBuySellList,
					vendor.serviceCommandAvailable,
					vendor.serviceCommandExecuted,
					vendor.serviceCommandResult,
					vendor.CanOfferBarter());
			} else {
				QT_DIAGNOSTIC("Vendor evaluation: faction=none canOfferBarter=false");
			}

			const DecisionInput input{
				.activationDown = true,
				.modifierHeld = true,
				.validActor = true,
				.playerTeammate = false,
				.unsafeState = false,
				.hasVendorFaction = vendor.faction != nullptr,
				.hasVendorBuySellList = vendor.offersServices,
				.offersServicesNow = vendor.serviceCommandAvailable &&
				                     vendor.serviceCommandExecuted &&
				                     vendor.serviceCommandResult != 0.0
			};

			if (Decide(input) != Action::kOpenBarter) {
				QT_DIAGNOSTIC("Forwarded Sprint+Activate: reason=merchant_services_unavailable");
				return false;
			}

			// The same engine helper is 50011 in the SE and VR databases and 50955 in AE.
			static REL::Relocation<void (*)(RE::Actor*)> openBarterMenu{ RELOCATION_ID(50011, 50955) };
			openBarterMenu(target.get());
			QT_DIAGNOSTIC(
				"Opened BarterMenu: formID={:08X} name='{}'",
				target->GetFormID(),
				target->GetName());
			return true;
		}

		void HookedProcessButton(
			RE::ActivateHandler* a_this,
			RE::ButtonEvent* a_event,
			RE::PlayerControlsData* a_data)
		{
			if (TryOpenBarter(a_event)) {
				return;
			}

			if (g_originalProcessButton) {
				g_originalProcessButton(a_this, a_event, a_data);
			}
		}

		void InstallInputSink()
		{
			if (g_inputSinkInstalled) {
				return;
			}

			auto* inputManager = RE::BSInputDeviceManager::GetSingleton();
			if (!inputManager) {
				logger::warn("BSInputDeviceManager is unavailable; input diagnostics and gamepad Sprint detection are disabled");
				return;
			}

			inputManager->AddEventSink(InputStateSink::GetSingleton());
			g_inputSinkInstalled = true;
			logger::info("Input state and diagnostic sink installed");
		}

		void InstallMenuSink()
		{
			if (g_menuSinkInstalled) {
				return;
			}

			auto* ui = RE::UI::GetSingleton();
			if (!ui) {
				logger::warn("UI is unavailable; native control remaps will apply after the next load");
				return;
			}

			ui->AddEventSink<RE::MenuOpenCloseEvent>(BindingsRefreshSink::GetSingleton());
			g_menuSinkInstalled = true;
			logger::info("Journal Menu binding refresh sink installed");
		}

		void InstallHook()
		{
			if (g_hookInstalled) {
				return;
			}

			auto* controls = RE::PlayerControls::GetSingleton();
			auto* activateHandler = controls ? controls->GetActivateHandler() : nullptr;
			if (!activateHandler) {
				logger::error("ActivateHandler is unavailable at kInputLoaded; quick barter remains disabled");
				return;
			}

			// Match PlayerInputHandler::ProcessButton's dispatch in CommonLibSSE-NG.
			const auto slot = REL::Module::IsVR() ? 0x06u :
				REL::VersionShift(0x04, RE::PlayerInputHandler::kAE1799AddedVFuncCount, SKSE::RUNTIME_SSE_1_7_99);
			auto* vtable = *reinterpret_cast<std::uintptr_t**>(activateHandler);
			g_originalProcessButton = reinterpret_cast<ProcessButton_t*>(vtable[slot]);
			if (!g_originalProcessButton || g_originalProcessButton == &HookedProcessButton) {
				logger::error("ActivateHandler hook chain is invalid");
				g_originalProcessButton = nullptr;
				return;
			}

			DWORD oldProtection = 0;
			if (!::VirtualProtect(
					&vtable[slot], sizeof(void*), PAGE_READWRITE, &oldProtection)) {
				logger::error("VirtualProtect failed while installing the ActivateHandler hook");
				g_originalProcessButton = nullptr;
				return;
			}

			vtable[slot] = reinterpret_cast<std::uintptr_t>(&HookedProcessButton);
			DWORD restoredProtection = 0;
			if (!::VirtualProtect(
					&vtable[slot], sizeof(void*), oldProtection, &restoredProtection)) {
				logger::warn("Failed to restore ActivateHandler vtable page protection");
			}
			::FlushInstructionCache(
				::GetCurrentProcess(), &vtable[slot], sizeof(void*));

			g_hookInstalled = true;
			logger::info("ActivateHandler hook installed at vtable slot {}", slot);
		}
	}

	void RefreshBindings()
	{
		auto* controlMap = RE::ControlMap::GetSingleton();
		if (!controlMap) {
			g_sprintKeyboardDik.store(0, std::memory_order_relaxed);
			g_sprintMouseButton.store(InputSupport::kInvalidMouseButton, std::memory_order_relaxed);
			g_sprintGamepadKey.store(0, std::memory_order_relaxed);
			g_activateKeyboardDik.store(0, std::memory_order_relaxed);
			g_activateMouseInput.store(InputSupport::kInvalidMouseButton, std::memory_order_relaxed);
			g_activateGamepadKey.store(0, std::memory_order_relaxed);
			g_mouseButtonState.store(0, std::memory_order_relaxed);
			logger::warn("ControlMap is unavailable; Sprint modifier detection is disabled");
			return;
		}

		if (REL::Module::IsVR()) {
			g_vrSprintState.store(0, std::memory_order_relaxed);
			for (std::size_t index = 0; index < g_vrSprintKeys.size(); ++index) {
				const auto device = static_cast<RE::INPUT_DEVICE>(kFirstVRController + index);
				g_vrSprintKeys[index].store(controlMap->GetMappedKey("Sprint", device), std::memory_order_relaxed);
			}
		}

		const auto keyboardKey = controlMap->GetMappedKey("Sprint", RE::INPUT_DEVICE::kKeyboard);
		g_sprintKeyboardDik.store(
			keyboardKey != RE::ControlMap::kInvalid ? keyboardKey : 0,
			std::memory_order_relaxed);

		const auto mouseButton = controlMap->GetMappedKey("Sprint", RE::INPUT_DEVICE::kMouse);
		g_sprintMouseButton.store(
			InputSupport::NormalizeHeldMouseButton(mouseButton),
			std::memory_order_relaxed);

		const auto gamepadMask = controlMap->GetMappedKey("Sprint", RE::INPUT_DEVICE::kGamepad);
		std::uint32_t gamepadKey = 0;
		if (gamepadMask != RE::ControlMap::kInvalid) {
			const auto mappedKey = SKSE::InputMap::GamepadMaskToKeycode(gamepadMask);
			if (mappedKey >= kGamepadOffset && mappedKey < kGamepadOffset + kGamepadButtonCount) {
				gamepadKey = mappedKey;
			}
		}
		g_sprintGamepadKey.store(gamepadKey, std::memory_order_relaxed);

		const auto activateKeyboardKey = controlMap->GetMappedKey("Activate", RE::INPUT_DEVICE::kKeyboard);
		g_activateKeyboardDik.store(
			activateKeyboardKey != RE::ControlMap::kInvalid ? activateKeyboardKey : 0,
			std::memory_order_relaxed);

		const auto activateMouseInput = controlMap->GetMappedKey("Activate", RE::INPUT_DEVICE::kMouse);
		g_activateMouseInput.store(
			activateMouseInput != RE::ControlMap::kInvalid ?
				activateMouseInput : InputSupport::kInvalidMouseButton,
			std::memory_order_relaxed);

		const auto activateGamepadMask = controlMap->GetMappedKey("Activate", RE::INPUT_DEVICE::kGamepad);
		std::uint32_t activateGamepadKey = 0;
		if (activateGamepadMask != RE::ControlMap::kInvalid) {
			const auto mappedKey = SKSE::InputMap::GamepadMaskToKeycode(activateGamepadMask);
			if (mappedKey >= kGamepadOffset && mappedKey < kGamepadOffset + kGamepadButtonCount) {
				activateGamepadKey = mappedKey;
			}
		}
		g_activateGamepadKey.store(activateGamepadKey, std::memory_order_relaxed);

		QT_DIAGNOSTIC(
			"Bindings cached: Sprint keyboard DI={}, mouse={}, gamepad SKSE={}; "
			"Activate keyboard DI={}, mouse={}, gamepad SKSE={}",
			g_sprintKeyboardDik.load(std::memory_order_relaxed),
			static_cast<std::int32_t>(g_sprintMouseButton.load(std::memory_order_relaxed)),
			g_sprintGamepadKey.load(std::memory_order_relaxed),
			g_activateKeyboardDik.load(std::memory_order_relaxed),
			static_cast<std::int32_t>(g_activateMouseInput.load(std::memory_order_relaxed)),
			g_activateGamepadKey.load(std::memory_order_relaxed));
	}

	void Install()
	{
		RefreshBindings();
		InstallInputSink();
		InstallMenuSink();
		InstallHook();
	}
}

#undef QT_DIAGNOSTIC
