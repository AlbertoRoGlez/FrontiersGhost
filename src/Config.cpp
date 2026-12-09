#include "Config.h"
#include "Log.h"

namespace fg {
	static std::string ReadString(const std::wstring& ini, const char* key, const std::string& fallback) {
		std::wstring wkey{ key, key + strlen(key) };
		wchar_t buf[256]{};
		GetPrivateProfileStringW(L"Main", wkey.c_str(), L"\x1", buf, 256, ini.c_str());
		if (buf[0] == L'\x1') return fallback;

		char utf8[512]{};
		WideCharToMultiByte(CP_UTF8, 0, buf, -1, utf8, sizeof(utf8), nullptr, nullptr);
		std::string s{ utf8 };
		// HMM writes strings quoted.
		if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
		return s;
	}

	static int ReadInt(const std::wstring& ini, const char* key, int fallback) {
		auto s = ReadString(ini, key, "");
		if (s.empty()) return fallback;
		return atoi(s.c_str());
	}

	static bool ReadBool(const std::wstring& ini, const char* key, bool fallback) {
		auto s = ReadString(ini, key, "");
		if (s.empty()) return fallback;
		return s == "true" || s == "True" || s == "1";
	}

	const char* ModeName(Mode mode) {
		switch (mode) {
		case Mode::Steam: return "Steam";
		case Mode::Host: return "Host";
		case Mode::Client: return "Client";
		default: return "Off";
		}
	}

	Config LoadConfig() {
		Config cfg{};
		auto ini = ModDirectory() + L"config.ini";

		if (GetFileAttributesW(ini.c_str()) == INVALID_FILE_ATTRIBUTES)
			Log("config.ini not found, using defaults (open HedgeModManager > right-click the mod > Configure)");

		auto mode = ReadString(ini, "Mode", "Steam");
		cfg.mode = mode == "Host" ? Mode::Host : mode == "Client" ? Mode::Client : mode == "Off" ? Mode::Off : Mode::Steam;
		// HMM 8 crashes when typing into "string" fields, so the host IP is entered as four numbers.
		// A hand-written HostAddress (e.g. a host name) is used only when those are left at 0.0.0.0.
		int ip[4]{ ReadInt(ini, "HostIp1", 0), ReadInt(ini, "HostIp2", 0), ReadInt(ini, "HostIp3", 0), ReadInt(ini, "HostIp4", 0) };
		if (ip[0] || ip[1] || ip[2] || ip[3])
			cfg.hostAddress = std::to_string(ip[0] & 255) + "." + std::to_string(ip[1] & 255) + "." + std::to_string(ip[2] & 255) + "." + std::to_string(ip[3] & 255);
		else
			cfg.hostAddress = ReadString(ini, "HostAddress", "");
		cfg.port = static_cast<uint16_t>(ReadInt(ini, "Port", cfg.port));
		cfg.playerName = ReadString(ini, "PlayerName", "");
		if (cfg.playerName == "Player") cfg.playerName.clear();
		cfg.sendRate = std::clamp(ReadInt(ini, "SendRate", cfg.sendRate), 5, 60);
		cfg.echoTest = ReadBool(ini, "EchoTest", cfg.echoTest);
		cfg.ghostStyle = ReadString(ini, "GhostStyle", "Sonic") == "Aura" ? GhostStyle::Aura : GhostStyle::Sonic;
		return cfg;
	}
}
