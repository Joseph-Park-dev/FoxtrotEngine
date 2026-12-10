// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "pch.h"
#include "Plugin/GenericDataPlugin.h"

#include <cstring>
#include <fstream>

#include "FTCSV.h"
#include "FTJSON.h"
#include "FTText.h"
#include "Factory/IFTResourceFactory.h"
#include "Foxtrot/Core/ModuleApi.h"
#include "GenericData/GenericDataChunkRouting.h"
#include "GenericData/ResourceManager.h"
#include "Plugin/GenericDataExports.h"
#include "Debugging/DebugMemAlloc.h"
#include "Plugin/IPlugin.h"

#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#ifdef FOXTROT_EDITOR
	#include "FileSystem/DLLPath.h"
	#include "Plugin/IEditorResourceService.h"
	#include "Renderer/IRenderer.h"
#endif

namespace GenericData
{
#ifdef FOXTROT_EDITOR
	class GenericDataEditorResourceService final : public Core::IEditorResourceService
	{
	public:
		bool LoadDefaultResources(const char*, Renderer::IRenderer*) noexcept override
		{
			return true;
		}

		bool LoadAllResourcesInAsset(const char* assetDirectory, Renderer::IRenderer*) noexcept override
		{
			if (!assetDirectory || !*assetDirectory)
				return false;
			Common::FTDS::String directory(assetDirectory);
			ResourceManager::GetInstance()->LoadAllResourcesInAsset(&directory);
			return true;
		}

		void DisplayLoadedResources() override
		{
			using DrawFn = void (*)();
			static DrawFn draw = nullptr;
			if (!draw)
			{
				HMODULE editor = GetModuleHandleA(Common::DLLPath::EDITOR);
				draw		   = reinterpret_cast<DrawFn>(GetProcAddress(editor, "Editor_DrawGenericDataResources"));
			}
			if (draw)
				draw();
		}

		void SaveReferencedResources(std::ofstream& ofs) override
		{
			GenericData::SaveReferencedResources(ofs);
		}

		void LoadReferencedResources(std::ifstream& ifs) override
		{
			HMODULE self = GetModuleHandleA(Common::DLLPath::GENERIC_DATA);
			GenericData::LoadReferencedResources(ifs, self);
		}
	};
#endif

	class GenericDataPlugin : public Common::IPlugin
	{
	public:
		const char* GetName() override { return "GenericData"; }
		void*		QueryInterface(const char* name) noexcept override;
		void		RegisterComponent(Common::IComponent*) override {}
		void		SaveProperties(std::ofstream& ofs) override { (void)ofs; }
		void		LoadProperties(std::ifstream& ifs) override { LoadResourceData(ifs); }
		void		Initialize() override;
		void		InitializeComponents() override {}
		void		Setup() override {}
		void		ProcessInput() override {}
		void		Update(float) override {}
		void		LateUpdate(float) override {}
		void		Render() override {}
		void		ProcessEvent() override {}
		void		ShutDown() override;

		explicit GenericDataPlugin(const char* name);
		~GenericDataPlugin() override;

		static GenericDataPlugin* GetInstance();

	protected:
		void LoadManagerData(std::ifstream& ifs) override { (void)ifs; }
		void LoadResourceData(std::ifstream& ifs) override { (void)ifs; }

	private:
#ifdef FOXTROT_EDITOR
		GenericDataEditorResourceService* mEditorResources = nullptr;
#endif
		static GenericDataPlugin* mInstance;
	};

	GenericDataPlugin* GenericDataPlugin::mInstance = nullptr;

	void* GenericDataPlugin::QueryInterface(const char* name) noexcept
	{
#ifdef FOXTROT_EDITOR
		if (name && std::strcmp(name, Core::IEditorResourceService::INTERFACE_NAME) == 0)
			return static_cast<Core::IEditorResourceService*>(mEditorResources);
#else
		(void)name;
#endif
		return nullptr;
	}

	void GenericDataPlugin::Initialize()
	{
#ifdef FOXTROT_EDITOR
		if (!mEditorResources)
			mEditorResources = DBG_NEW GenericDataEditorResourceService;
#endif
		(void)ResourceManager::GetInstance();
	}

	void GenericDataPlugin::ShutDown()
	{
		ResourceManager::Destroy();
	}

	GenericDataPlugin::GenericDataPlugin(const char* name)
	{
		(void)name;
		mInstance = this;
	}

	GenericDataPlugin::~GenericDataPlugin()
	{
		ShutDown();
#ifdef FOXTROT_EDITOR
		delete mEditorResources;
		mEditorResources = nullptr;
#endif
		if (mInstance == this)
			mInstance = nullptr;
	}

	GenericDataPlugin* GenericDataPlugin::GetInstance()
	{
		return mInstance;
	}
} // namespace GenericData

FT_EXPORT void SetResourceFactory(Common::FTDS::HashMap<Common::FTDS::String, ResourceFactoryEntry>& entries) noexcept
{
	entries.Insert(GenericData::FTCSV::GetName(), CreateRegisteredResource<GenericData::FTCSV>);
	entries.Insert(GenericData::FTJSON::GetName(), CreateRegisteredResource<GenericData::FTJSON>);
	entries.Insert(GenericData::FTText::GetName(), CreateRegisteredResource<GenericData::FTText>);
}

extern "C"
{
	GENERICDATA_API Common::IPlugin* CreatePlugin(const char* name)
	{
		return DBG_NEW GenericData::GenericDataPlugin(name);
	}

	GENERICDATA_API GenericData::FTCSV* GetCSV(const char* key)
	{
		return GenericData::ResourceManager::GetInstance()->GetCSV(key);
	}

	GENERICDATA_API GenericData::FTJSON* GetJSON(const char* key)
	{
		return GenericData::ResourceManager::GetInstance()->GetJSON(key);
	}

	GENERICDATA_API GenericData::FTText* GetText(const char* key)
	{
		return GenericData::ResourceManager::GetInstance()->GetText(key);
	}

	GENERICDATA_API Common::ResourcePack<GenericData::FTJSON>* GetJSONs()
	{
		return GenericData::ResourceManager::GetInstance()->GetJSONs();
	}

	GENERICDATA_API Common::ResourcePack<GenericData::FTText>* GetTexts()
	{
		return GenericData::ResourceManager::GetInstance()->GetTexts();
	}

	GENERICDATA_API Common::ResourcePack<GenericData::FTCSV>* GetCSVs()
	{
		return GenericData::ResourceManager::GetInstance()->GetCSVs();
	}
}