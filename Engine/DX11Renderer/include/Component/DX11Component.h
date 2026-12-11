#pragma once
#include "Core/InterfaceAliases.h"
#include "Component/IComponent.h"

#include "FTDS/Static/FTString.h"
#ifdef FOXTROT_EDITOR
	#include "Plugin/ICommandHistory.h"
#endif

namespace DX11
{
	/// @brief Registers a component for plugin-managed lifecycle processing.
	void RegisterOwnedComponent(Common::IComponent* comp);
	/// @brief Removes a component from plugin-managed lifecycle processing.
	void UnregisterOwnedComponent(Common::IComponent* comp);

	class Camera;
	class DX11Renderer;
	class DX11PSO;

	class DX11Component :
		public virtual Core::IComponent
	{
	public:
		/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
		virtual void Initialize() override = 0;
		/// @brief Updates the up used by subsequent operations.
		virtual void Setup() override = 0;
		/// @brief Dispatches input for the current frame to the relevant engine objects.
		/// @param inputDevice Device exposing the current frame's input state.
		virtual void ProcessInput(Core::IInputDevice* inputDevice) = 0;
		/// @brief Advances frame-dependent state using the current time step.
		/// @param deltaTime Elapsed frame time in seconds.
		virtual void Update(float deltaTime) = 0;
		/// @brief Runs the post-update lifecycle phase after ordinary frame updates.
		/// @param deltaTime Elapsed frame time in seconds.
		virtual void LateUpdate(float deltaTime) = 0;
		/// @brief Submits this object's graphics work for the current frame.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param camInst Camera supplying the view and projection for this draw.
		virtual void Render(Core::IRenderer* renderer, Core::ICamera* camInst) = 0;
		/// @brief Copies this object's state into the requested target or attaches its clone to the target actor.
		/// @param actor Actor participating in this operation.
		virtual void CloneTo(Core::IActor* actor) = 0;

	public:
		/// @brief Returns the name used by this d3 d11 component.
		/// @return Borrowed access to the name.
		virtual const char* GetName() = 0;
		/// @brief Returns the owner used by this d3 d11 component.
		/// @return Borrowed access to the owner.
		virtual Core::IActor* GetOwner() override;
		/// @brief Returns the pso used by this sprite renderer.
		/// @return Borrowed access to the pso.
		DX11PSO* GetPSO() const;

		/// @brief Updates the pso used by subsequent operations.
		/// @param pso Replacement pso.
		void SetPSO(DX11PSO* pso);

		/// @brief Resolves a default PSO from the resource manager at most once (not for per-frame use).
		/// @param key Resource pack lookup key for the pipeline state object.
		void TryBindDefaultPSO(const char* key);

	public:
		/// @brief Initializes component lifecycle state and its owning actor.
		/// @param owner Actor or object associated with the new instance.
		/// @param updateOrder Order used when dispatching component updates.
		DX11Component(Core::IActor* owner);
		/// @brief Completes destruction through the object's inheritance hierarchy.
		virtual ~DX11Component();

	protected:
		/// @brief Adds a clone to the target actor's component list so the editor can display it.
		/// @param actor Actor that will own the clone.
		/// @param clone Component created for that actor.
		void RegisterClone(Core::IActor* actor, DX11Component* clone);

	private:
		Core::IActor* mOwner;
		DX11PSO*	  mPSO;

#ifdef FOXTROT_EDITOR
	public:
		/// @brief Advances state needed only while operating in the editor.
		/// @param deltaTime Elapsed frame time in seconds.
		virtual void EditorUpdate(float deltaTime) = 0;
		/// @brief Submits editor-specific overlays and viewport graphics.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param camInst Camera supplying the view and projection for this draw.
		virtual void EditorRender(Core::IRenderer* renderer, Core::ICamera* camInst) = 0;
		/// @brief Updates the object's editor-facing controls.
		/// @param chInst Glyph instance whose metrics or vertices are used.
		virtual void EditorUIUpdate() = 0;

	protected:
		/// @brief Exposes the pipeline state used for drawing this object.
		/// @return Borrowed access to the pso.
		/// @note Changes through the returned reference affect this object's stored state.
		DX11PSO*& PSO();

#endif // FOXTROT_EDITOR
	};
} // namespace DX11
