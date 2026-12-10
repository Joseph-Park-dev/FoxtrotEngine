#include "Factory/IInputSysFactory.h"
#include "Foxtrot/Core/ModuleApi.h"
#include "Plugin/WinInputExports.h"

extern "C" WININPUT_API Core::IInputDevice* CreateDX11InputDevice();

namespace WinInput
{
	class WinInputSysFactory final : public Core::IInputSysFactory
	{
	public:
		InputSystem::IInputDevice* CreateInputDevice() override
		{
			return CreateDX11InputDevice();
		}
	};

	WinInputSysFactory gInputFactory;
} // namespace WinInput

extern "C" WININPUT_API Core::IInputSysFactory* FT_CALL GetInputSysFactory() noexcept
{
	return &WinInput::gInputFactory;
}