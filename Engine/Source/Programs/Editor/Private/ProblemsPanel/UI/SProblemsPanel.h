#pragma once

#include "CoreMinimal.h"
#include "Panels/UI/SEditorPanel.h"

// The Problems panel (Debug.Problems): the edit world's references that point at nothing and
// sprites without a transform, each with Select and, when one exists, a fix. Its tab counts them
class SProblemsPanel final : public SEditorPanel
{
public: // Functions
    /** A Problems panel for InEditor */
    explicit SProblemsPanel(class MEditor& InEditor);

private:
    //~ Begin SEditorPanel
    [[nodiscard]] TArray<FUIPanelDesc> MakeTabs() override;
    //~ End SEditorPanel

    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
