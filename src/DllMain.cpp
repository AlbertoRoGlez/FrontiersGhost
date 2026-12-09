#include "Config.h"
#include "Log.h"
#include "Session.h"

// app::game::GameModeBoot::Initialize, runs once when the game finishes booting (same hook point as Frontiers Revisited).
HOOK(uint64_t, __fastcall, GameModeBootInit, 0x1401AADF0, app::game::GameMode* self) {
	auto result = originalGameModeBootInit(self);

	static bool registered{};
	if (!registered) {
		if (auto* gameManager = hh::game::GameManager::GetInstance()) {
			gameManager->AddGameUpdateListener(&fg::Session::Instance());
			registered = true;
			fg::Log("Hooked into the game update loop");
		}
		else {
			fg::Log("GameManager not available at boot; the mod will stay inactive");
		}
	}
	return result;
}

BOOL WINAPI DllMain(_In_ HINSTANCE hInstance, _In_ DWORD reason, _In_ LPVOID reserved) {
	switch (reason) {
	case DLL_PROCESS_ATTACH:
		fg::LogInit();
		fg::Log("%s v%s loaded", PROJECT_NAME, PROJECT_VERSION_STRING);
		fg::Session::Instance().Start(fg::LoadConfig());
		INSTALL_HOOK(GameModeBootInit);
		break;
	default:
		break;
	}
	return TRUE;
}

// HedgeModManager code-loader entry points.
EXPORT void Init() {}
EXPORT void PostInit() {}
EXPORT void OnFrame() {}
