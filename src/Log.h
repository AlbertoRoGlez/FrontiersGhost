#pragma once

namespace fg {
	// Folder the mod DLL lives in (the mod's folder inside Mods\), with a trailing backslash.
	const std::wstring& ModDirectory();

	void LogInit();
	void Log(const char* fmt, ...);
}
