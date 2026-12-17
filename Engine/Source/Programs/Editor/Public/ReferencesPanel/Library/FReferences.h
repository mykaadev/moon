#pragma once

#include "CoreMinimal.h"
#include "Menus/Data/FMenuItem.h"
#include "ReferencesPanel/Data/FReferencesData.h"

// Makes the graph of what an asset uses and what uses it
class FReferences final
{
public: // Functions
    FReferences() = delete;

    /** Registers the command asset.references through Tool */
    static void RegisterCommands(class MEditorTool& Tool, FReferencesData& Data, class MEditor& Editor);

    /** Each frame the panel shows: reads the links again once the assets were scanned */
    static void Update(FReferencesData& Data, class MEditor& Editor);

    /** Reads every link of the project again, and makes the graph */
    static void Refresh(FReferencesData& Data, class MEditor& Editor);

    /** Puts Asset in the middle; Back returns to the one before */
    static void Show(FReferencesData& Data, class MEditor& Editor, FAssetId Asset);

    /** Returns to the asset shown before */
    static void GoBack(FReferencesData& Data, class MEditor& Editor);

    /** Makes the boxes and the lines around the picked asset */
    static void Build(FReferencesData& Data, class MEditor& Editor);

    /** Every asset of the project as a menu, its id in the value */
    [[nodiscard]] static TArray<FMenuItem> BuildAssetMenu(const FReferencesData& Data, class MEditor& Editor);

    /** The names of what uses the picked asset, or of what it uses; each once */
    [[nodiscard]] static TArray<FString> GetNames(const FReferencesData& Data, int32 Column);

private: // Functions
    /** What a delete of the picked asset breaks */
    [[nodiscard]] static FString DescribeDelete(const FReferencesData& Data, class MEditor& Editor);

    /** What is wrong with the links of the picked asset; empty when nothing is */
    [[nodiscard]] static FString DescribeProblem(const FReferencesData& Data, class MEditor& Editor);

    /** The box of the asset Id, or of the place Where when it is no asset */
    [[nodiscard]] static FReferenceNode MakeNode(class MEditor& Editor, FAssetId Id, FStringView Where);

    /** Adds the boxes of Column: what the boxes one step nearer to the middle link to */
    static void AddColumn(FReferencesData& Data, class MEditor& Editor, int32 Column);

    /** The assets and places that use the picked asset, each once */
    [[nodiscard]] static TArray<FString> FindUserNames(const FReferencesData& Data, class MEditor& Editor);
};
