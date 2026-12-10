#pragma once
#include "Manager/DebugShapes.h"
#include "Utility/SingletonMacro.h"

namespace Editor
{
	class EditorShapes :
		public DX11::DebugShapes
	{
		SINGLETON_PROTECTED(EditorShapes)

	public:
		/// @brief Returns the camera rect used by this editor shapes.
		/// @return Borrowed access to the camera rect.
		DX11::FTRectangle* GetCameraRect();
		/// @brief Updates the camera rect used by subsequent operations.
		/// @param rect Replacement camera rect.
		void				SetCameraRect(DX11::FTRectangle* rect);
		/// @brief Draws the camera's visible region as an editor overlay.
		/// @param renderer Renderer providing the graphics device and current render state.
		void				RenderCamRect(DX11::DX11Renderer* renderer);

	private:
		DX11::FTRectangle* mCamRect;
	};
} // namespace Editor