#pragma once
#include "Manager/ResourceManagerBase.h"

#include "Utility/SingletonMacro.h"
#include "ResourceSystem/ResourcePack.h"
#include "Plugin/CoreExports.h"

namespace Core
{
	class FTPremade;
} // namespace Core

namespace Core
{
	/// @brief Core-owned assets: premade lists and chunk coordination entry points for core packs.
	class ResourceManager
	{
		SINGLETON(ResourceManager)

	public:
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// @throws DX11::DX::com_exception If a checked Direct3D operation fails.
		void LoadDefaultResources();
		/// @brief Releases resources associated with the loaded world.
		void ReleaseWorldResources();

	public:
		/// @brief Returns the premade used by this resource manager.
		/// @param key Lookup key identifying the stored entry.
		/// @return Borrowed access to the premade.
		FTPremade* GetPremade(const char* key);

		/// @brief Returns the premades used by this resource manager.
		/// @return Borrowed access to the premades.
		Common::ResourcePack<FTPremade>* GetPremades();

	private:
		Common::ResourcePack<FTPremade>* mPremades;

#ifdef FOXTROT_EDITOR
	public:
		void LoadAllResourcesInAsset(Common::FTDS::String* dir);
		void EditorUIUpdate();

#endif // FOXTROT_EDITOR
	};

	extern "C"
	{
		/// @brief Returns the premade used by this service.
		/// @param key Lookup key identifying the stored entry.
		/// @return Borrowed access to the premade.
		CORE_API FTPremade* GetPremade(const char* key);
	}
} // namespace Core