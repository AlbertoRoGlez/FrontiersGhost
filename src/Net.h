#pragma once

namespace fg {
	namespace proto {
		constexpr uint32_t kMagic = 0x31484746; // "FGH1"
		constexpr uint8_t kVersion = 1;
		constexpr int kNameLen = 24;
		constexpr int kStageLen = 16;
		constexpr int kMaxLayers = 4;
		constexpr int kStateNameLen = 40;
		constexpr int kMaxVars = 96;

		enum class Type : uint8_t {
			State = 1,
			Bye = 2,
		};

		enum StateFlags : uint8_t {
			HAS_PLAYER = 1 << 0,
		};

#pragma pack(push, 1)
		struct Header {
			uint32_t magic{ kMagic };
			uint8_t version{ kVersion };
			Type type{};
			// Sender's id as assigned by the host. Clients send 0xFF; the host rewrites it when relaying.
			uint8_t playerId{ 0xFF };
			uint8_t reserved{};
		};

		struct StatePacket {
			Header header{ .type = Type::State };
			uint32_t sequence;
			uint32_t timeMs;
			char name[kNameLen];
			char stage[kStageLen];
			uint8_t flags;
			uint8_t layerCount;
			uint8_t varCount;
			uint8_t reserved;
			float position[3];
			float rotation[4]; // x, y, z, w
			char layerStates[kMaxLayers][kStateNameLen];
			float vars[kMaxVars];
		};

		struct ByePacket {
			Header header{ .type = Type::Bye };
		};
#pragma pack(pop)
	}

	class UdpSocket {
		SOCKET sock{ INVALID_SOCKET };
	public:
		~UdpSocket();
		bool Open(uint16_t bindPort);
		void Close();
		bool IsOpen() const { return sock != INVALID_SOCKET; }
		void SendTo(const sockaddr_in& to, const void* data, int size);
		// Returns the number of bytes received, or 0 when nothing is waiting.
		int RecvFrom(sockaddr_in& from, void* buffer, int size);
	};

	bool NetStartup();
	bool Resolve(const std::string& host, uint16_t port, sockaddr_in& out);
	std::string AddrToString(const sockaddr_in& addr);
	uint64_t AddrKey(const sockaddr_in& addr);
}
