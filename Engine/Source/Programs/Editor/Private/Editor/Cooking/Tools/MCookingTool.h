#pragma once

#include "Assets/Types/FAssetId.h"
#include "Authoring/AssetImport/Libraries/LCookLibrary.h"
#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// Cooks meshes in the background as they are first read, so that they load fast from then on
class MCookingTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Cooking");

    /** Cooks for InEditor */
    explicit MCookingTool(class MEditor& InEditor);

    /** Takes the meshes that wait for their clusters, and cooks them one after the other */
    void Update() override;

private: // Functions
    /** Starts the cook of the first waiting mesh; false when it needs none, such as one that is gone */
    bool StartNext();

    /** Shows the cooked mesh, or keeps in Task why it cannot be cooked. False once no mesh waits */
    bool Advance(struct FEditorTask& Task);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The meshes to cook, the running one first */
    TArray<FAssetId> Waiting;

    /** How many meshes this task cooked */
    int32 Done = 0;

    /** The running cook, and what it hands back once it is done */
    FJobHandle Job;
    TSharedPtr<TOptional<TResult<LCookLibrary::FReport>>> Report;
};
