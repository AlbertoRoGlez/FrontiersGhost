#include "Session.h"
#include "Log.h"

using namespace hh::anim;
using namespace hh::fnd;
using namespace hh::game;
using namespace hh::gfx;

namespace fg {
	constexpr uint8_t kHostId = 0;
	constexpr uint8_t kMaxClientId = 7;
	constexpr uint8_t kEchoId = 250;
	constexpr double kInterpDelayMs = 100.0;
	constexpr double kEchoDelayMs = 1000.0;
	constexpr double kTimeoutMs = 6000.0;
	constexpr double kIdleSendIntervalMs = 500.0;
	constexpr double kStatusLogIntervalMs = 30000.0;

	static double NowMs() {
		static LARGE_INTEGER freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
		static LARGE_INTEGER start = [] { LARGE_INTEGER s; QueryPerformanceCounter(&s); return s; }();
		LARGE_INTEGER now;
		QueryPerformanceCounter(&now);
		return static_cast<double>(now.QuadPart - start.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
	}

	template<size_t N>
	static void CopyName(char (&dst)[N], const char* src) {
		strncpy_s(dst, src ? src : "", _TRUNCATE);
	}

	static std::string GetDefaultPlayerName() {
		if (auto* steamApi = GetModuleHandleW(L"steam_api64.dll")) {
			auto getFriends = reinterpret_cast<void* (*)()>(GetProcAddress(steamApi, "SteamAPI_SteamFriends_v017"));
			auto getPersonaName = reinterpret_cast<const char* (*)(void*)>(GetProcAddress(steamApi, "SteamAPI_ISteamFriends_GetPersonaName"));
			if (getFriends && getPersonaName)
				if (auto* friends = getFriends())
					if (const char* name = getPersonaName(friends); name && name[0])
						return name;
		}

		char user[64]{};
		DWORD size = sizeof(user);
		if (GetUserNameA(user, &size) && user[0]) return user;
		return "Player";
	}

	Session& Session::Instance() {
		static Session session;
		return session;
	}

	void Session::Start(const Config& cfg) {
		config = cfg;
		Log("Mode: %s, port %u, host address '%s', send rate %d/s, ghost look %s, echo test %s",
			ModeName(config.mode), config.port, config.hostAddress.c_str(), config.sendRate,
			config.ghostStyle == GhostStyle::Aura ? "aura" : "Sonic", config.echoTest ? "on" : "off");
		started = true;
	}

	void Session::PostGameUpdateCallback(GameManager* gameManager, const SUpdateInfo& updateInfo) {
		if (!started) return;

		double nowMs = NowMs();
		double dtMs = lastFrameMs > 0 ? std::min(nowMs - lastFrameMs, 250.0) : 0.0;
		lastFrameMs = nowMs;

		if ((config.mode == Mode::Host || config.mode == Mode::Client) && !socket.IsOpen() && NetStartup()) {
			bool ok = socket.Open(config.mode == Mode::Host ? config.port : 0);
			if (ok) Log(config.mode == Mode::Host ? "Hosting on UDP port %u" : "Client socket open, will connect to port %u", config.port);
			else config.mode = Mode::Off;
		}

		// Steam is initialized by the time the game loop runs, unlike when the DLL is loaded.
		if (config.playerName.empty()) {
			config.playerName = GetDefaultPlayerName();
			Log("Your name: '%s'", config.playerName.c_str());
		}

		if (config.mode == Mode::Steam && !steamInitTried) {
			steamInitTried = true;
			if (steam.Init()) Log("Steam networking ready; looking for Steam friends playing Sonic Frontiers");
			else config.mode = Mode::Off;
		}

		if (config.mode == Mode::Client && config.hostAddress.empty()) {
			Log("Client mode but no host IP set: open HedgeModManager > Configure and enter the host's IP");
			config.mode = Mode::Off;
		}

		if (config.mode == Mode::Client && !hostResolved && nowMs - lastResolveAttemptMs > 5000.0) {
			lastResolveAttemptMs = nowMs;
			hostResolved = Resolve(config.hostAddress, config.port, hostAddr);
			if (hostResolved) Log("Sending to host at %s", AddrToString(hostAddr).c_str());
		}

		PumpNetwork(nowMs);

		LocalBody body{};
		proto::StatePacket packet{};
		bool hasPlayer = CaptureLocal(gameManager, body, packet);

		double interval = hasPlayer ? 1000.0 / config.sendRate : kIdleSendIntervalMs;
		if (nowMs - lastSendMs >= interval) {
			lastSendMs = nowMs;
			packet.sequence = ++sequence;
			packet.timeMs = static_cast<uint32_t>(nowMs);
			SendState(packet, nowMs);

			if (config.echoTest && hasPlayer) {
				auto* echo = remotes.contains(kEchoId) ? &remotes[kEchoId] : AddRemote(kEchoId, "Echo");
				echo->interpDelayMs = kEchoDelayMs;
				proto::StatePacket echoPacket = packet;
				echoPacket.position[0] += 2.0f;
				StoreSnapshot(*echo, echoPacket, nowMs);
			}
		}

		for (auto it = remotes.begin(); it != remotes.end();) {
			auto& [id, remote] = *it++;
			if (nowMs - remote.lastHeardMs > kTimeoutMs)
				RemoveRemote(id, "timed out");
		}

		UpdateGhosts(gameManager, body, packet.stage[0] ? packet.stage : nullptr, dtMs);

		if (nowMs - lastStatusLogMs > kStatusLogIntervalMs) {
			lastStatusLogMs = nowMs;
			LogStatus(packet.stage);
		}
	}

	// ---- Networking ----

	void Session::PumpNetwork(double nowMs) {
		if (config.mode == Mode::Steam) {
			ScanSteamFriends(nowMs);
			steam.Receive([&](uint64_t from, const uint8_t* data, int size) { HandleSteamPacket(from, data, size, nowMs); });
			return;
		}

		alignas(8) uint8_t buffer[2048];
		sockaddr_in from{};
		for (int i = 0; i < 256; i++) {
			int n = socket.RecvFrom(from, buffer, sizeof(buffer));
			if (n <= 0) break;
			HandlePacket(from, buffer, n, nowMs);
		}
	}

	bool Session::CheckHeader(const uint8_t* data, int size, const char* sender) {
		if (size < static_cast<int>(sizeof(proto::Header))) return false;
		auto& header = *reinterpret_cast<const proto::Header*>(data);
		if (header.magic != proto::kMagic) return false;
		if (header.version != proto::kVersion) {
			static bool warned{};
			if (!warned) Log("Ignoring packets from %s: they run a different mod version (protocol %u, ours %u)", sender, header.version, proto::kVersion);
			warned = true;
			return false;
		}
		return true;
	}

	void Session::ScanSteamFriends(double nowMs) {
		constexpr uint32_t kSonicFrontiersAppId = 1237320;
		if (nowMs - lastFriendScanMs < 5000.0) return;
		lastFriendScanMs = nowMs;

		auto playing = steam.FriendsPlaying(kSonicFrontiersAppId);
		std::set<uint64_t> current{ playing.begin(), playing.end() };
		for (uint64_t id : current) {
			if (steamFriendsPlaying.contains(id)) continue;
			Log("Steam friend '%s' is playing Sonic Frontiers", steam.FriendName(id).c_str());
			steam.AcceptSession(id);
		}
		for (uint64_t id : steamFriendsPlaying)
			if (!current.contains(id))
				Log("Steam friend '%s' stopped playing Sonic Frontiers", steam.FriendName(id).c_str());
		steamFriendsPlaying = std::move(current);
	}

	void Session::HandleSteamPacket(uint64_t from, const uint8_t* data, int size, double nowMs) {
		std::string sender = "Steam user " + std::to_string(from);
		if (!CheckHeader(data, size, sender.c_str())) return;
		auto& header = *reinterpret_cast<const proto::Header*>(data);

		auto known = steamRemoteIds.find(from);
		if (header.type == proto::Type::Bye) {
			if (known != steamRemoteIds.end()) RemoveRemote(known->second, "left");
			return;
		}
		if (header.type != proto::Type::State || size != sizeof(proto::StatePacket)) return;

		proto::StatePacket packet;
		memcpy(&packet, data, sizeof(packet));
		packet.name[proto::kNameLen - 1] = 0;

		Remote* remote{};
		if (known != steamRemoteIds.end()) {
			remote = &remotes[known->second];
		}
		else {
			uint8_t freeId = 0;
			for (int id = 1; id < kEchoId && !freeId; id++)
				if (!remotes.contains(static_cast<uint8_t>(id))) freeId = static_cast<uint8_t>(id);
			if (!freeId) return;
			remote = AddRemote(freeId, packet.name);
			remote->steamId = from;
			steamRemoteIds[from] = freeId;
			// Replying makes Steam accept their session even if they aren't on our friends list.
			Log("Connected to '%s' through Steam", packet.name);
		}

		packet.header.playerId = remote->id;
		StoreSnapshot(*remote, packet, nowMs);
	}

	void Session::HandlePacket(const sockaddr_in& from, const uint8_t* data, int size, double nowMs) {
		if (!CheckHeader(data, size, AddrToString(from).c_str())) return;
		auto& header = *reinterpret_cast<const proto::Header*>(data);
		bool isState = header.type == proto::Type::State && size == sizeof(proto::StatePacket);

		if (config.mode == Mode::Host) {
			Remote* remote{};
			for (auto& [id, r] : remotes)
				if (id != kEchoId && AddrKey(r.addr) == AddrKey(from)) remote = &r;

			if (header.type == proto::Type::Bye) {
				if (remote) RemoveRemote(remote->id, "left");
				return;
			}
			if (!isState) return;

			proto::StatePacket packet;
			memcpy(&packet, data, sizeof(packet));
			packet.name[proto::kNameLen - 1] = 0;

			if (!remote) {
				uint8_t freeId = 0;
				for (uint8_t id = 1; id <= kMaxClientId && !freeId; id++)
					if (!remotes.contains(id)) freeId = id;
				if (!freeId) {
					static bool warned{};
					if (!warned) Log("Rejecting %s: the session is full", AddrToString(from).c_str());
					warned = true;
					return;
				}
				remote = AddRemote(freeId, packet.name);
				remote->addr = from;
				Log("'%s' joined from %s (player %u)", packet.name, AddrToString(from).c_str(), freeId);
			}

			packet.header.playerId = remote->id;
			StoreSnapshot(*remote, packet, nowMs);

			// Relay to every other client so clients see each other, not just the host.
			for (auto& [id, other] : remotes)
				if (id != remote->id && id != kEchoId)
					socket.SendTo(other.addr, &packet, sizeof(packet));
		}
		else if (config.mode == Mode::Client) {
			if (!hostResolved || AddrKey(from) != AddrKey(hostAddr)) return;

			uint8_t id = header.playerId;
			if (id > kMaxClientId) return;

			if (header.type == proto::Type::Bye) {
				if (remotes.contains(id)) RemoveRemote(id, "left");
				return;
			}
			if (!isState) return;

			proto::StatePacket packet;
			memcpy(&packet, data, sizeof(packet));
			packet.name[proto::kNameLen - 1] = 0;

			auto it = remotes.find(id);
			Remote* remote = it != remotes.end() ? &it->second : nullptr;
			if (!remote) {
				remote = AddRemote(id, packet.name);
				Log(id == kHostId ? "Connected to host '%s'" : "'%s' is in the session", packet.name);
			}
			StoreSnapshot(*remote, packet, nowMs);
		}
	}

	Session::Remote* Session::AddRemote(uint8_t id, const char* name) {
		auto& remote = remotes[id];
		remote.id = id;
		remote.name = name;
		remote.interpDelayMs = kInterpDelayMs;
		return &remote;
	}

	void Session::RemoveRemote(uint8_t id, const char* reason) {
		auto it = remotes.find(id);
		if (it == remotes.end()) return;
		Log("'%s' %s", it->second.name.c_str(), reason);
		if (auto* ghost = *it->second.ghost)
			ghost->Kill();
		if (it->second.steamId) steamRemoteIds.erase(it->second.steamId);
		remotes.erase(it);
	}

	void Session::StoreSnapshot(Remote& remote, const proto::StatePacket& packet, double nowMs) {
		remote.lastHeardMs = nowMs;
		if (remote.name != packet.name) remote.name = packet.name;

		// Drop duplicates and packets that arrive out of order.
		if (remote.hasSequence && static_cast<int32_t>(packet.sequence - remote.lastSequence) <= 0) return;
		remote.lastSequence = packet.sequence;
		remote.hasSequence = true;

		remote.snapshots.push_back(packet);
		while (remote.snapshots.size() > 64) remote.snapshots.pop_front();
	}

	void Session::SendState(const proto::StatePacket& packet, double nowMs) {
		if (config.mode == Mode::Steam) {
			// Everyone talks to everyone directly: friends who are in the game, plus anyone who reached us first.
			std::set<uint64_t> targets = steamFriendsPlaying;
			for (auto& [steamId, id] : steamRemoteIds) targets.insert(steamId);
			for (uint64_t steamId : targets)
				steam.Send(steamId, &packet, sizeof(packet));
		}
		else if (config.mode == Mode::Host) {
			proto::StatePacket out = packet;
			out.header.playerId = kHostId;
			for (auto& [id, remote] : remotes)
				if (id != kEchoId)
					socket.SendTo(remote.addr, &out, sizeof(out));
		}
		else if (config.mode == Mode::Client && hostResolved) {
			socket.SendTo(hostAddr, &packet, sizeof(packet));
		}
	}

	// ---- Local player ----

	bool Session::CaptureLocal(GameManager* gameManager, LocalBody& body, proto::StatePacket& packet) {
		CopyName(packet.name, config.playerName.c_str());

		auto* levelInfo = gameManager->GetService<app::level::LevelInfo>();
		if (!levelInfo) return false;

		CopyName(packet.stage, levelInfo->GetStageName());

		auto* messenger = *levelInfo->GetPlayerObject(0);
		if (!messenger) return false;
		body.player = static_cast<GameObject*>(messenger);

		// The player object carries several models (body, boost aura, ...) and animators. The body model is named
		// like the animator ("chr_sonic"); the aura ("chr_sonic_aura") shares its skeleton.
		for (auto* component : body.player->components) {
			if (component && component->pStaticClass == GOCAnimator::GetClass()) {
				auto* animator = static_cast<GOCAnimator*>(component);
				if (animator->asmResourceManager && animator->asmResourceManager->animatorResource) {
					body.animator = animator;
					break;
				}
			}
		}
		const char* animatorName = body.animator ? body.animator->asmResourceManager->animatorResource->name.c_str() : "";
		auto* animatorSkeleton = body.animator ? static_cast<ResSkeleton*>(body.animator->asmResourceManager->skeletonResource) : nullptr;

		// The body model doesn't necessarily hold its own skeleton reference (it can share the animator's pose),
		// so only the model resource is required here; the ghost falls back to the animator's skeleton.
		// Costumes swap the body for another model (e.g. DLC "dlcmhr_sonic_hunter") and drop chr_sonic and its aura, so
		// fall back to models named after the animator, then any other body. The spin ball ("chr_sonicspin") and the
		// Super Sonic models are never a usable body.
		GOCVisualModel* prefixed{};
		GOCVisualModel* sameSkeleton{};
		GOCVisualModel* anyModel{};
		size_t animatorNameLen = strlen(animatorName);
		for (auto* component : body.player->components) {
			if (!component || component->pStaticClass != GOCVisualModel::GetClass()) continue;
			auto* model = static_cast<GOCVisualModel*>(component);
			if (!model->model) continue;

			const char* modelName = model->model->name.c_str();
			bool isAura = strstr(modelName, "aura") != nullptr;
			bool isBody = !isAura && !strstr(modelName, "spin") && !strstr(modelName, "super");
			if (!strcmp(modelName, animatorName) && !body.model) body.model = model;
			if (isAura && !strstr(modelName, "super") && !body.auraModel) body.auraModel = model;
			if (isBody && !prefixed && animatorNameLen && !strncmp(modelName, animatorName, animatorNameLen)) prefixed = model;
			if (isBody && !sameSkeleton && model->skeleton && static_cast<ResSkeleton*>(model->skeleton) == animatorSkeleton) sameSkeleton = model;
			if (isBody && !anyModel) anyModel = model;
		}
		if (!body.model) body.model = prefixed ? prefixed : sameSkeleton ? sameSkeleton : anyModel ? anyModel : body.auraModel;

		if (body.player != lastBody.player || body.model != lastBody.model || body.auraModel != lastBody.auraModel || body.animator != lastBody.animator) {
			for (auto* component : body.player->components) {
				if (!component || component->pStaticClass != GOCVisualModel::GetClass()) continue;
				auto* model = static_cast<GOCVisualModel*>(component);
				Log("  model component: '%s', skeleton %s, master pose %s, frame %s",
					model->model ? model->model->name.c_str() : "(no model)",
					model->skeleton ? static_cast<ResSkeleton*>(model->skeleton)->name.c_str() : "(none)",
					model->masterPoseComponent ? "yes" : "no",
					model->frame2 ? "yes" : "no");
			}
			Log("Local player: object %p, %u components, body model '%s', aura model '%s', animator '%s'",
				body.player, static_cast<unsigned>(body.player->components.size()),
				body.model ? body.model->model->name.c_str() : "(none)",
				body.auraModel ? body.auraModel->model->name.c_str() : "(none)",
				body.animator ? animatorName : "(none)");
			lastBody = body;
		}

		if (!body.model) return false;

		const auto& transform = body.model->frame2 ? body.model->frame2->fullTransform : body.player->GetComponent<GOCTransform>()->GetFrame().fullTransform;
		packet.position[0] = transform.position.x();
		packet.position[1] = transform.position.y();
		packet.position[2] = transform.position.z();
		packet.rotation[0] = transform.rotation.x();
		packet.rotation[1] = transform.rotation.y();
		packet.rotation[2] = transform.rotation.z();
		packet.rotation[3] = transform.rotation.w();
		packet.flags |= proto::HAS_PLAYER;

		if (auto* animator = body.animator) {
			auto* res = static_cast<ResAnimator*>(animator->asmResourceManager->animatorResource);
			if (res && res->binaryData) {
				auto* data = res->binaryData;
				packet.layerCount = static_cast<uint8_t>(std::clamp(data->layerCount, 0, proto::kMaxLayers));
				for (int layer = 0; layer < packet.layerCount; layer++)
					if (auto* state = animator->GetCurrentState(layer); state && state->name)
						CopyName(packet.layerStates[layer], state->name);

				packet.varCount = static_cast<uint8_t>(std::clamp(data->variableCount, 0, proto::kMaxVars));
				for (int i = 0; i < packet.varCount; i++)
					animator->GetFloat(data->variables[i], &packet.vars[i]);
			}
		}
		return true;
	}

	// ---- Ghosts ----

	bool Session::Sample(Remote& remote, double dtMs, csl::math::Vector3& position, csl::math::Quaternion& rotation, const proto::StatePacket*& animationSource) {
		auto& snaps = remote.snapshots;
		if (snaps.empty()) return false;

		// Play the remote's movement back slightly in the past so there is always a newer snapshot to blend towards.
		double target = static_cast<double>(snaps.back().timeMs) - remote.interpDelayMs;
		if (!remote.clockStarted || std::abs(remote.renderClock - target) > 500.0) {
			remote.renderClock = target;
			remote.clockStarted = true;
		}
		else {
			remote.renderClock += dtMs;
			remote.renderClock += (target - remote.renderClock) * 0.05;
		}

		const proto::StatePacket* a = &snaps.front();
		const proto::StatePacket* b{};
		for (auto& snap : snaps) {
			if (snap.timeMs <= remote.renderClock) a = &snap;
			else { b = &snap; break; }
		}

		float t = 0.0f;
		if (b && a != b && a->timeMs <= remote.renderClock)
			t = static_cast<float>((remote.renderClock - a->timeMs) / static_cast<double>(b->timeMs - a->timeMs));
		else
			b = a;

		position = csl::math::Vector3{
			a->position[0] + (b->position[0] - a->position[0]) * t,
			a->position[1] + (b->position[1] - a->position[1]) * t,
			a->position[2] + (b->position[2] - a->position[2]) * t,
		};
		Eigen::Quaternionf qa{ a->rotation[3], a->rotation[0], a->rotation[1], a->rotation[2] };
		Eigen::Quaternionf qb{ b->rotation[3], b->rotation[0], b->rotation[1], b->rotation[2] };
		Eigen::Quaternionf q = qa.slerp(t, qb).normalized();
		rotation = csl::math::Quaternion{ q.w(), q.x(), q.y(), q.z() };
		animationSource = a;

		// Keep a little history behind the render clock and drop the rest.
		while (snaps.size() > 2 && snaps[1].timeMs < remote.renderClock - 1000.0)
			snaps.pop_front();
		return true;
	}

	void Session::UpdateGhosts(GameManager* gameManager, const LocalBody& body, const char* localStage, double dtMs) {
		for (auto& [id, remote] : remotes) {
			auto* ghost = *remote.ghost;
			const proto::StatePacket* latest = remote.snapshots.empty() ? nullptr : &remote.snapshots.back();

			bool sameStage = body.model && latest && (latest->flags & proto::HAS_PLAYER) && localStage
				&& !strncmp(latest->stage, localStage, proto::kStageLen);
			if (sameStage != remote.sameStage && id != kEchoId)
				Log(sameStage ? "'%s' is on your island (%s)" : "'%s' is not on your island", remote.name.c_str(), localStage ? localStage : "-");
			remote.sameStage = sameStage;

			if (!sameStage) {
				if (ghost) ghost->Kill();
				remote.ghost = Handle<GhostObject>{};
				remote.clockStarted = false;
				continue;
			}

			csl::math::Vector3 position;
			csl::math::Quaternion rotation;
			const proto::StatePacket* animationSource{};
			if (!Sample(remote, dtMs, position, rotation, animationSource)) continue;

			if (!ghost) {
				auto* look = config.ghostStyle == GhostStyle::Aura && body.auraModel ? body.auraModel : body.model;
				ResModel* lookModel = look->model;
				ResSkeleton* skeleton = look->skeleton;
				if (!skeleton && body.animator) skeleton = body.animator->asmResourceManager->skeletonResource;

				// With a costume on, the player wears something else, but ghosts should still look like plain Sonic
				// whenever that model is loaded.
				if (body.animator && strcmp(look->model->name.c_str(), body.animator->asmResourceManager->animatorResource->name.c_str())) {
					std::string stockName = body.animator->asmResourceManager->animatorResource->name.c_str();
					if (config.ghostStyle == GhostStyle::Aura) stockName += "_aura";
					auto* stock = hh::fnd::ResourceManager::GetInstance()->GetResource<ResModel>(stockName.c_str());
					if (stock) {
						lookModel = stock;
						skeleton = body.animator->asmResourceManager->skeletonResource;
					}
					Log("You wear '%s'; stock model '%s' %s", look->model->name.c_str(), stockName.c_str(),
						stock ? "found, ghosts use it" : "not loaded, ghosts wear your costume");
				}

				GhostResources resources{
					lookModel,
					skeleton,
					body.animator ? static_cast<AsmResourceManager*>(body.animator->asmResourceManager) : nullptr,
				};
				std::string objectName = "FrontiersGhost_" + remote.name;
				ghost = GhostObject::Spawn(gameManager, body.player->GetAllocator(), resources, objectName.c_str(), position, rotation);
				remote.ghost = ghost;
				Log("Spawned ghost for '%s' at (%.1f, %.1f, %.1f)", remote.name.c_str(), position.x(), position.y(), position.z());
				if (!ghost) continue;
			}

			ghost->SetPose(position, rotation);
			ghost->ApplyAnimation(*animationSource);
		}
	}

	void Session::LogStatus(const char* localStage) {
		std::string peers;
		for (auto& [id, remote] : remotes) {
			if (!peers.empty()) peers += ", ";
			const char* stage = remote.snapshots.empty() ? "?" : remote.snapshots.back().stage;
			peers += remote.name + " [" + (remote.snapshots.empty() || !(remote.snapshots.back().flags & proto::HAS_PLAYER) ? "menu" : stage) + (*remote.ghost ? ", ghost shown" : "") + "]";
		}
		Log("Status: you are on '%s'; %zu other player(s): %s", localStage && localStage[0] ? localStage : "-", remotes.size(), peers.empty() ? "none" : peers.c_str());
	}
}
