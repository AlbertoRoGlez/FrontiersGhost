#pragma once
#include "Config.h"
#include "Net.h"
#include "SteamNet.h"
#include "GhostObject.h"

namespace fg {
	// Runs once per game frame on the game thread: sends our state, receives the others', and keeps their ghosts in sync.
	class Session : public hh::game::GameUpdateListener {
		struct Remote {
			uint8_t id{};
			std::string name;
			sockaddr_in addr{}; // Host only: where this client sends from.
			uint64_t steamId{}; // Steam mode only.
			double lastHeardMs{};
			uint32_t lastSequence{};
			bool hasSequence{};
			std::deque<proto::StatePacket> snapshots;
			double renderClock{}; // Position on the sender's clock that the ghost is currently showing.
			bool clockStarted{};
			double interpDelayMs{};
			hh::fnd::Handle<GhostObject> ghost{};
			bool sameStage{};
		};

		struct LocalBody {
			hh::game::GameObject* player{};
			hh::gfx::GOCVisualModel* model{};
			hh::gfx::GOCVisualModel* auraModel{};
			hh::anim::GOCAnimator* animator{};
		};

		Config config{};
		UdpSocket socket{};
		sockaddr_in hostAddr{};
		bool hostResolved{};
		double lastResolveAttemptMs{ -1e9 };
		std::map<uint8_t, Remote> remotes;
		uint32_t sequence{};
		double lastSendMs{ -1e9 };
		double lastFrameMs{};
		double lastStatusLogMs{};
		bool started{};

		SteamNet steam{};
		bool steamInitTried{};
		double lastFriendScanMs{ -1e9 };
		std::set<uint64_t> steamFriendsPlaying;
		std::map<uint64_t, uint8_t> steamRemoteIds;

		LocalBody lastBody{};
		std::string lastStage;

		void PumpNetwork(double nowMs);
		bool CheckHeader(const uint8_t* data, int size, const char* sender);
		void HandlePacket(const sockaddr_in& from, const uint8_t* data, int size, double nowMs);
		void HandleSteamPacket(uint64_t from, const uint8_t* data, int size, double nowMs);
		void ScanSteamFriends(double nowMs);
		void StoreSnapshot(Remote& remote, const proto::StatePacket& packet, double nowMs);
		void RemoveRemote(uint8_t id, const char* reason);
		Remote* AddRemote(uint8_t id, const char* name);

		bool CaptureLocal(hh::game::GameManager* gameManager, LocalBody& body, proto::StatePacket& packet);
		void SendState(const proto::StatePacket& packet, double nowMs);
		void UpdateGhosts(hh::game::GameManager* gameManager, const LocalBody& body, const char* localStage, double dtMs);
		bool Sample(Remote& remote, double dtMs, csl::math::Vector3& position, csl::math::Quaternion& rotation, const proto::StatePacket*& animationSource);
		void LogStatus(const char* localStage);

	public:
		static Session& Instance();
		void Start(const Config& config);

		virtual void PostGameUpdateCallback(hh::game::GameManager* gameManager, const hh::fnd::SUpdateInfo& updateInfo) override;
	};
}
