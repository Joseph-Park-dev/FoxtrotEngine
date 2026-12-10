#include "InputSystem/DX11InputDevice.h"

#include <Windows.h>
#include <windowsx.h>

#include "FTDS/Dynamic/DynamicArray.h"
#include "FTMath.h"
#include "Debugging/DebugMemAlloc.h"
#include "Renderer/IWindow.h"
#include "Foxtrot/Runtime/PlatformApi.h"

namespace DX11
{
	using namespace Common;
	using namespace Core;

	void DX11InputDevice::DetectKeyboardInput()
	{
		for (size_t i = 0; i < (size_t)KEYBOARD::LAST_FLAG; ++i)
		{
			ButtonInput& btnInput = GetButtonInput(mKeyboardButtons, i);
			if (GetAsyncKeyState(mKeyboardCode[i]) & 0x8000)
			{
				if (btnInput.IsPushedPrevFrame)
					btnInput.ButtonState = ButtonState::HOLD;
				else
					btnInput.ButtonState = ButtonState::TAP;
				btnInput.IsPushedPrevFrame = true;
			}
			else
			{
				if (btnInput.IsPushedPrevFrame)
					btnInput.ButtonState = ButtonState::AWAY;
				else
					btnInput.ButtonState = ButtonState::NONE;
				btnInput.IsPushedPrevFrame = false;
			}
		}
	}

	void DX11InputDevice::DetectMouseInput(MSG msg)
	{
		if (msg.message == WM_MOUSEMOVE)
			SetMousePosition(GET_X_LPARAM(msg.lParam), GET_Y_LPARAM(msg.lParam));

		if (msg.message == WM_MOUSEWHEEL)
			SetMouseWheelDelta(GET_WHEEL_DELTA_WPARAM(msg.wParam));
		else
			SetMouseWheelDelta(0.f);

		for (size_t i = 0; i < (size_t)MOUSE::LAST_FLAG; ++i)
		{
			ButtonInput& mouse = GetButtonInput(mMouseButtons, i);
			if (GetAsyncKeyState(mMouseCode[i]) & 0x8000)
			{
				if (mouse.IsPushedPrevFrame)
					mouse.ButtonState = ButtonState::HOLD;
				else
					mouse.ButtonState = ButtonState::TAP;
				mouse.IsPushedPrevFrame = true;
			}
			else
			{
				if (mouse.IsPushedPrevFrame)
					mouse.ButtonState = ButtonState::AWAY;
				else
					mouse.ButtonState = ButtonState::NONE;
				mouse.IsPushedPrevFrame = false;
			}
		}
	}

	void DX11InputDevice::DetectMouseDrag(int& deltaX, int& deltaY)
	{
		static int mouseX, mouseY;
		if (MOUSE_TAP(MOUSE::MOUSE_LEFT) && !mIsDragging)
		{
			mIsDragging = true;
			mouseX		= static_cast<int>(mMousePosX);
			mouseY		= static_cast<int>(mMousePosY);
		}

		if (MOUSE_HOLD(MOUSE::MOUSE_LEFT) && mIsDragging)
		{
			deltaX = static_cast<int>(mMousePosX) - mouseX;
			deltaY = static_cast<int>(mMousePosY) - mouseY;
		}

		if (MOUSE_AWAY(MOUSE::MOUSE_LEFT) && mIsDragging)
			mIsDragging = false;
	}

	bool DX11InputDevice::KEY_HOLD(KEYBOARD key) { return GetButtonState(mKeyboardButtons, key) == ButtonState::HOLD; }
	bool DX11InputDevice::KEY_TAP(KEYBOARD key) { return GetButtonState(mKeyboardButtons, key) == ButtonState::TAP; }
	bool DX11InputDevice::KEY_AWAY(KEYBOARD key) { return GetButtonState(mKeyboardButtons, key) == ButtonState::AWAY; }
	bool DX11InputDevice::KEY_NONE(KEYBOARD key) { return GetButtonState(mKeyboardButtons, key) == ButtonState::NONE; }

	bool DX11InputDevice::MOUSE_HOLD(MOUSE mouse) { return GetButtonState(mMouseButtons, mouse) == ButtonState::HOLD; }
	bool DX11InputDevice::MOUSE_TAP(MOUSE mouse) { return GetButtonState(mMouseButtons, mouse) == ButtonState::TAP; }
	bool DX11InputDevice::MOUSE_AWAY(MOUSE mouse) { return GetButtonState(mMouseButtons, mouse) == ButtonState::AWAY; }
	bool DX11InputDevice::MOUSE_NONE(MOUSE mouse) { return GetButtonState(mMouseButtons, mouse) == ButtonState::NONE; }

	int DX11InputDevice::MOUSE_X() { return mMousePosX; }
	int DX11InputDevice::MOUSE_Y() { return mMousePosY; }

	void DX11InputDevice::LockCursorInSceneViewport(Renderer::IWindow* window, Math::FTVector2 mousePos)
	{
		(void)mousePos;
		RECT rect;
		GetClientRect(static_cast<HWND>(window->NativeHandle()), &rect);

		POINT ul{ rect.left, rect.top };
		POINT lr{ rect.right, rect.bottom };

		MapWindowPoints(static_cast<HWND>(window->NativeHandle()), nullptr, &ul, 1);
		MapWindowPoints(static_cast<HWND>(window->NativeHandle()), nullptr, &lr, 1);

		rect.left	= ul.x;
		rect.top	= ul.y;
		rect.right	= lr.x;
		rect.bottom = lr.y;
		ClipCursor(&rect);
	}

	void DX11InputDevice::UnlockCursorOutOfSceneViewport() { ClipCursor(nullptr); }

	int			  DX11InputDevice::GetMousePosX() const { return mMousePosX; }
	int			  DX11InputDevice::GetMousePosY() const { return mMousePosY; }
	const float	  DX11InputDevice::GetMouseWheelDelta() const { return mMouseWheelDelta; }

	void DX11InputDevice::SetMousePosition(Math::FTVector2 pos)
	{
		mMousePosX = static_cast<int>(pos.x);
		mMousePosY = static_cast<int>(pos.y);
	}

	void DX11InputDevice::SetMousePosition(int posX, int posY)
	{
		mMousePosX = posX;
		mMousePosY = posY;
	}

	void DX11InputDevice::SetMouseWheelDelta(float delta) { mMouseWheelDelta = delta; }

	void DX11InputDevice::Update(Core::IWindow* window)
	{
		POINT pos{};
		if (GetCursorPos(&pos) && ScreenToClient(static_cast<HWND>(window->NativeHandle()), &pos))
			SetMousePosition(pos.x, pos.y);
		DetectMouseInput(MSG{});
		SetMouseWheelDelta(FtMouseWheelDelta());
		DetectKeyboardInput();
	}

	void DX11InputDevice::Reset()
	{
		mMousePosX		 = 0;
		mMousePosY		 = 0;
		mMouseWheelDelta = 0.f;
		mIsDragging		 = false;
	}

	DX11InputDevice::DX11InputDevice()
		: mMousePosX(0)
		, mMousePosY(0)
		, mMouseWheelDelta(0.f)
		, mIsDragging(false)
		, mMouseButtons(DBG_NEW Common::FTDS::DynamicArray<ButtonInput>)
		, mKeyboardButtons(DBG_NEW Common::FTDS::DynamicArray<ButtonInput>)
	{
		mKeyboardCode = DBG_NEW int[(size_t)KEYBOARD::LAST_FLAG]{ 'A', 'D', 'W', 'S', VK_SHIFT, VK_SPACE };
		mMouseCode	  = DBG_NEW int[(size_t)MOUSE::LAST_FLAG]{ VK_LBUTTON, VK_RBUTTON, VK_MBUTTON };

		mMouseButtons->Reserve((size_t)MOUSE::LAST_FLAG);
		for (size_t i = 0; i < (size_t)MOUSE::LAST_FLAG; ++i)
			mMouseButtons->PushBack(ButtonInput{ ButtonState::NONE, false });

		mKeyboardButtons->Reserve((size_t)KEYBOARD::LAST_FLAG);
		for (size_t i = 0; i < (size_t)KEYBOARD::LAST_FLAG; ++i)
			mKeyboardButtons->PushBack(ButtonInput{ ButtonState::NONE, false });
	}

	DX11InputDevice::~DX11InputDevice()
	{
		delete[] mMouseCode;
		delete mMouseButtons;
		delete[] mKeyboardCode;
		delete mKeyboardButtons;
	}
} // namespace DX11

extern "C"
{
	WININPUT_API Core::IInputDevice* CreateDX11InputDevice()
	{
		return DBG_NEW DX11::DX11InputDevice();
	}
}