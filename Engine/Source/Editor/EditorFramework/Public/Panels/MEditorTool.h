#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIPanelDesc.h"

// A tool of the editor, such as the Viewport, the Content Browser or the builds. The editor makes each
// registered tool when it starts and destroys them in reverse order when it stops; a tool
// registers its panels when it is made, and they go with it
class MEditorTool
{
public: // Functions
    /** Removes the panels that the tool registered */
    virtual ~MEditorTool();

    MEditorTool(const MEditorTool&) = delete;
    MEditorTool& operator=(const MEditorTool&) = delete;

    /** Advances the tool by a frame, before the panels are laid out; nothing by default */
    virtual void Update() {}

    /** Draws what the tool shows outside the panels, such as bars and dialogs, after the shortcuts ran; nothing by default */
    virtual void DrawOverlay() {}

    /** Draws what the tool shows into its pictures, once per frame after the panels were laid out; nothing by default */
    virtual void Render(class MRenderer& /*Renderer*/) {}

protected:
    /** A tool whose panels go into InPanels */
    explicit MEditorTool(class MUIPanelRegistry& InPanels)
        : Panels(InPanels)
    {
    }

    /** Registers the panel Desc, which the tool removes when it goes */
    void RegisterPanel(FUIPanelDesc Desc);

private: // Variables
    /** The registry that holds the tool's panels */
    class MUIPanelRegistry& Panels;

    /** The ids of the panels that the tool registered */
    TArray<FName> PanelIds;
};
