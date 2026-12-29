// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Owns a runtime behavior-tree root and ticks it. No editor graph and no .chunk keys.
/// </summary>

#pragma once
#include "Plugin/CoreExports.h"
#include "Behavior/BTNode.h"

namespace Core
{
	class CORE_API BehaviorTree
	{
	public:
		BehaviorTree();
		~BehaviorTree();

		BehaviorTree(const BehaviorTree&)			 = delete;
		BehaviorTree& operator=(const BehaviorTree&) = delete;

		void	 SetRoot(BTNode* root);
		BTNode*	 GetRoot() const;
		BTStatus Tick(float deltaTime);

	private:
		BTNode* mRoot;
	};
} // namespace Core
