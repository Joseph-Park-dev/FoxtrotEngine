// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#pragma once
#include "Plugin/DX11Exports.h"
#include "ResourceSystem/Mesh/IModel.h"
#include "ResourceSystem/DX11Resource.h"

#include <wrl.h>
#include <d3d11.h>

#include "FTMath.h"

namespace Core
{
	class Transform;
} // namespace Core

namespace DX11
{
	class FTMaterial;
	class FTVertexShader;
	class FTGeometryShader;
	class FTPixelShader;
	class DX11PSO;
	class Camera;
	class DX11Renderer;
	struct Mesh;
	struct FTMeshData;
	struct PointModelMat;

	struct ModelData :
		Renderer::ModelData
	{
		Microsoft::WRL::ComPtr<ID3D11SamplerState> SamplerState;

		/// @brief Vertex constant buffer which will applied to all meshes.
		Microsoft::WRL::ComPtr<ID3D11Buffer> VCBuf;

		/// @brief Vertex constant data.
		PointModelMat* VCData;
	};

	/// @brief A class holding Meshes created from a FTMeshData.
	/// This should be used in the MeshRenderer Component, and its derived Components.
	/// Other elements forming a 3D model, such as Material and UV Texture, will be
	/// combined with FTMeshGroup in those components.
	class FTMeshGroup :
		public DX11Resource
	{
	public:
		static DX11::ResType Type;

		/// @brief Returns the .chunk data-pack key for this resource type.
		static const char* GetName()
		{
			return "FTMeshGroup";
		}

	public:
		/// @brief Renders the entire meshes created, as a full model.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param transform Transform associated with the actor.
		/// @param camInst Camera supplying the view and projection for this draw.
		/// @param pso Pipeline state object used for rendering.
		/// @param mat Matrix or material used by this operation.
		DX11_API virtual void Render(
			Core::IRenderer* renderer,
			Core::Transform* transform,
			Core::ICamera*	 camInst,
			DX11PSO*		 pso,
			FTMaterial*		 mat);

		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// @see FTResource::SaveProperties()
		/// @param ofs Output stream receiving the serialized data.
		/// @note Writes to the supplied stream at its current position.
		virtual void SaveProperties(std::ofstream& ofs) override {};

		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// @see FTResource::LoadProperties()
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @note Advances the stream position and updates the destination state.
		virtual void LoadProperties(std::ifstream& ifs) override {};

	public:
		/// @brief Returns the initial front horizontal direction.
		/// @return Current front dir.
		DX11_API const int GetFrontDir() const;

		/// @brief Set scale value to be multiplied with the scale (3D transformation).
		/// @param scale Replacement size scale.
		void SetSizeScale(const Math::FTVector3 scale);

		/// @brief Set as the model is initially facing the right side of the screen?
		/// @param val If this is true, it means yes.
		void SetRightIsFront(bool val);
		
		/// @brief Set the mesh direction.
		/// @param dir Replacement direction.
		void SetDirection(int dir);

		/// @brief Returns meshes ready to be rendered.
		/// @return Borrowed access to the meshes.
		DX11_API Common::FTDS::DynamicArray<Mesh*>* Meshes();
		/// @brief Exposes the scale applied to the object's dimensions.
		/// @return Borrowed access to the size scale.
		/// @note Changes through the returned reference affect this object's stored state.
		Math::FTVector3&				   SizeScale();

	public:
		/// @brief Relative path is used for importing 3D files.
		// This is unused until 3D feature is implemented.
		// FTMeshGroup(FTResourceDef& resDef, FoxtrotRenderer* renderer);
		/// @brief Initializes mesh storage and shader constants for grouped rendering.
		/// @param resDef Resource definition containing the filename and source path.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param meshData CPU-side mesh vertices and indices.
		DX11_API FTMeshGroup(Common::FTResourceDef& resDef, void* renderer, FTMeshData* meshData = nullptr);
		/// @brief Releases the resources managed by this instance during destruction.
		DX11_API virtual ~FTMeshGroup() override;

	protected:
		/// @brief Reads a file which returns the FTMeshData, and creates the meshes.
		// This is unused untill 3D feature is implemented.
		// virtual void Process(FoxtrotRenderer* renderer) override;

		/// @brief Creates constant buffers such as Vertex Constant Buffers.
		/// @param device Direct3D device used to create GPU resources.
		DX11_API virtual void InitializeConstantBuffers(Microsoft::WRL::ComPtr<ID3D11Device>& device);

		/// @brief Create texture sampler.
		/// @todo Consider moving this to DX11Utils class.
		/// @param device Direct3D device used to create GPU resources.
		/// @return Created texture sampler instance or resource.
		DX11_API HRESULT CreateTextureSampler(Microsoft::WRL::ComPtr<ID3D11Device>& device);

		/// @brief Updates the constant buffers right before rendering.
		/// @param transform Transformation of the mesh, usually of the Actor.
		/// @param camInst Any camera instance in the .chunk.
		/// @param mat Material applied to this mesh model.
		/// @param frontDir Initial front direction the model is facing toward.
		/// @todo If the engine targets for 2D games, remove the inverse transpose calculation.
		/// @param device Direct3D device used to create GPU resources.
		/// @param context Context associated with this operation.
		DX11_API virtual void UpdateConstantBuffers(
			Microsoft::WRL::ComPtr<ID3D11Device>&		 device,
			Microsoft::WRL::ComPtr<ID3D11DeviceContext>& context,
			Core::Transform*							 transform,
			Core::ICamera*								 camInst,
			FTMaterial*									 mat,
			const int									 frontDir = 0);

		/// @brief Delete all created meshes.
		void Clear();

	protected:
		/// @brief Returns the sampler state used by this ftmesh group.
		/// @return Borrowed access to the sampler state.
		/// @note Changes through the returned reference affect this object's stored state.
		DX11_API Microsoft::WRL::ComPtr<ID3D11SamplerState>& GetSamplerState();

		/// @brief Returns vertex constant buffer.
		/// @return Borrowed access to the vcbuf.
		/// @note Changes through the returned reference affect this object's stored state.
		DX11_API Microsoft::WRL::ComPtr<ID3D11Buffer>& GetVCBuf();

		/// @brief Returns the vcdata used by this ftmesh group.
		/// @return Borrowed access to the vcdata.
		PointModelMat* GetVCData();

		/// @brief Returns the size scale.
		/// @return Borrowed access to the size scale.
		const Math::FTVector3& GetSizeScale() const;

		/// @brief Returns the mesh direction.
		/// @return Current direction.
		const int GetDirection() const;

	private:
		/// @brief Initial horizontal direction the mesh is pointing toward.
		/// This is used to flip sprites when changing their direction.
		int mFrontDir;

		/// @brief Initial horizontal direction the mesh is pointing to.
		int mDirection;

		/// @brief X, Y, Z value that will be multiplied to the scale(3D transformation).
		/// Default is (1, 1, 1)
		Math::FTVector3 mSizeScale;

		/// @brief Meshes created from FTMeshData, ready to be rendered.
		Common::FTDS::DynamicArray<Mesh*>*		   mMeshes;
		Microsoft::WRL::ComPtr<ID3D11SamplerState> mSamplerState;

		/// @brief Vertex constant buffer which will applied to all meshes.
		Microsoft::WRL::ComPtr<ID3D11Buffer> mVCBuf;

		/// @brief Vertex constant data.
		PointModelMat* mVCData;

	private:
		/// @brief Takes a FTMeshData (usually from GeometryGenerator), and creates the meshes.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param meshData CPU-side mesh vertices and indices.
		void Process(DX11::DX11Renderer* renderer, FTMeshData* meshData);

		/// @brief Creates a mesh from a single meshData.
		/// @param device Direct3D device used to create GPU resources.
		/// @param meshData CPU-side mesh vertices and indices.
		void InitializeMesh(Microsoft::WRL::ComPtr<ID3D11Device>& device, FTMeshData* meshData);

		/// @brief Creates the meshes from the array of meshData.
		/// This is usually called when importing a 3D model file.
		/// @param device Direct3D device used to create GPU resources.
		/// @param meshDataArr Collection of mesh data.
		void InitializeMeshes(Microsoft::WRL::ComPtr<ID3D11Device>& device, Common::FTDS::DynamicArray<FTMeshData*>&& meshDataArr);

#ifdef FOXTROT_EDITOR
	public:
		/// @brief Builds the editor controls for inspecting and modifying this object's state.
		void UpdateUI();

#endif // FOXTROT_EDITOR
	};

	namespace ChunkKey
	{
		namespace FTMeshGroup
		{
			constexpr const char* FT_MESH_GROUP = "FTMeshGroup";
			constexpr const char* MESH_KEY		= "Mesh Key";
			constexpr const char* TEXTURE_KEY	= "Texture Key";
			constexpr const char* SHADER_KEY	= "Shader Key";
			constexpr const char* VS_KEY		= "Vertex Shader Key";
			constexpr const char* PS_KEY		= "Pixel Shader Key";
			constexpr const char* MAT_KEY		= "Material Key";
			constexpr const char* FRONT_DIR		= "Front Direction";
			constexpr const char* SIZE_SCALE	= "Size Scale";

			constexpr const char* DRAW_TEXTURE = "Draw Texture";
			constexpr const char* DRAW_NORMALS = "Draw Normals";
		} // namespace FTMeshGroup
	} // namespace ChunkKey
} // namespace DX11
