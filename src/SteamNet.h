#pragma once

namespace fg {
	// Thin wrapper over the game's own steam_api64.dll (flat API, resolved at runtime): Steam friends lookup and
	// ISteamNetworkingMessages, which relays packets through Valve's servers so nobody has to open ports.
	class SteamNet {
	public:
		bool Init();
		bool IsReady() const { return messages != nullptr; }

		void Send(uint64_t steamId, const void* data, uint32_t size);
		// Calls handler(steamId, data, size) for every packet waiting.
		template<typename F>
		void Receive(F&& handler);
		// Steam friends who are currently in the given game.
		std::vector<uint64_t> FriendsPlaying(uint32_t appId);
		std::string FriendName(uint64_t steamId);
		void AcceptSession(uint64_t steamId);

	private:
#pragma pack(push, 8)
		struct Identity {
			int32_t type;
			int32_t size;
			union {
				uint64_t steamId64;
				uint8_t raw[128];
			};
		};
		struct Message {
			void* data;
			int32_t size;
			uint32_t connection;
			Identity peer;
			// Remaining fields are not used.
		};
		struct FriendGameInfo {
			uint64_t gameId;
			uint32_t gameIp;
			uint16_t gamePort;
			uint16_t queryPort;
			uint64_t lobbyId;
		};
#pragma pack(pop)
		static_assert(sizeof(Identity) == 136);
		static_assert(offsetof(Message, peer) == 16);
		static_assert(sizeof(FriendGameInfo) == 24);

		static Identity MakeIdentity(uint64_t steamId);
		int ReceiveBatch(Message** out, int max);
		void Release(Message* message);

		void* friends{};
		void* messages{};

		int (*getFriendCount)(void*, int){};
		uint64_t (*getFriendByIndex)(void*, int, int){};
		bool (*getFriendGamePlayed)(void*, uint64_t, FriendGameInfo*){};
		const char* (*getFriendPersonaName)(void*, uint64_t){};
		int (*sendMessageToUser)(void*, const Identity&, const void*, uint32_t, int, int){};
		int (*receiveMessagesOnChannel)(void*, int, Message**, int){};
		bool (*acceptSessionWithUser)(void*, const Identity&){};
		void (*releaseMessage)(Message*){};
	};

	template<typename F>
	void SteamNet::Receive(F&& handler) {
		if (!messages) return;
		Message* batch[32];
		for (int round = 0; round < 8; round++) {
			int count = ReceiveBatch(batch, 32);
			for (int i = 0; i < count; i++) {
				handler(batch[i]->peer.steamId64, static_cast<const uint8_t*>(batch[i]->data), batch[i]->size);
				Release(batch[i]);
			}
			if (count < 32) break;
		}
	}
}
