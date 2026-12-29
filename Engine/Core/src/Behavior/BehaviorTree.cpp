// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Behavior/BehaviorTree.h"

namespace Core
{
	BehaviorTree::BehaviorTree()
		: mRoot(nullptr)
	{
	}

	BehaviorTree::~BehaviorTree()
	{
		delete mRoot;
		mRoot = nullptr;
	}

	void BehaviorTree::SetRoot(BTNode* root)
	{
		if (mRoot == root)
			return;
		delete mRoot;
		mRoot = root;
	}

	BTNode* BehaviorTree::GetRoot() const
	{
		return mRoot;
	}

	BTStatus BehaviorTree::Tick(float deltaTime)
	{
		if (!mRoot)
			return BTStatus::Failure;
		return mRoot->Tick(deltaTime);
	}
} // namespace Core
