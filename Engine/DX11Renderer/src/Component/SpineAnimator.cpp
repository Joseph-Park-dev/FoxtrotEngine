#include "Component/SpineAnimator.h"

#include <spine/spine.h>

#include "Manager/AnimationManager.h"
#include "Manager/ResourceManager.h"
#include "Manager/FTSpineLoader.h"
#include "ResourceSystem/Material/FTMaterial.h"
#include "ResourceSystem/Mesh/Vertex.h"
#include "ResourceSystem/Mesh/Mesh.h"
#include "ResourceSystem/Mesh/FTMeshGroup.h"
#include "ResourceSystem/Mesh/FTMeshDataPack.h"
#include "ResourceSystem/FTTexture.h"
#include "ResourceSystem/Animation/FTSpineAnimation.h"
#include "ResourceSystem/Shader/FTVertexShader.h"
#include "ResourceSystem/Shader/FTPixelShader.h"
#include "Renderer/DX11Renderer.h"
#include "Renderer/Camera.h"
#include "Actor/IActor.h"
#include "Actor/Transform.h"
#include "Manager/PluginManager.h"
#include "Plugin/IPlugin.h"
#include "FileSystem/GraphicsPluginId.h"
#include "Renderer/ICamera.h"

#ifdef FOXTROT_EDITOR
	#include "EditorUtils.h"
	#include "EditorCamera.h"
#endif // FOXTROT_EDITOR

namespace DX11
{
	using namespace Common;
	using namespace Core;

	/// @brief Starts or selects animation playback.
	/// @param idx Zero-based element index.
	/// @param isRepeated Whether playback repeats after its final frame.
	void SpineAnimator::Play(const int idx, bool isRepeated)
	{
		static_cast<FTSpineAnimation*>(GetMeshGroup())->SetAnimation(idx, isRepeated);
	}

	void SpineAnimator::SetDirection(int dir) const
	{
		MeshRenderer::SetDirection(dir);
	}

	static Renderer::ICamera* GameCamera()
	{
		Common::FTDS::HashMap<Common::FTDS::String, Common::IPlugin*>* plugins = Core::GetAvailablePlugins();
		if (!plugins)
			return nullptr;

		for (auto it = plugins->Begin(); it != plugins->End(); ++it)
		{
			if (!*it || !Common::IsGraphicsPluginRegistryKey((*it)->Key()) || !(*it)->Value())
				continue;

			return static_cast<Renderer::ICamera*>(
				(*it)->Value()->QueryInterface(Renderer::GAME_CAMERA_INTERFACE));
		}
		return nullptr;
	}

	bool SpineAnimator::GetBoneWorldPosition(const char* boneName, Math::FTVector3& outPosition)
	{
		if (!GetMeshGroup() || !GetOwner() || !GetOwner()->GetTransform())
			return false;

		return static_cast<FTSpineAnimation*>(GetMeshGroup())
			->GetBoneWorldPosition(boneName, GetOwner()->GetTransform(), GameCamera(), outPosition);
	}

	bool SpineAnimator::GetBoneWorldRight(const char* boneName, Math::FTVector3& outDirection)
	{
		if (!GetMeshGroup() || !GetOwner() || !GetOwner()->GetTransform())
			return false;

		return static_cast<FTSpineAnimation*>(GetMeshGroup())
			->GetBoneWorldRight(boneName, GetOwner()->GetTransform(), GameCamera(), outDirection);
	}

	bool SpineAnimator::AimBoneRight(const char* boneName, const Math::FTVector3& worldTarget)
	{
		if (!GetMeshGroup() || !GetOwner() || !GetOwner()->GetTransform())
			return false;

		return static_cast<FTSpineAnimation*>(GetMeshGroup())
			->AimBoneRight(boneName, GetOwner()->GetTransform(), GameCamera(), worldTarget);
	}

	bool SpineAnimator::AimBoneRight(
		const char*			   driverBone,
		const char*			   alignedBone,
		const Math::FTVector3& worldTarget,
		float				   minRotation,
		float				   maxRotation)
	{
		if (!GetMeshGroup() || !GetOwner() || !GetOwner()->GetTransform())
			return false;

		return static_cast<FTSpineAnimation*>(GetMeshGroup())
			->AimBoneRight(
				driverBone,
				alignedBone,
				GetOwner()->GetTransform(),
				GameCamera(),
				worldTarget,
				minRotation,
				maxRotation);
	}

	/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
	void SpineAnimator::Initialize()
	{
		MeshRenderer::Initialize();
	}

	/// @brief Provides an empty lifecycle or extension hook for this implementation.
	/// @param inputDevice Device exposing the current frame's input state.
	void SpineAnimator::ProcessInput(IInputDevice* inputDevice)
	{
	}

	/// @brief Advances frame-dependent state using the current time step.
	/// @param deltaTime Elapsed frame time in seconds.
	void SpineAnimator::Update(float deltaTime)
	{
		if (GetMeshGroup())
		{
			static_cast<FTSpineAnimation*>(
				GetMeshGroup())
				->Update(deltaTime, mUsePhysics);
		}
	}

	/// @brief Provides an empty lifecycle or extension hook for this implementation.
	/// @param deltaTime Elapsed frame time in seconds.
	void SpineAnimator::LateUpdate(float deltaTime)
	{
	}

	/// @brief Submits this object's graphics work for the current frame.
	/// @param renderer Renderer providing the graphics device and current render state.
	/// @param camInst Camera supplying the view and projection for this draw.
	void SpineAnimator::Render(Core::IRenderer* renderer, Core::ICamera* camInst)
	{
		if (!GetMeshGroup() || !GetOwner() || !GetOwner()->GetTransform())
			return;

		if (!GetPSO())
			SetPSO(ResourceManager::GetInstance()->GetPSO(ChunkKey::SpineAnimator::PSO));
		if (!GetPSO())
			return;

		static_cast<FTSpineAnimation*>(GetMeshGroup())
			->Render(renderer, GetOwner()->GetTransform(), camInst, GetPSO(), GetMaterial());
	}

	/// @brief Initializes Spine animation playback state for its actor.
	/// @param owner Actor or object associated with the new instance.
	/// @param updateOrder Order used when dispatching component updates.
	/// @note Initializes the :SpineAnimator base or delegates to its constructor.
	SpineAnimator::SpineAnimator(Core::IActor* owner)
		: MeshRenderer(owner)
		, mTimeScale(1.f)
		, mUsePhysics(spine::Physics_None)
	{
		SetPSO(DX11::ResourceManager::GetInstance()->GetPSO(ChunkKey::SpineAnimator::PSO));
	}

	/// @brief Copies this object's state into the requested target or attaches its clone to the target actor.
	/// @param actor Actor participating in this operation.
	void SpineAnimator::CloneTo(Core::IActor* actor)
	{
		SpineAnimator* newComp = DBG_NEW SpineAnimator(actor);
		newComp->SetRenderer(this->GetRenderer());
		newComp->SetMeshGroup(this->GetMeshGroup());
		newComp->SetTexture(this->GetTexture());
		newComp->SetVS(this->GetVS());
		newComp->SetPS(this->GetPS());
		newComp->SetMaterial(this->GetMaterial());
		newComp->SetPSO(this->GetPSO());
		RegisterClone(actor, newComp);
	}

	/// @brief Serializes this object's persistent properties to a .chunk stream.
	/// @param ofs Output stream receiving the serialized data.
	/// @note Writes to the supplied stream at its current position.
	void SpineAnimator::SaveProperties(std::ofstream& ofs)
	{
		if (GetMeshGroup())
		{
			FTSpineAnimation* anim = static_cast<FTSpineAnimation*>(GetMeshGroup());
			FileIOHelper::SaveString(ofs, ChunkKey::SpineAnimator::LOADED_ANIM, anim->GetFileName());
			FileIOHelper::SaveUnsignedInt(ofs, ChunkKey::FTSpineAnimation::SKIN_COMBINATION, anim->GetSkinCombination());
		}
		else
			FileIOHelper::SaveString(ofs, ChunkKey::SpineAnimator::LOADED_ANIM, Common::ChunkKey::NullVal::NULL_OBJECT);
	}

	/// @brief Restores this object's persistent properties from a .chunk stream.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @note Advances the stream position and updates the destination state.
	void SpineAnimator::LoadProperties(std::ifstream& ifs)
	{
		UINT skinCombi = 0;
		FileIOHelper::LoadUnsignedInt(ifs, skinCombi);

		// Load Animation
		Common::FTDS::String key;
		FileIOHelper::LoadBasicString(ifs, key);

		FTSpineAnimation* anim = DX11::ResourceManager::GetInstance()->GetSpineAnimation(key);
		if (anim)
		{
			SetMeshGroup(anim);
			anim->SetAnimation(0, true);
			anim->SetSkinCombination(skinCombi);
		}
	}

	#ifdef FOXTROT_EDITOR
	/// @brief Advances state needed only while operating in the editor.
	/// @param deltaTime Elapsed frame time in seconds.
	void SpineAnimator::EditorUpdate(float deltaTime)
	{
		Update(deltaTime);
	}

	/// @brief Submits editor-specific overlays and viewport graphics.
	/// @param renderer Renderer providing the graphics device and current render state.
	/// @param camInst Camera supplying the view and projection for this draw.
	void SpineAnimator::EditorRender(Core::IRenderer* renderer, Core::ICamera* camInst)
	{
		if (!GetMeshGroup() || !GetOwner() || !GetOwner()->GetTransform())
			return;

		if (!GetPSO())
			SetPSO(ResourceManager::GetInstance()->GetPSO(ChunkKey::SpineAnimator::PSO));
		if (!GetPSO())
			return;

		static_cast<FTSpineAnimation*>(GetMeshGroup())
			->Render(renderer, GetOwner()->GetTransform(), camInst, GetPSO(), GetMaterial());
	}

	/// @brief Updates the object's editor-facing controls.
	/// @param chInst Glyph instance whose metrics or vertices are used.
	void SpineAnimator::EditorUIUpdate()
	{
		ImGui::Text("Play List");
		FTSpineAnimation* anim = static_cast<FTSpineAnimation*>(GetMeshGroup());
		Editor::DisplayResSelection<DX11::FTSpineAnimation>(
			"Load Animation",
			DX11::ResourceManager::GetInstance()->GetSpineAnimations(),
			anim);

		if (anim)
		{
			SetMeshGroup(anim);
			const int clipCount = static_cast<int>(anim->LoadedClips().size());
			if (0 < clipCount)
				anim->SetAnimation(1 < clipCount ? 1 : 0, true);

			anim = static_cast<DX11::FTSpineAnimation*>(GetMeshGroup());
			anim->UpdateUI();
			if (ImGui::Button("Update"))
				DX11::AnimationManager::GetInstance()->SaveAnimationAsFile(anim);

			if (GetTexture())
				GetTexture()->UpdateUI();

			static FTSprite* tex = nullptr;
			 Editor::DisplayResSelection(
				"Select Texture",
				ResourceManager::GetInstance()->GetSprites(),
				tex);

			 if (tex)
				 SetTexture(tex->GetTexture());

			if (GetMaterial())
				GetMaterial()->UpdateUI();

			Editor::DisplayResSelection(
				"Select Material",
				DX11::ResourceManager::GetInstance()->GetMaterials(),
				Material());
		}
	}
#endif
} // namespace DX11
namespace DX11 {
/// @brief Creates a Spine animation component associated with an actor.
/// @param actor Actor participating in this operation.
/// @return Created spine animator instance or resource.
DX11_API DX11::SpineAnimator* CreateSpineAnimator(Core::IActor* actor)
	{
		return DBG_NEW DX11::SpineAnimator(actor);
	}
}
