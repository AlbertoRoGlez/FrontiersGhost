#include "GhostObject.h"
#include "Log.h"

using namespace hh::anim;
using namespace hh::fnd;
using namespace hh::game;
using namespace hh::gfx;

namespace fg {
	const GameObjectClass GhostObject::gameObjectClass{
		"FrontiersGhost",
		"FrontiersGhost",
		sizeof(GhostObject),
		&GhostObject::Create,
		0,
		nullptr,
		nullptr,
	};

	const GameObjectClass* GhostObject::GetClass() {
		return &gameObjectClass;
	}

	GameObject* GhostObject::Create(csl::fnd::IAllocator* allocator) {
		return new (allocator) GhostObject{ allocator };
	}

	GhostObject::GhostObject(csl::fnd::IAllocator* allocator) : GameObject{ allocator } {
		SetLayer(6);
	}

	GhostObject* GhostObject::Spawn(GameManager* gameManager, csl::fnd::IAllocator* allocator, const GhostResources& resources, const char* name, const csl::math::Vector3& position, const csl::math::Quaternion& rotation) {
		auto* ghost = GameObject::Create<GhostObject>(allocator);
		if (!ghost) return nullptr;

		ghost->resources = resources;

		WorldPosition worldPos{};
		worldPos.m_Position = position;
		worldPos.m_Rotation = rotation;
		gameManager->AddGameObject(ghost, name, true, &worldPos, nullptr);
		return ghost;
	}

	void GhostObject::AddCallback(GameManager* gameManager) {
		GOCVisualModelDescription visualDesc{};
		visualDesc.model = resources.model;
		visualDesc.skeleton = resources.skeleton;
		visualDesc.flags.set(GOCVisualModelDescription::Flag::NO_MATERIAL_OPTIMIZE);
		auto* gocVisual = CreateComponent<GOCVisualModel>();
		gocVisual->Setup(visualDesc);
		gocVisual->SetNameHash("Body");
		AddComponent(gocVisual);

		if (resources.asmResourceManager) {
			GOCAnimator::SetupInfo animatorDesc{};
			animatorDesc.asmResourceManager = resources.asmResourceManager;
			animatorDesc.setPose = true;
			gocAnimator = CreateComponent<GOCAnimator>();
			gocAnimator->Setup(animatorDesc);
			AddComponent(gocAnimator);
		}

		gocTransform = GetComponent<GOCTransform>();
		Log("Ghost '%s' added (transform %s, animator %s)", name.c_str(), gocTransform ? "ok" : "MISSING", gocAnimator ? "ok" : "none");
	}

	void GhostObject::SetPose(const csl::math::Vector3& position, const csl::math::Quaternion& rotation) {
		if (gocTransform)
			gocTransform->SetLocalTranslationAndRotation(position, rotation);
	}

	void GhostObject::ApplyAnimation(const proto::StatePacket& state) {
		if (!gocAnimator) return;

		auto* asmRes = gocAnimator->asmResourceManager;
		auto* animator = asmRes ? static_cast<ResAnimator*>(asmRes->animatorResource) : nullptr;
		if (!animator || !animator->binaryData) return;

		for (int layer = 0; layer < state.layerCount && layer < proto::kMaxLayers; layer++) {
			const char* wanted = state.layerStates[layer];
			if (!wanted[0] || !strncmp(wanted, currentStates[layer], proto::kStateNameLen)) continue;

			// Remember the state even if the change fails, so a bad state isn't retried every frame.
			strncpy_s(currentStates[layer], wanted, _TRUNCATE);

			// The ghost's state machine often reaches the same state on its own (e.g. landing -> STAND), and
			// ChangeState refuses to re-enter the current state; that's fine.
			auto* current = gocAnimator->GetCurrentState(layer);
			if (current && current->name && !strcmp(current->name, wanted)) continue;

			if (!gocAnimator->ChangeState(wanted) && animator->GetStateId(wanted) < 0)
				Log("Ghost '%s': animation state '%s' (layer %d) does not exist", name.c_str(), wanted, layer);
		}

		int varCount = std::min<int>(state.varCount, animator->binaryData->variableCount);
		for (int i = 0; i < varCount; i++)
			gocAnimator->SetFloat(animator->binaryData->variables[i], state.vars[i]);
	}
}
