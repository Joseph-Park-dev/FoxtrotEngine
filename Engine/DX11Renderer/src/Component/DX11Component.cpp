#include "Component/DX11Component.h"

#include "Plugin/IPlugin.h"
#include "Actor/IActor.h"
#include "FTDS/Dynamic/DynamicArray.h"
#include "FileSystem/FileIOHelper.h"
#include "Component/Data/ComponentData.h"

#include "Component/Animator.h"
#include "Component/MeshRenderer.h"
#include "Component/SpineAnimator.h"
#include "Component/SpriteRenderer.h"
#include "Component/TileMapRenderer.h"
#include "Manager/ResourceManager.h"

namespace DX11
{
	/// @brief Returns the owner used by this d3 d11 component.
	/// @return Borrowed access to the owner.
	Core::IActor* DX11Component::GetOwner()
	{
		return mOwner;
	}

	DX11PSO* DX11Component::GetPSO() const
	{
		return mPSO;
	}

	void DX11Component::SetPSO(DX11PSO* pso)
	{
		mPSO = pso;
	}

	void DX11Component::TryBindDefaultPSO(const char* key)
	{
		if (mPSO || !key)
			return;
		ResourceManager* resources = ResourceManager::GetInstance();
		if (!resources)
			return;
		DX11PSO* pso = resources->GetPSO(key);
		if (pso)
			SetPSO(pso);
	}

	/// @brief Initializes component lifecycle state and its owning actor.
	/// @param owner Actor or object associated with the new instance.
	/// @param updateOrder Order used when dispatching component updates.
	/// @note Initializes the :DX11Component base or delegates to its constructor.
	DX11::DX11Component::DX11Component(Core::IActor* owner)
		: mOwner(owner)
		, mPSO(nullptr)
	{
	}

	void DX11::DX11Component::RegisterClone(Core::IActor* actor, DX11Component* clone)
	{
		if (!actor || !clone)
			return;
		Common::FTDS::DynamicArray<Core::IComponent*>* components = actor->GetComponents();
		if (!components)
			return;
		components->PushBack(clone);
		RegisterOwnedComponent(clone);
	}

	/// @brief Completes destruction through the object's inheritance hierarchy.
	DX11::DX11Component::~DX11Component()
	{
		UnregisterOwnedComponent(this);
	}

#ifdef FOXTROT_EDITOR
	DX11PSO*& DX11Component::PSO()
	{
		return mPSO;
	}
#endif
} // namespace DX11