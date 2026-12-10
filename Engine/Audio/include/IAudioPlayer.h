#pragma once
#include "Component/IComponent.h"

namespace Audio
{
	class IAudioPlayer : public virtual Common::IComponent
	{
	public:
		virtual void Trigger(const char* soundKey) = 0;
		virtual ~IAudioPlayer() override			 = default;
	};
} // namespace Audio