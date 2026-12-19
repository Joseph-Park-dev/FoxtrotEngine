// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Runtime behavior-tree nodes. Sequence and Selector own their children.
/// Leaves call a game-owned callback; Core does not know game AI.
/// </summary>

#pragma once
#include "Plugin/CoreExports.h"
#include "FTDS/Dynamic/DynamicArray.h"

namespace Core
{
	enum class BTStatus
	{
		Failure,
		Success,
		Running
	};

	using BTLeafFn = BTStatus (*)(void* context, float deltaTime);

	class CORE_API BTNode
	{
	public:
		virtual ~BTNode();
		virtual BTStatus Tick(float deltaTime) = 0;
	};

	class CORE_API BTLeaf : public BTNode
	{
	public:
		BTLeaf(BTLeafFn tickFn, void* context);
		BTStatus Tick(float deltaTime) override;

	private:
		BTLeafFn mTickFn;
		void*	 mContext;
	};

	class CORE_API BTComposite : public BTNode
	{
	public:
		BTComposite();
		~BTComposite() override;
		void AddChild(BTNode* child);

	protected:
		Common::FTDS::DynamicArray<BTNode*> mChildren;
		int									mRunningIndex;
	};

	class CORE_API BTSequence : public BTComposite
	{
	public:
		BTStatus Tick(float deltaTime) override;
	};

	class CORE_API BTSelector : public BTComposite
	{
	public:
		BTStatus Tick(float deltaTime) override;
	};
} // namespace Core
