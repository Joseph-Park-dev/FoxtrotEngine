// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Behavior/BehaviorTreeComponent.h"

#include "Actor/IActor.h"
#include "Core/FTCore.h"
#include "Debugging/DebugMemAlloc.h"
#include "EventSystem/EventFunctions.h"
#include "FTDS/Dynamic/DynamicArray.h"

namespace
{
	Common::FTDS::DynamicArray<Core::BehaviorTreeComponent*>& LiveTrees()
	{
		static Common::FTDS::DynamicArray<Core::BehaviorTreeComponent*> trees(8);
		return trees;
	}

	void RegisterLive(Core::BehaviorTreeComponent* tree)
	{
		if (!tree || LiveTrees().Find(tree) != -1)
			return;
		LiveTrees().PushBack(tree);
	}

	void UnregisterLive(Core::BehaviorTreeComponent* tree)
	{
		if (!tree)
			return;
		const int index = LiveTrees().Find(tree);
		if (index < 0)
			return;
		LiveTrees().Erase(static_cast<size_t>(index));
	}
} // namespace

namespace Core
{
	BehaviorTreeComponent::BehaviorTreeComponent(Common::IActor* owner)
		: FTBehavior(owner, NAME)
	{
		RegisterLive(this);
	}

	BehaviorTreeComponent::~BehaviorTreeComponent()
	{
		UnregisterLive(this);
	}

	void BehaviorTreeComponent::Update(float deltaTime)
	{
		mTree.Tick(deltaTime);
	}

	void BehaviorTreeComponent::CloneTo(Common::IActor* actor)
	{
		if (!actor || !actor->GetComponents())
			return;

		BehaviorTreeComponent* clone = DBG_NEW BehaviorTreeComponent(actor);
		CopyBaseStateTo(*clone);
		actor->GetComponents()->PushBack(clone);
	}

	BehaviorTree& BehaviorTreeComponent::GetTree()
	{
		return mTree;
	}

	const BehaviorTree& BehaviorTreeComponent::GetTree() const
	{
		return mTree;
	}

	void TickBehaviorTrees(float deltaTime)
	{
		if (!FTCore::GetInstance() || !FTCore::GetInstance()->GetIsUpdating())
			return;

		Common::FTDS::DynamicArray<BehaviorTreeComponent*>& trees = LiveTrees();
		for (size_t i = 0; i < trees.GetSize(); ++i)
		{
			BehaviorTreeComponent* tree = trees.At(i);
			if (!tree || !tree->GetIsActive())
				continue;

			Common::IActor* owner = tree->GetOwner();
			if (!owner || !IsActorActive(owner))
				continue;

			tree->Update(deltaTime);
		}
	}
} // namespace Core
