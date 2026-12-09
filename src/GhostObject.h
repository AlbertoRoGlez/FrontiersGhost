#pragma once
#include "Net.h"

namespace fg {
	// Resources borrowed from the local player's body so the ghost looks and animates like the player character.
	struct GhostResources {
		hh::gfx::ResModel* model{};
		hh::anim::ResSkeleton* skeleton{};
		hh::anim::AsmResourceManager* asmResourceManager{};
	};

	// A model-only copy of the player character: no collision, no physics, no gameplay.
	class GhostObject : public hh::game::GameObject {
		GAMEOBJECT_CLASS_DECLARATION(GhostObject)

		GhostResources resources{};
		hh::game::GOCTransform* gocTransform{};
		hh::anim::GOCAnimator* gocAnimator{};
		char currentStates[proto::kMaxLayers][proto::kStateNameLen]{};

	public:
		static GhostObject* Spawn(hh::game::GameManager* gameManager, csl::fnd::IAllocator* allocator, const GhostResources& resources, const char* name, const csl::math::Vector3& position, const csl::math::Quaternion& rotation);

		virtual void AddCallback(hh::game::GameManager* gameManager) override;

		void SetPose(const csl::math::Vector3& position, const csl::math::Quaternion& rotation);
		void ApplyAnimation(const proto::StatePacket& state);
	};
}
