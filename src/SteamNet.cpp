#include "SteamNet.h"
#include "Log.h"

namespace fg {
	constexpr int kIdentityTypeSteamId = 16;
	constexpr int kFriendFlagImmediate = 0x04;
	constexpr int kSendUnreliableNoNagle = 1;
	constexpr int kSendAutoRestartBrokenSession = 32;
	constexpr int kChannel = 0;

	template<typename T>
	static bool Resolve(HMODULE module, const char* name, T& out) {
		out = reinterpret_cast<T>(GetProcAddress(module, name));
		if (!out) Log("steam_api64.dll is missing %s", name);
		return out != nullptr;
	}

	bool SteamNet::Init() {
		HMODULE steamApi = GetModuleHandleW(L"steam_api64.dll");
		if (!steamApi) {
			Log("steam_api64.dll is not loaded; Steam mode unavailable");
			return false;
		}

		void* (*getFriends)() {};
		void* (*getMessages)() {};
		void* (*getUtils)() {};
		void (*initRelay)(void*) {};
		bool ok = Resolve(steamApi, "SteamAPI_SteamFriends_v017", getFriends)
			& Resolve(steamApi, "SteamAPI_SteamNetworkingMessages_SteamAPI_v002", getMessages)
			& Resolve(steamApi, "SteamAPI_SteamNetworkingUtils_SteamAPI_v004", getUtils)
			& Resolve(steamApi, "SteamAPI_ISteamNetworkingUtils_InitRelayNetworkAccess", initRelay)
			& Resolve(steamApi, "SteamAPI_ISteamFriends_GetFriendCount", getFriendCount)
			& Resolve(steamApi, "SteamAPI_ISteamFriends_GetFriendByIndex", getFriendByIndex)
			& Resolve(steamApi, "SteamAPI_ISteamFriends_GetFriendGamePlayed", getFriendGamePlayed)
			& Resolve(steamApi, "SteamAPI_ISteamFriends_GetFriendPersonaName", getFriendPersonaName)
			& Resolve(steamApi, "SteamAPI_ISteamNetworkingMessages_SendMessageToUser", sendMessageToUser)
			& Resolve(steamApi, "SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel", receiveMessagesOnChannel)
			& Resolve(steamApi, "SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser", acceptSessionWithUser)
			& Resolve(steamApi, "SteamAPI_SteamNetworkingMessage_t_Release", releaseMessage);
		if (!ok) return false;

		friends = getFriends();
		void* utils = getUtils();
		void* msgs = getMessages();
		if (!friends || !msgs) {
			Log("Steam interfaces unavailable (is Steam running and logged in?)");
			friends = nullptr;
			return false;
		}
		// Warm up Valve's relay network now so the first connection doesn't stall.
		if (utils) initRelay(utils);
		messages = msgs;
		return true;
	}

	SteamNet::Identity SteamNet::MakeIdentity(uint64_t steamId) {
		Identity identity{};
		identity.type = kIdentityTypeSteamId;
		identity.size = sizeof(uint64_t);
		identity.steamId64 = steamId;
		return identity;
	}

	void SteamNet::Send(uint64_t steamId, const void* data, uint32_t size) {
		if (!messages) return;
		auto identity = MakeIdentity(steamId);
		sendMessageToUser(messages, identity, data, size, kSendUnreliableNoNagle | kSendAutoRestartBrokenSession, kChannel);
	}

	int SteamNet::ReceiveBatch(Message** out, int max) {
		return receiveMessagesOnChannel(messages, kChannel, out, max);
	}

	void SteamNet::Release(Message* message) {
		releaseMessage(message);
	}

	void SteamNet::AcceptSession(uint64_t steamId) {
		if (!messages) return;
		auto identity = MakeIdentity(steamId);
		acceptSessionWithUser(messages, identity);
	}

	std::vector<uint64_t> SteamNet::FriendsPlaying(uint32_t appId) {
		std::vector<uint64_t> result;
		if (!friends) return result;
		int count = getFriendCount(friends, kFriendFlagImmediate);
		for (int i = 0; i < count; i++) {
			uint64_t id = getFriendByIndex(friends, i, kFriendFlagImmediate);
			FriendGameInfo info{};
			if (getFriendGamePlayed(friends, id, &info) && (info.gameId & 0xFFFFFF) == appId)
				result.push_back(id);
		}
		return result;
	}

	std::string SteamNet::FriendName(uint64_t steamId) {
		const char* name = friends ? getFriendPersonaName(friends, steamId) : nullptr;
		return name ? name : "?";
	}
}
