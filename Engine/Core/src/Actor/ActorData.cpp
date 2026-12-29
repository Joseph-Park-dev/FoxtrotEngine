#include "Actor/ActorData.h"

#include <chrono>
#include <cstring>
#include <fstream>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include "Actor/ActorGroup.h"
#include "Actor/IActor.h"
#include "FileSystem/FileIOHelper.h"
#include "FileSystem/DLLPath.h"
#include "FileSystem/GraphicsPluginId.h"
#include "Actor/Transform.h"
#include "Factory/IComponentFactory.h"
#include "FTDS/Static/HashMap.h"
#include "Debugging/DebugFuncs.h"
#include "Manager/PluginManager.h"
#include "Manager/TagManager.h"

namespace
{
	constexpr const char* DLL_LIST = ".\\DLL List.ftconfig";

	using SetComponentFactoryFn = void(__cdecl*)(Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>&);

	/// @brief Resolves one loaded module and stores the component factories it exports.
	/// @param name Module name without the .dll extension.
	/// @param factories Receives one map per module that exports SetComponentFactory.
	void QueryComponentModule(
		const Common::FTDS::String& name,
		Common::FTDS::DynamicArray<Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>*>& factories)
	{
		if (name.IsEmpty())
			return;

		Common::FTDS::String fileName(name);
		fileName.Append(".dll");

		HMODULE module = GetModuleHandleA(fileName.C_Str());
		if (!module && Common::IsGraphicsPluginModuleName(name))
			module = GetModuleHandleA(Common::DLLPath::DX11);
		if (!module)
			return;

		auto setFactory = reinterpret_cast<SetComponentFactoryFn>(GetProcAddress(module, "SetComponentFactory"));
		if (!setFactory)
			return;

		Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>* entries =
			DBG_NEW Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>(32);
		setFactory(*entries);
		factories.PushBack(entries);
	}

	/// @brief Reads DLL List.ftconfig and caches each module's component factories.
	/// @param factories Receives one map per module that exports SetComponentFactory.
	void LoadImportedComponentFactories(
		Common::FTDS::DynamicArray<Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>*>& factories)
	{
		bool queriedGame = false;
		auto query		 = [&](const Common::FTDS::String& name) {
			if (name.Equal("Game") || name.Equal("Game.dll"))
				queriedGame = true;
			QueryComponentModule(name, factories);
		};

		std::ifstream dllList(DLL_LIST);
		if (!dllList.is_open())
			Common::Debug::LogError(__LINE__, __FILE__, "Failed to read DLL List.ftconfig");
		else
		{
			try
			{
				const std::streampos pos = dllList.tellg();
				Common::FTDS::String header;
				const bool read = Common::FileIOHelper::GetLine(dllList, header);
				dllList.clear();
				dllList.seekg(pos);
				// A file whose first line is not a pack header is rewound here, outside FileIOHelper.
				const bool packHeader = read && header.RFind("<") != -1;
				if (!packHeader)
				{
					dllList.clear();
					dllList.seekg(0, std::ios::beg);

					Common::FTDS::String line;
					while (dllList)
					{
						line.Clear();
						if (!Common::FileIOHelper::GetLine(dllList, line))
						{
							if (dllList.eof() || dllList.fail())
								break;
							continue;
						}
						query(line);
					}
				}
				else
				{
					Common::FTDS::String pack("DLL List");
					std::pair<size_t, Common::FTDS::String> opened = Common::FileIOHelper::BeginDataPackLoad(dllList, pack);
					Common::FTDS::String dll;
					Common::FTDS::String key("DLL");
					for (size_t i = 0; i < opened.first; ++i)
					{
						Common::FileIOHelper::LoadBasicString(dllList, key, dll);
						query(dll);
						dll.Clear();
					}
				}
				Common::FileIOHelper::EndBufferedLoad(dllList);
			}
			catch (...)
			{
				queriedGame = false;
				Common::FileIOHelper::EndBufferedLoad(dllList);
				Common::Debug::LogError(__LINE__, __FILE__, "Failed to read DLL List.ftconfig");
			}
		}

		// Game behaviors live in Game.dll even when the DLL list omits that entry.
		if (!queriedGame)
		{
			Common::FTDS::String game("Game");
			QueryComponentModule(game, factories);
		}
	}

	/// @brief Consumes an Actor Properties pack header when that header is still the next line.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	void ConsumeActorPropertiesHeader(std::ifstream& ifs)
	{
		const std::streampos pos = ifs.tellg();
		if (!ifs || pos == std::streampos(-1))
			return;

		Common::FTDS::String line;
		const bool			 read = Common::FileIOHelper::GetLine(ifs, line);
		ifs.clear();
		ifs.seekg(pos);
		if (!read || !line.Contains(Common::ChunkKey::ACTOR_PROPERTIES))
			return;

		Common::FTDS::String properties(Common::ChunkKey::ACTOR_PROPERTIES);
		Common::FileIOHelper::BeginDataPackLoad(ifs, properties);
	}
} // namespace

namespace Common
{
	/// @brief Registers an actor in this actor's child collection.
	/// @param child Child actor to attach or detach.
	void Common::ActorData::AddChild(Common::IActor* child)
	{
		if (!child || !Children)
			return;
		if (Children->Find(child) != -1)
			return;

		// SetParent calls AddChild after the parent pointer is stored.
		if (child->GetParent() != Owner)
		{
			child->SetParent(Owner);
			return;
		}

		Children->PushBack(child);
	}

	/// @brief Detaches an actor from this actor's child collection.
	/// @param child Child actor to attach or detach.
	void Common::ActorData::RemoveChild(Common::IActor* child)
	{
		int pos = Children->Find(child);
		if (pos == -1)
			return;

		Children->Erase(pos);

		// if (child->GetParent()->GetParent())
		//	child->SetParent(child->GetParent()->GetParent());
	}

	/// @brief Removes the specified component from the actor's component collection.
	/// @param comp Component instance associated with the actor or plugin.
	void Common::ActorData::RemoveComponent(Common::IComponent* comp)
	{
		int pos = Components->Find(comp);
		if (pos == -1)
			return;

		delete comp;
		comp = nullptr;
		Components->Erase(pos);
	}

	/// @brief Removes all components associated with the actor.
	void Common::ActorData::RemoveAllComponents()
	{
		for (auto comp = Components->Begin(); comp != Components->End(); ++comp)
			delete *comp;
		Components->Clear();
	}

	/// @brief Copies spatial state from the source actor into this actor's transform.
	/// @param actor Actor participating in this operation.
	void Common::ActorData::CopyTransformFrom(Common::IActor* actor)
	{
		actor->GetTransform()->CloneTo(Transform);
	}

	/// @brief Clones the source actor's components for this actor.
	/// @param actor Actor participating in this operation.
	void Common::ActorData::CopyComponentsFrom(Common::IActor* actor)
	{
		if (!actor || !Owner || !Components)
			return;

		// Snapshot first. CloneTo appends to the destination, and a shared list would be
		// invalidated or extended while this loop is still reading it.
		Common::FTDS::DynamicArray<IComponent*> snapshot;
		Common::FTDS::DynamicArray<IComponent*>* compsToCopy = actor->GetComponents();
		if (compsToCopy)
		{
			const size_t count = compsToCopy->GetSize();
			if (0 < count)
				snapshot.Reserve(count);
			for (size_t i = 0; i < count; ++i)
			{
				IComponent* component = compsToCopy->At(i);
				if (!component || Core::IsComponentRenderingSuspended(component))
					continue;
				snapshot.PushBack(component);
			}
		}

		if (actor != Owner)
			this->RemoveAllComponents();

		for (size_t i = 0; i < snapshot.GetSize(); ++i)
		{
			IComponent* component = snapshot.At(i);
			if (component)
				component->CloneTo(Owner);
		}
	}

	/// @brief Associates the source actor's children with this editor or runtime actor.
	/// @param actor Actor participating in this operation.
	void Common::ActorData::RefChildObjectFrom(Common::IActor* actor)
	{
		if (actor->GetChildActors()->GetSize() < 1)
			return;

		actor->GetChildActors()->IterateArray([&](Common::IActor* child) {
			this->AddChild(child);
		});
	}

	/// @brief Returns the name used by this actor data.
	/// @return Current name.
	Common::FTDS::String Common::ActorData::GetName()
	{
		return Name;
	}

	/// @brief Returns the name ref used by this actor data.
	/// @return Borrowed access to the name ref.
	/// @note Changes through the returned reference affect this object's stored state.
	Common::FTDS::String& Common::ActorData::GetNameRef()
	{
		return Name;
	}

	/// @brief Returns the id used by this actor data.
	/// @return Current id.
	const int Common::ActorData::GetID() const
	{
		return ID;
	}

	/// @brief Returns the is active used by this actor data.
	/// @return Current value of the is active flag.
	const bool Common::ActorData::GetIsActive() const
	{
		return IsActive;
	}

	/// @brief Returns the is active ref used by this actor data.
	/// @return Current value of the is active ref flag.
	bool& Common::ActorData::GetIsActiveRef()
	{
		return IsActive;
	}

	/// @brief Returns the transform used by this actor data.
	/// @return Borrowed access to the transform.
	Core::Transform* Common::ActorData::GetTransform() const
	{
		return Transform;
	}

	/// @brief Returns the parent used by this actor data.
	/// @return Borrowed access to the parent.
	Common::IActor* Common::ActorData::GetParent() const
	{
		return Parent;
	}

	/// @brief Returns the components used by this actor data.
	/// @return Borrowed access to the components.
	Common::FTDS::DynamicArray<IComponent*>* Common::ActorData::GetComponents()
	{
		return Components;
	}

	/// @brief Returns the child actors used by this actor data.
	/// @return Borrowed access to the child actors.
	Common::FTDS::DynamicArray<Common::IActor*>* Common::ActorData::GetChildActors()
	{
		return Children;
	}

	/// @brief Returns the draw order used by this actor data.
	/// @return Current draw order.
	const int Common::ActorData::GetDrawOrder() const
	{
		return DrawOrder;
	}

	Common::ActorGroup Common::ActorData::GetActorGroup() const
	{
		return ActorGroup;
	}

	Common::ActorGroup& Common::ActorData::GetActorGroupRef()
	{
		return ActorGroup;
	}

	Common::ActorGroup* Common::ActorData::GetActorGroupPtr()
	{
		return &ActorGroup;
	}

	void Common::ActorData::SyncActorGroupFromTag()
	{
		const char* tagName = Core::TagManager::GetInstance()->GetTagName(Tag);
		if (tagName && tagName[0])
			ActorGroup = ActorGroupUtil::GetActorGroup(Common::FTDS::String(tagName));
		else
			ActorGroup = ActorGroup::DEFAULT;
	}

	/// @brief Updates the name used by subsequent operations.
	/// @param name Replacement name.
	void Common::ActorData::SetName(Common::FTDS::String&& name)
	{
		Name.Assign(name);
	}

	/// @brief Updates the is active used by subsequent operations.
	/// @param isActive Replacement is active.
	void Common::ActorData::SetIsActive(bool isActive)
	{
		IsActive = isActive;
	}

	void Common::ActorData::SetActorGroup(Common::ActorGroup group)
	{
		ActorGroup = group;
		const char* name = ActorGroupUtil::GetActorGroupStr(group);
		if (!name || !name[0] || std::strcmp(name, "NOT_ASSIGNED") == 0)
			return;

		const int tagIdx = Core::TagManager::GetInstance()->EnsureTag(name);
		Tag				   = 0 <= tagIdx ? tagIdx : Common::DefaultVal::TAG;
	}

	/// @brief Updates the state used by subsequent operations.
	/// @param state Replacement state.
	void Common::ActorData::SetState(ActorState state)
	{
		State = state;
	}

	/// @brief Updates the parent used by subsequent operations.
	/// @param parent Replacement parent.
	void Common::ActorData::SetParent(Common::IActor* parent)
	{
		Parent = parent;
	}

	/// @brief Updates the transform used by subsequent operations.
	/// @param transform Replacement transform.
	void Common::ActorData::SetTransform(Core::Transform* transform)
	{
		Transform = transform;
	}

	/// @brief Updates the components used by subsequent operations.
	/// @param components Replacement components.
	void Common::ActorData::SetComponents(Common::FTDS::DynamicArray<IComponent*>* components)
	{
		Components = components;
	}

	/// @brief Updates the child actors used by subsequent operations.
	/// @param children Replacement child actors.
	void Common::ActorData::SetChildActors(Common::FTDS::DynamicArray<Common::IActor*>* children)
	{
		Children = children;
	}

	/// @brief Updates the draw order used by subsequent operations.
	/// @param order Replacement draw order.
	void Common::ActorData::SetDrawOrder(int order)
	{
		DrawOrder = order;
	}

	/// @brief Compares the actor's stored name with the supplied name.
	/// @param name Name used to identify the requested object or interface.
	/// @return True when the compared values match; otherwise false.
	bool Common::ActorData::HasName(Common::FTDS::String&& name)
	{
		return Name.Equal(name.C_Str());
	}

	/// @brief Compares the actor's stored name with the supplied name.
	/// @param name Name used to identify the requested object or interface.
	/// @return True when the compared values match; otherwise false.
	bool Common::ActorData::HasName(const char* name)
	{
		return Name.Equal(name);
	}

	/// @brief Tests whether the actor state requests deferred destruction.
	/// @return True when the actor state requests deferred destruction; otherwise false.
	bool Common::ActorData::IsDead()
	{
		return State == ActorState::DEAD;
	}

	/// @brief Serializes this object's persistent properties to a .chunk stream.
	/// @param ofs Output stream receiving the serialized data.
	/// @note Writes to the supplied stream at its current position.
	void Common::ActorData::SaveProperties(std::ofstream& ofs)
	{
		Common::FileIOHelper::BeginDataPackSave(ofs, ChunkKey::ACTOR_PROPERTIES);

		Common::FileIOHelper::SaveString(ofs, ChunkKey::NAME, Name);
		Common::FileIOHelper::SaveInt(ofs, ChunkKey::ID::ID, ID);
		Transform->SaveProperties(ofs);
		Common::FileIOHelper::SaveInt(ofs, ChunkKey::DRAW_ORDER, DrawOrder);
		const char* tagName = Core::TagManager::GetInstance()->GetTagName(Tag);
		if (tagName)
			Common::FileIOHelper::SaveString(ofs, ChunkKey::TAG, tagName);
		else
			Common::FileIOHelper::SaveString(ofs, ChunkKey::TAG, "Default");
		Common::FileIOHelper::SaveBool(ofs, ChunkKey::STATE, IsActive);

		if (Parent)
			Common::FileIOHelper::SaveInt(ofs, ChunkKey::PARENT, Parent->GetID());
		else
			Common::FileIOHelper::SaveString(ofs, ChunkKey::PARENT, Common::ChunkKey::NullVal::NULL_OBJECT);

		Common::FileIOHelper::BeginDataPackSave(ofs, ChunkKey::CHILD);

		if (0 < Children->GetSize())
		{
			for (size_t i = 0; i < Children->GetSize(); ++i)
				Common::FileIOHelper::SaveInt(ofs, std::to_string(i).c_str(), Children->At(i)->GetID());
		}

		Common::FileIOHelper::EndDataPackSave(ofs, ChunkKey::CHILD);

		// Changing the call location of Transform is NOT recommended
		// Nested .chunk DataPack has unknown problem.
		Common::FileIOHelper::EndDataPackSave(ofs, ChunkKey::ACTOR_PROPERTIES);
	}

	/// @brief Serializes the actor's attached components to the .chunk stream.
	/// @param ofs Output stream receiving the serialized data.
	void Common::ActorData::SaveComponents(std::ofstream& ofs)
	{
		size_t count = Components->GetSize();
		Common::FileIOHelper::BeginDataPackSave(ofs, ChunkKey::COMPONENTS);
		for (size_t i = 0; i < count; ++i)
		{
			Common::IComponent* component = Components->At(i);
			if (!component || Core::IsComponentRenderingSuspended(component))
				continue;
			const char*			 rawName = component->GetName();
			Common::FTDS::String name	 = rawName ? rawName : "";
			// Runtime-only. The tree is rebuilt by the owning game script and has no chunk keys.
			if (name.Equal("BehaviorTree"))
				continue;
			Common::FileIOHelper::BeginDataPackSave(ofs, name);
			component->SaveProperties(ofs);
			Common::FileIOHelper::EndDataPackSave(ofs, name);
		}
		Core::AppendReloadedComponentSaves(Owner);
		Common::FileIOHelper::EndDataPackSave(ofs, ChunkKey::COMPONENTS);
	}

	/// @brief Restores this object's persistent properties from a .chunk stream.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @note Advances the stream position and updates the destination state.
	void Common::ActorData::LoadProperties(std::ifstream& ifs)
	{
		ConsumeActorPropertiesHeader(ifs);

		// Transform is a child pack. Reading it before the sibling fields still
		// assigns each saved value, because those fields are consumed by key.
		Transform->LoadProperties(ifs);

		Common::FileIOHelper::LoadBool(ifs, ChunkKey::STATE, IsActive);

		Common::FTDS::String legacyActorGroupStr;
		Common::FileIOHelper::LoadBasicString(ifs, ChunkKey::ACTOR_GROUP_LEGACY, legacyActorGroupStr);

		Common::FileIOHelper::LoadInt(ifs, ChunkKey::DRAW_ORDER, DrawOrder);
		Common::FileIOHelper::LoadInt(ifs, ChunkKey::ID::ID, ID);
		Common::FileIOHelper::LoadBasicString(ifs, ChunkKey::NAME, Name);

		Common::FTDS::String tagStr;
		Common::FileIOHelper::LoadBasicString(ifs, ChunkKey::TAG, tagStr);
		if (!tagStr.IsEmpty())
		{
			const int tagIdx = Core::TagManager::GetInstance()->HashTag(tagStr.C_Str());
			Tag			 = 0 <= tagIdx ? tagIdx : Common::DefaultVal::TAG;
		}
		else if (!legacyActorGroupStr.IsEmpty())
		{
			const char* legacy = legacyActorGroupStr.C_Str();
			if (legacy && legacy[0] && strcmp(legacy, "DEFAULT") != 0 && strcmp(legacy, "NOT_ASSIGNED") != 0)
			{
				const int tagIdx = Core::TagManager::GetInstance()->EnsureTag(legacy);
				Tag				 = 0 <= tagIdx ? tagIdx : Common::DefaultVal::TAG;
			}
		}

		SyncActorGroupFromTag();
	}

	/// @brief Restores actor components through the available plugin factories.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	void Common::ActorData::LoadComponents(std::ifstream& ifs)
	{
		Common::FTDS::DynamicArray<Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>*> factories;
		LoadImportedComponentFactories(factories);

		Common::FTDS::String components(ChunkKey::COMPONENTS);
		std::pair<size_t, Common::FTDS::String> pack = Common::FileIOHelper::BeginDataPackLoad(ifs, components);
		Components->Reserve(pack.first);

		// #region agent log
		{
			const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::system_clock::now().time_since_epoch()).count();
			std::ofstream dbg(R"(F:\2026_01\FoxtrotEngine\.cursor\debug-588014.log)", std::ios::app);
			if (dbg)
			{
				dbg << "{\"sessionId\":\"588014\",\"hypothesisId\":\"E\",\"location\":\"ActorData.cpp:LoadComponents\","
					   "\"message\":\"before_copy_children\",\"data\":{\"compPackCount\":"
					<< pack.first << ",\"packName\":\"" << pack.second.C_Str() << "\"},\"timestamp\":" << ms << "}\n";
			}
		}
		// #endregion
		Common::FTDS::DynamicArray<Common::FTDS::String> names;
		Common::FileIOHelper::CopyChildDataPackNames(ifs, names);
		for (size_t i = 0; i < names.GetSize(); ++i)
		{
			std::pair<size_t, Common::FTDS::String> compPack = Common::FileIOHelper::BeginDataPackLoad(ifs, names.At(i));

			ComponentFactoryEntry createComponent = nullptr;
			for (size_t moduleIndex = 0; moduleIndex < factories.GetSize(); ++moduleIndex)
			{
				Common::FTDS::Record<Common::FTDS::String, ComponentFactoryEntry>* record = factories.At(moduleIndex)->At(compPack.second);
				if (!record || !record->Value())
					continue;
				createComponent = record->Value();
				break;
			}

			if (!createComponent)
			{
				Common::Debug::LogError(__LINE__, __FILE__, compPack.second.C_Str());
				Common::FileIOHelper::DiscardOpenBufferedPack(ifs);
				continue;
			}

			Common::IComponent* component = createComponent(Owner);
			if (component)
				component->LoadProperties(ifs);
		}

		if (pack.first == 0)
			Common::FileIOHelper::DiscardOpenBufferedPack(ifs);

		for (size_t i = 0; i < factories.GetSize(); ++i)
			delete factories.At(i);
	}
} // namespace Common
