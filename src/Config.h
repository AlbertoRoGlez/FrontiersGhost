#pragma once

namespace fg {
	enum class Mode { Off, Steam, Host, Client };
	enum class GhostStyle { Sonic, Aura };

	struct Config {
		Mode mode{ Mode::Steam };
		std::string hostAddress{};
		uint16_t port{ 27420 };
		// Empty means "use the Steam profile name"; resolved once Steam is up (see Session).
		std::string playerName{};
		int sendRate{ 30 };
		GhostStyle ghostStyle{ GhostStyle::Sonic };
		// Shows a ghost of yourself trailing behind you, so the ghost rendering can be checked without a friend.
		bool echoTest{ false };
	};

	// Reads config.ini from the mod folder (written by HedgeModManager's "Configure" screen).
	Config LoadConfig();
	const char* ModeName(Mode mode);
}
