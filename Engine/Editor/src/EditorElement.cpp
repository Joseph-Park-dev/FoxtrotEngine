// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "EditorElement.h"

#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui/imgui.h>
#include <imgui/backends/imgui_impl_dx11.h>
#include <imgui/backends/imgui_impl_win32.h>

#include "EditorLayer.h"
#include "EditorScene.h"
#include "EditorSceneManager.h"
#include "ChunkLoader.h"
#include "CommandHistory.h"
#include "Command.h"
#include "Component/IEditorComponent.h"
#include "EditorUtils.h"
#include "Actor/EditorTransform.h"

#include "InputSystem/IInputDevice.h"
#include "Manager/ResourceManager.h"
#include "ComponentRegistry.h"
#include "FileSystem/ChunkLoader.h"
#include "Actor/Transform.h"
#include "Manager/TagManager.h"
#include "Actor/IActor.h"
#include "Actor/ActorData.h"
#include "Component/IComponent.h"
#include "ResourceSystem/FTPremade.h"

#include "FTDS/Static/FTString.h"

namespace Editor
{
	void EditorElement::UpdateUI(bool isPremade)
	{
		if (mIsFocused)
		{
			ImGui::BeginChild(GetName().C_Str());
			if (ImGui::BeginTabBar("MyTabBar", ImGuiTabBarFlags_None))
			{
				if (ImGui::BeginTabItem("Basic Data"))
				{
					UpdateActorName();
					UpdateDrawOrder();
					UpdateActorTag();
					CommandHistory::GetInstance()->UpdateBoolValue("Is Active", GetIsActiveRef());
					UpdateTransformUI();

					ImGui::EndTabItem();
				}
				if (ImGui::BeginTabItem("Components"))
				{
					UpdateComponentsUI();
					ImGui::EndTabItem();
				}
				if (!isPremade)
					UpdateMakePremade();

				ImGui::EndTabBar();
			}
			ImGui::EndChild();
		}
	}

	const bool EditorElement::GetIsFocused() const
	{
		return mIsFocused;
	}

	const size_t EditorElement::GetHierarchyLevel() const
	{
		return mHierarchyLevel;
	}

	const bool EditorElement::GetIsDisplayed() const
	{
		return mIsDisplayed;
	}

	void EditorElement::SetIsFocused(bool isFocused)
	{
		mIsFocused = isFocused;
	}

	void EditorElement::SetHierarchyLevel(size_t lv)
	{
		mHierarchyLevel = lv;
	}

	void EditorElement::SetIsDisplayed(bool isDisplayed)
	{
		mIsDisplayed = isDisplayed;
	}

	void EditorElement::Initialize()
	{
		EditorElement* buf	 = this;
		size_t		   level = 0;
		while (buf)
		{
			if (!buf->GetParent()) // No parent Actors.
				break;
			buf = dynamic_cast<EditorElement*>(buf->GetParent());
			++level;
		}
		mHierarchyLevel = level;
	}

	EditorElement::EditorElement(int id)
		: mData(DBG_NEW Common::ActorData)
		, mIsFocused(false)
		, mHierarchyLevel(0)
		, mIsDisplayed(false)
	{
		mData->Owner = this;
		mData->Name		  = "New Empty Actor";
		mData->ID		  = id;
		mData->State	  = Core::ActorState::ALIVE;
		mData->IsActive	  = true;
		mData->Transform  = DBG_NEW	 Core::Transform(this);
		mData->Components = DBG_NEW Common::FTDS::DynamicArray<Core::IComponent*>;
		mData->Parent	  = nullptr;
		mData->Children	  = DBG_NEW Common::FTDS::DynamicArray<Core::IActor*>;
		mData->DrawOrder  = 0;
		mData->Tag		  = Common::DefaultVal::TAG;

		SwitchTransformToEditor();
		mOwner = EditorSceneManager::GetInstance()->GetEditorScene();
	}

	EditorElement::EditorElement(Core::IActor* actor, int id)
		: mData(DBG_NEW Common::ActorData)
		, mIsFocused(false)
		, mHierarchyLevel(0)
		, mIsDisplayed(false)
	{
		mData->Owner = this;
		mData->Name = "New Copied Actor";
		mData->ID	= id;
		mData->State	  = Core::ActorState::ALIVE;
		mData->IsActive	  = true;
		mData->Transform  = DBG_NEW	 Core::Transform(this);
		mData->Components = DBG_NEW Common::FTDS::DynamicArray<Core::IComponent*>;
		SetParent(actor->GetParent());
		mData->Children	 = DBG_NEW Common::FTDS::DynamicArray<Core::IActor*>;
		mData->DrawOrder = actor->GetData()->DrawOrder;
		mData->Tag		 = actor->GetTag();

		mData->Name.Assign(actor->GetNameRef());

		CopyChildObjectFrom(actor);
		CopyTransformFrom(actor);
		CopyComponentsFrom(actor);

		SwitchTransformToEditor();
		mOwner = EditorSceneManager::GetInstance()->GetEditorScene();
	}

	EditorElement::EditorElement(Core::IActor* actor, int id, bool deepCpyChild)
		: mData(DBG_NEW Common::ActorData)
		, mIsFocused(false)
		, mHierarchyLevel(0)
		, mIsDisplayed(false)
	{
		mData->Owner = this;
		mData->Name = "New Copied Actor";
		mData->ID	= id;
		mData->State	  = Core::ActorState::ALIVE;
		mData->IsActive	  = true;
		mData->Transform  = DBG_NEW	 Core::Transform(this);
		mData->Components = DBG_NEW Common::FTDS::DynamicArray<Core::IComponent*>;
		mData->Children	  = DBG_NEW Common::FTDS::DynamicArray<Core::IActor*>;
		// Keep the load placeholder. ChunkLoader replaces it with the live parent.
		mData->Parent	 = actor->GetParent();
		mData->DrawOrder = actor->GetData()->DrawOrder;
		mData->Tag		 = actor->GetTag();

		mData->Name.Assign(actor->GetNameRef());

		if (deepCpyChild)
			CopyChildObjectFrom(actor);
		else
			RefChildObjectFrom(actor);

		CopyTransformFrom(actor);
		CopyComponentsFrom(actor);

		SwitchTransformToEditor();
		mOwner = EditorSceneManager::GetInstance()->GetEditorScene();
	}

	EditorElement::EditorElement(Core::FTPremade* premade, int id)
		: EditorElement(reinterpret_cast<Core::IActor*>(premade->GetOrigin()), id)
	{
		SwitchTransformToEditor();
		mOwner = EditorSceneManager::GetInstance()->GetEditorScene();
	}

	void EditorElement::AddChild(IActor* child)
	{
		mData->AddChild(child);
	}

	void EditorElement::RemoveChild(IActor* child)
	{
		mData->RemoveChild(child);
	}

	void EditorElement::RemoveComponent(Core::IComponent* component)
	{
		mData->RemoveComponent(component);
	}

	void EditorElement::RemoveAllComponents()
	{
		mData->RemoveAllComponents();
	}

	void EditorElement::CopyTransformFrom(IActor* actor)
	{
		mData->CopyTransformFrom(actor);
	}

	void EditorElement::CopyComponentsFrom(IActor* actor)
	{
		mData->CopyComponentsFrom(actor);
	}

	void EditorElement::CopyChildObjectFrom(IActor* actor)
	{
		mData->CopyChildObjectFrom<EditorElement>(actor);
	}

	void EditorElement::RefChildObjectFrom(IActor* actor)
	{
		mData->RefChildObjectFrom(actor);
	}

	Common::ActorData* EditorElement::GetData()
	{
		return mData;
	}

	Common::ActorGroup EditorElement::GetActorGroup() const
	{
		return mData->GetActorGroup();
	}

	Common::ActorGroup& EditorElement::GetActorGroupRef()
	{
		return mData->GetActorGroupRef();
	}

	Common::ActorGroup* EditorElement::GetActorGroupPtr()
	{
		return mData->GetActorGroupPtr();
	}

	Common::FTDS::String EditorElement::GetName()
	{
		return mData->Name;
	}

	Common::FTDS::String& EditorElement::GetNameRef()
	{
		return mData->Name;
	}

	const int EditorElement::GetID() const
	{
		return mData->ID;
	}

	const bool& EditorElement::GetIsActive() const
	{
		return mData->IsActive;
	}

	bool& EditorElement::GetIsActiveRef()
	{
		return mData->IsActive;
	}

	Core::Transform* EditorElement::GetTransform() const
	{
		return mData->Transform;
	}

	Editor::EditorElement* EditorElement::GetParent() const
	{
		return reinterpret_cast<EditorElement*>(mData->Parent);
	}

	Common::FTDS::DynamicArray<Core::IComponent*>* EditorElement::GetComponents()
	{
		return mData->Components;
	}

	Common::FTDS::DynamicArray<Core::IActor*>* EditorElement::GetChildActors()
	{
		return mData->Children;
	}

	const int& EditorElement::GetDrawOrder() const
	{
		return mData->DrawOrder;
	}

	void EditorElement::SetName(Common::FTDS::String&& name)
	{
		mData->Name.Assign(name);
	}

	void EditorElement::SetIsActive(bool isActive)
	{
		mData->IsActive = isActive;
	}

	void EditorElement::SetActorGroup(Common::ActorGroup group)
	{
		mData->SetActorGroup(group);
	}

	void EditorElement::SetState(Core::ActorState state)
	{
		mData->State = state;
	}

	void EditorElement::SetParent(IActor* parent)
	{
		if (mData->Parent == parent)
			return;

		if (mData->Parent)
			mData->Parent->RemoveChild(this);

		mData->Parent = parent;
		if (parent)
			parent->AddChild(this);
	}

	void EditorElement::SetTransform(Core::Transform* transform)
	{
		mData->Transform = transform;
	}

	void EditorElement::SetComponents(Common::FTDS::DynamicArray<Core::IComponent*>* components)
	{
		mData->Components = components;
	}

	void EditorElement::SetChildActors(Common::FTDS::DynamicArray<IActor*>* children)
	{
		mData->Children = children;
	}

	void EditorElement::SetDrawOrder(int order)
	{
		mData->DrawOrder = order;
	}

	bool EditorElement::HasName(Common::FTDS::String&& name)
	{
		return mData->Name.Equal(name.C_Str());
	}

	bool EditorElement::HasName(const char* name)
	{
		return Common::FTDS::StringEqual(mData->Name.C_Str(), name);
	}

	bool EditorElement::IsDead()
	{
		return mData->State == Core::ActorState::DEAD;
	}

	void EditorElement::UpdateActorName()
	{
		CommandHistory::GetInstance()->UpdateStringValue("Actor Name", GetNameRef());
	}

	void EditorElement::UpdateActorTag()
	{
		Core::TagManager* tags = Core::TagManager::GetInstance();
		const char*		  preview =
			tags->GetTagName(GetTag()) ? tags->GetTagName(GetTag()) : "Default";

		if (ImGui::BeginCombo("Tag", preview))
		{
			const size_t count = tags->GetTagCount();
			for (size_t n = 0; n < count; ++n)
			{
				const char* label = tags->GetTagName(static_cast<int>(n));
				if (!label)
					continue;

				const bool selected = static_cast<int>(n) == GetTag();
				if (ImGui::Selectable(label, selected))
				{
					Editor::ActorTagEditCommand* command = DBG_NEW Editor::ActorTagEditCommand(GetTagRef());
					command->SetNextVal(static_cast<int>(n));
					GetTagRef() = static_cast<int>(n);
					mData->SyncActorGroupFromTag();
				}
			}
			ImGui::EndCombo();
		}
	}

	void EditorElement::UpdateDrawOrder()
	{
		int i = GetDrawOrder();
		ImGui::InputInt("Draw Order", &i);
		SetDrawOrder(i);
	}

	void EditorElement::UpdateTransformUI()
	{
		EditorTransform* transform = static_cast<EditorTransform*>(GetTransform());
		if (!transform)
			return;
		transform->UpdateUI();
	}

	void EditorElement::UpdateComponentsUI()
	{
		if (ImGui::BeginChild(GetName().C_Str()))
		{
			size_t count = 0;
			for (auto iter = GetComponents()->Begin(); iter != GetComponents()->End(); ++iter)
			{
				if (GetComponents()->IsEmpty())
					break;
				if (*iter)
				{
					Common::FTDS::String name(std::to_string(count).c_str());
					name.Append(" ");
					name.Append((*iter)->GetName());

					if (ImGui::TreeNode(name.C_Str()))
					{
						(*iter)->EditorUIUpdate();
						if (ImGui::SmallButton("Delete"))
							RemoveComponent(*iter);
						ImGui::TreePop();
					}
					++count;
				}
			}
			if (Editor::ButtonCenteredOnLine("Add Component"))
				ImGui::OpenPopup("CompSelectPopUp");
			DisplayCompSelectionPopup();

			ImGui::EndChild();
		}
	}

	void EditorElement::DisplayCompSelectionPopup()
	{
		if (ImGui::BeginPopup("CompSelectPopUp"))
		{
			if (ImGui::IsWindowAppearing())
				EditorLayer::GetInstance()->RefreshGameBehaviors();

			ImGui::SeparatorText("Add Components");

			Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>& factories =
				ComponentRegistry::GetInstance()->GetComponentFactories();
			factories.IterateAllNodes([&](Common::FTDS::Record<Common::FTDS::String, ComponentFactoryEntry>* node) {
				if (!node || !node->Value())
					return;

				const char* name = node->Key().C_Str();
				if (!name || !name[0])
					return;

				if (ImGui::Selectable(name))
					node->Value()(this);
			});
			ImGui::EndPopup();
		}
	}

	void EditorElement::UpdateMakePremade()
	{
		if (Editor::ButtonCenteredOnLine("Make Premade"))
		{
			bool confirmed = false;
			EditorLayer::GetInstance()->SetInfoType(InfoType::PremadeIsCreated);
		}
	}
	void EditorElement::SwitchTransformToEditor()
	{
		Math::FTVector3 localPosition  = Math::FTVector3::Zero;
		Math::FTVector3 localScale	   = Math::FTVector3(1.f, 1.f, 1.f);
		Math::FTVector3 localRotation  = Math::FTVector3::Zero;
		Math::FTVector3 worldPosition  = Math::FTVector3::Zero;
		Math::FTVector3 worldScale	   = Math::FTVector3(1.f, 1.f, 1.f);
		Math::FTVector3 worldRotation  = Math::FTVector3::Zero;

		Core::Transform* current = GetTransform();
		if (current)
		{
			localPosition = current->GetLocalPosition();
			localScale	  = current->GetLocalScale();
			localRotation = current->GetLocalRotation();
			worldPosition = current->GetWorldPosition();
			worldScale	  = current->GetWorldScale();
			worldRotation = current->GetWorldRotation();
			delete current;
			mData->Transform = nullptr;
		}

		EditorTransform* editorTransform = DBG_NEW EditorTransform(this);
		editorTransform->SetLocalPosition(localPosition);
		editorTransform->SetLocalScale(localScale);
		editorTransform->SetLocalRotation(localRotation);
		if (!GetParent())
		{
			editorTransform->SetWorldPosition(worldPosition);
			editorTransform->SetWorldScale(worldScale);
			editorTransform->SetWorldRotation(worldRotation);
		}
		SetTransform(editorTransform);
	}

	EditorElement::~EditorElement()
	{
		if (!mData)
			return;

		Common::FTDS::DynamicArray<Common::IActor*>* sceneActors = mOwner ? mOwner->Actors() : nullptr;

		if (mData->Parent)
		{
			if (!sceneActors || sceneActors->Find(mData->Parent) != -1)
				mData->Parent->RemoveChild(this);
			mData->Parent = nullptr;
		}

		if (mData->Children)
		{
			for (size_t i = mData->Children->GetSize(); 0 < i; --i)
			{
				Common::IActor* child = mData->Children->At(i - 1);
				if (!child)
					continue;

				const bool sceneOwnsChild = sceneActors && sceneActors->Find(child) != -1;
				if (sceneOwnsChild)
				{
					child->SetParent(nullptr);
					int pos = mData->Children->Find(child);
					if (pos != -1)
						mData->Children->Erase(static_cast<size_t>(pos));
					continue;
				}

				// This actor owns the child. Clear the back-pointer before ~ActorData deletes it.
				if (Common::ActorData* childData = child->GetData())
					childData->Parent = nullptr;
			}
		}

		delete mData;
		mData = nullptr;
	}

	EditorElement* CreateEditorElementFromActor(Core::IActor* actor, int id)
	{
		return DBG_NEW EditorElement(actor, id);
	}
} // namespace Editor
namespace Editor {
void EditorElement::SaveProperties(std::ofstream& out) { mData->SaveProperties(out); }
void EditorElement::SaveComponents(std::ofstream& out) { mData->SaveComponents(out); }
void EditorElement::LoadProperties(std::ifstream& in) { mData->LoadProperties(in); }
void EditorElement::LoadComponents(std::ifstream& in) { mData->LoadComponents(in); }

const int& EditorElement::GetTag() const
{
	return mData->Tag;
}

int& EditorElement::GetTagRef()
{
	return mData->Tag;
}

bool EditorElement::CompareTag(const char* tagName)
{
	return Core::TagManager::GetInstance()->CompareTag(mData->Tag, tagName);
}
}
