#include "Log.h"
#include <cstdarg>

namespace fg {
	static std::mutex logMutex;
	static FILE* logFile{};

	const std::wstring& ModDirectory() {
		static std::wstring dir = [] {
			HMODULE self{};
			GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&ModDirectory), &self);
			wchar_t path[MAX_PATH]{};
			GetModuleFileNameW(self, path, MAX_PATH);
			std::wstring p{ path };
			return p.substr(0, p.find_last_of(L"\\/") + 1);
		}();
		return dir;
	}

	void LogInit() {
		std::lock_guard lock{ logMutex };
		if (!logFile)
			logFile = _wfsopen((ModDirectory() + L"FrontiersGhost.log").c_str(), L"w", _SH_DENYWR);
	}

	void Log(const char* fmt, ...) {
		char line[1024];
		va_list args;
		va_start(args, fmt);
		vsnprintf(line, sizeof(line), fmt, args);
		va_end(args);

		SYSTEMTIME t;
		GetLocalTime(&t);

		std::lock_guard lock{ logMutex };
		if (!logFile) return;
		fprintf(logFile, "[%02d:%02d:%02d.%03d] %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, line);
		fflush(logFile);
	}
}
