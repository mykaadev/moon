#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"
#include "Panels/Data/FToolViewInput.h"
#include "UI/Data/FUIPanelDesc.h"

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

    /** Draws what the tool shows into its pictures once a frame after layout; nothing by default */
    virtual void Render(class MRenderer& /*Renderer*/) {}

    /** Uses the mouse over the viewport, each frame; true keeps the left button from selecting. False by default */
    virtual bool HandleViewInput(const FToolViewInput& /*Input*/) { return false; }

    /** Adds what the tool shows in the viewport's scene, such as the ring of a brush; nothing by default */
    virtual void AddViewShapes(TArray<struct FDebugShape>& /*Out*/) const {}

    /** Registers the command Desc, which the tool removes when it goes */
    void RegisterCommand(FCommandDesc Desc);

protected:
    /** A tool of the editor InEditor, whose panels and commands go into the editor's registries */
    explicit MEditorTool(class MEditorContext& InEditor);

    /** Registers the panel Desc, which the tool removes when it goes */
    void RegisterPanel(FUIPanelDesc Desc);

    /** Removes the panel Id, such as the tab of an asset that was closed */
    void UnregisterPanel(FName Id);

private: // Variables
    /** The registry that holds the tool's panels */
    class MUIPanelRegistry& Panels;

    /** The registry that holds the tool's commands */
    class MCommands& Commands;

    /** The ids of the panels that the tool registered */
    TArray<FName> PanelIds;

    /** The ids of the commands that the tool registered */
    TArray<FString> CommandIds;
};
