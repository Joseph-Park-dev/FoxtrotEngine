// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Behavior/BTNode.h"

#include "Debugging/DebugMemAlloc.h"

namespace Core
{
	BTNode::~BTNode()
	{
	}

	BTLeaf::BTLeaf(BTLeafFn tickFn, void* context)
		: mTickFn(tickFn)
		, mContext(context)
	{
	}

	BTStatus BTLeaf::Tick(float deltaTime)
	{
		if (!mTickFn)
			return BTStatus::Failure;
		return mTickFn(mContext, deltaTime);
	}

	BTComposite::BTComposite()
		: mChildren(4)
		, mRunningIndex(0)
	{
	}

	BTComposite::~BTComposite()
	{
		for (size_t i = 0; i < mChildren.GetSize(); ++i)
		{
			delete mChildren.At(i);
			mChildren.At(i) = nullptr;
		}
		mChildren.Clear();
	}

	void BTComposite::AddChild(BTNode* child)
	{
		if (!child)
			return;
		mChildren.PushBack(child);
	}

	BTStatus BTSequence::Tick(float deltaTime)
	{
		if (mChildren.GetSize() < 1)
			return BTStatus::Success;

		for (size_t i = static_cast<size_t>(mRunningIndex); i < mChildren.GetSize(); ++i)
		{
			BTNode* child = mChildren.At(i);
			if (!child)
			{
				mRunningIndex = 0;
				return BTStatus::Failure;
			}

			const BTStatus status = child->Tick(deltaTime);
			if (status == BTStatus::Running)
			{
				mRunningIndex = static_cast<int>(i);
				return BTStatus::Running;
			}
			if (status == BTStatus::Failure)
			{
				mRunningIndex = 0;
				return BTStatus::Failure;
			}
		}

		mRunningIndex = 0;
		return BTStatus::Success;
	}

	BTStatus BTSelector::Tick(float deltaTime)
	{
		if (mChildren.GetSize() < 1)
			return BTStatus::Failure;

		for (size_t i = static_cast<size_t>(mRunningIndex); i < mChildren.GetSize(); ++i)
		{
			BTNode* child = mChildren.At(i);
			if (!child)
				continue;

			const BTStatus status = child->Tick(deltaTime);
			if (status == BTStatus::Running)
			{
				mRunningIndex = static_cast<int>(i);
				return BTStatus::Running;
			}
			if (status == BTStatus::Success)
			{
				mRunningIndex = 0;
				return BTStatus::Success;
			}
		}

		mRunningIndex = 0;
		return BTStatus::Failure;
	}
} // namespace Core
