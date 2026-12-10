#pragma once
#include "InputSystem/IInputDevice.h"

#include <Windows.h>
#include "Plugin/WinInputExports.h"

namespace DX11
{
	enum class GAMEPADBUTTON
	{
		INVALID,
		A,
		B,
		X,
		Y,

		LAST_FLAG
	};

	class DX11Window;

	class DX11InputDevice :
		public Core::IInputDevice
	{

	public:
		WININPUT_API virtual void DetectKeyboardInput();
		WININPUT_API void DetectMouseInput(MSG msg);
		WININPUT_API virtual void DetectMouseDrag(int& deltaX, int& deltaY);

	public:
		WININPUT_API bool KEY_HOLD(Core::KEYBOARD key) override;
		WININPUT_API bool KEY_TAP(Core::KEYBOARD key) override;
		WININPUT_API bool KEY_AWAY(Core::KEYBOARD key) override;
		WININPUT_API bool KEY_NONE(Core::KEYBOARD key) override;

		WININPUT_API bool MOUSE_HOLD(Core::MOUSE mouse) override;
		WININPUT_API bool MOUSE_TAP(Core::MOUSE mouse) override;
		WININPUT_API bool MOUSE_AWAY(Core::MOUSE mouse) override;
		WININPUT_API bool MOUSE_NONE(Core::MOUSE mouse) override;

		WININPUT_API int MOUSE_X() override;
		WININPUT_API int MOUSE_Y() override;

	public:
		WININPUT_API void LockCursorInSceneViewport(Renderer::IWindow* window, Math::FTVector2 mousePos);
		WININPUT_API void UnlockCursorOutOfSceneViewport();

		WININPUT_API virtual int GetMousePosX() const override;
		WININPUT_API virtual int GetMousePosY() const override;
		WININPUT_API virtual const float GetMouseWheelDelta() const override;

		WININPUT_API void SetMousePosition(Math::FTVector2 pos);
		WININPUT_API void SetMousePosition(int posX, int posY);
		WININPUT_API void SetMouseWheelDelta(float delta);

	public:
		WININPUT_API virtual void Update(Core::IWindow* window) override;
		WININPUT_API virtual void Reset() override;

	public:
		WININPUT_API DX11InputDevice();
		WININPUT_API ~DX11InputDevice();

	private:
		int	  mMousePosX, mMousePosY;
		float mMouseWheelDelta;
		bool  mIsDragging;

		int*										   mMouseCode;
		Common::FTDS::DynamicArray<Core::ButtonInput>* mMouseButtons;

	private:
		int*										   mKeyboardCode;
		Common::FTDS::DynamicArray<Core::ButtonInput>* mKeyboardButtons;
	};
} // namespace DX11