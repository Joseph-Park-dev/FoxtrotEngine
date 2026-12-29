// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Actor component that ticks a runtime BehaviorTree during play.
/// </summary>

#pragma once
#include "Behavior/FTBehavior.h"
#include "Behavior/BehaviorTree.h"

namespace Core
{
	class CORE_API BehaviorTreeComponent : public FTBehavior
	{
	public:
		static constexpr const char* NAME = "BehaviorTree";

		explicit BehaviorTreeComponent(Common::IActor* owner);
		~BehaviorTreeComponent() override;

		void Update(float deltaTime) override;
		void CloneTo(Common::IActor* actor) override;

		BehaviorTree&		GetTree();
		const BehaviorTree& GetTree() const;

	private:
		BehaviorTree mTree;
	};

	/// @brief Ticks every live BehaviorTreeComponent whose actor is active.
	CORE_API void TickBehaviorTrees(float deltaTime);
} // namespace Core
