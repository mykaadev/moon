#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Types/FToolViewInput.h"
#include "UI/Types/FUIPanelDesc.h"
#include "World/Types/FEntity.h"

// A tool of the editor, such as the Viewport; made at start and destroyed in reverse at stop
class MEditorTool
{
public: // Functions
    /** Removes the commands and the panels that the tool registered */
    virtual ~MEditorTool();

    MEditorTool(const MEditorTool&) = delete;
    MEditorTool& operator=(const MEditorTool&) = delete;

    /** Advances the tool by a frame, before the panels are laid out; nothing by default */
    virtual void Update() {}

    /** Draws what the tool shows outside the panels, such as bars and dialogs; nothing by default */
    virtual void DrawOverlay() {}

    /** Draws what the tool shows in the status bar after the background tasks, such as a small chip that begins with
     * LUILibrary::SameLine; nothing by default */
    virtual void DrawStatusItem() {}

    /** Draws what the tool shows into its pictures once a frame after layout; nothing by default */
    virtual void Render(class MRenderer& /*Renderer*/) {}

    /** The mode whose panel the tool draws. While it is on, the editor calls it each frame, right after the tool; none by default */
    [[nodiscard]] virtual class MEditorMode* GetMode() { return nullptr; }

    /** Uses the mouse over the viewport, each frame; true keeps the left button from selecting, and the tools after
     * this one see the mouse elsewhere. False by default */
    virtual bool HandleViewInput(const FToolViewInput& /*Input*/) { return false; }

    /** Adds what the tool shows in the viewport's scene, such as the ring of a brush; nothing by default */
    virtual void AddViewShapes(TArray<struct FDebugShape>& /*Out*/) const {}

    /** Sets the box around what Entity makes, in the world's space, for the view to frame; false when the tool knows none.
     * For entities without a mesh of their own, such as a cave in a terrain */
    virtual bool FindBounds(FEntity /*Entity*/, FVector& /*OutMin*/, FVector& /*OutMax*/) const { return false; }

    /** Changes Sprite, a copy of the one of Entity, to what it shows after Seconds of play, while the game does not run;
     * false when the tool has nothing to say about it. For components that change a sprite only in play */
    virtual bool ShowSprite(FEntity /*Entity*/, float /*Seconds*/, struct CSpriteComponent& /*Sprite*/) const { return false; }

    /** Registers the command Desc, which the tool removes when it goes */
    void RegisterCommand(FCommandDesc Desc);

    /** Registers the command Desc, which changes the scene, so it runs only while the game is stopped */
    void RegisterEditCommand(FCommandDesc Desc);

protected:
    /** A tool of the editor InEditor, whose panels and commands go into the editor's registries */
    explicit MEditorTool(class IEditorContext& InEditor);

    /** Registers the panel Desc, which the tool removes when it goes */
    void RegisterPanel(FUIPanelDesc Desc);

    /** Removes the panel Id, such as the tab of an asset that was closed */
    void UnregisterPanel(FName Id);

private: // Variables
    /** The editor the tool is of */
    class IEditorContext& Context;

    /** The registry that holds the tool's panels */
    class MUIPanelRegistry& Panels;

    /** The registry that holds the tool's commands */
    class MCommandRegistry& Commands;

    /** The ids of the panels that the tool registered */
    TArray<FName> PanelIds;

    /** The ids of the commands that the tool registered */
    TArray<FString> CommandIds;
};
