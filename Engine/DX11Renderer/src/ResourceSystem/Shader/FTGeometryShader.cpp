#include "ResourceSystem/Shader/FTGeometryShader.h"

#include "Utility/DX11Utils.h"
#include "Renderer/DX11Renderer.h"
#include "Manager/ResourceManager.h"

namespace DX11
{
	using namespace Common;
	ResType FTGeometryShader::Type = ResType::GEOMETRY_SHADER;

	/// @brief Returns the shader used by this ftgeometry shader.
	/// @return Borrowed access to the shader.
	/// @note Changes through the returned reference affect this object's stored state.
	Microsoft::WRL::ComPtr<ID3D11GeometryShader>& FTGeometryShader::GetShader()
	{
		return mShader;
	}

	/// @brief Initializes a geometry-shader resource from its definition.
	/// @param resDef Resource definition containing the filename and source path.
	/// @param renderer Renderer providing the graphics device and current render state.
	/// @note Initializes the :FTGeometryShader base or delegates to its constructor.
	FTGeometryShader::FTGeometryShader(Common::FTResourceDef& resDef, void* renderer)
		: DX11::FTShader(resDef)
	{
		SetType(ShaderType::GEOMETRY_SHADER);
		DX11::DX11Renderer* rend = reinterpret_cast<DX11::DX11Renderer*>(renderer);
		CompileShader(resDef, rend);
	}

	/// @brief Compiles shader source into bytecode using the shader's configured entry point and profile.
	/// @param resDef Resource definition containing the filename and source path.
	/// @param renderer Renderer providing the graphics device and current render state.
	void FTGeometryShader::CompileShader(Common::FTResourceDef& resDef, DX11Renderer* renderer)
	{
		mShader.Reset();

		Common::FTDS::String path		 = resDef.Path;
		const wchar_t*	   wcharPath = path.WC_Str();
		DX11Utils::CreateGeometryShader(
			renderer->GetDevice(),
			wcharPath,
			mShader);
		delete[] wcharPath;
	}
} // namespace DX11
