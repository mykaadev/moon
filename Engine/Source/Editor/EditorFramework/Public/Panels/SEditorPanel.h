#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIPanelDesc.h"

// A panel of the editor: Start registers its tabs once what it needs has started, and Stop
// removes them before what it needs stops
class SEditorPanel
{
public: // Functions
    /** Virtual, so the editor can destroy any panel */
    virtual ~SEditorPanel() = default;

    SEditorPanel(const SEditorPanel&) = delete;
    SEditorPanel& operator=(const SEditorPanel&) = delete;

    /** Starts what the panel needs, then registers its tabs */
    void Start();

    /** Removes the panel's tabs, then stops what it needs */
    void Stop();

protected:
    /** Constructor */
    explicit SEditorPanel(class MEditorContext& InContext)
        : EditorContext(InContext)
    {
    }

    /** The tabs the panel registers, in the order the Window menu lists them */
    [[nodiscard]] virtual TArray<FUIPanelDesc> MakeTabs() = 0;

    /** Starts what the panel needs before its tabs show, such as its commands; nothing by default */
    virtual void OnStart() {}

    /** Stops what the panel needs once its tabs are gone; nothing by default */
    virtual void OnStop() {}

private: // Variables
    /** The editor, whose panel registry holds the tabs */
    class MEditorContext& EditorContext;

    /** The ids of the tabs that Start registered */
    TArray<FString> TabIds;
};
