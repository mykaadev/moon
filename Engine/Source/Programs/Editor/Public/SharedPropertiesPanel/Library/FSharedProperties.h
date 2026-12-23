#pragma once

#include "CoreMinimal.h"
#include "SharedPropertiesPanel/Data/FSharedPropertiesData.h"

// Shared Properties: the values that several assets have in common, where one change goes to all of them
class FSharedProperties final
{
public: // Functions
    FSharedProperties() = delete;

    /** Registers asset.editTogether through Tool */
    static void RegisterCommands(class MEditorTool& Tool, FSharedPropertiesData& Data, class MEditor& Editor);

    /** Shows the values of Assets instead of those shown now */
    static void Show(FSharedPropertiesData& Data, class MEditor& Editor, TArray<FAssetId> Assets);

    /** Reads the values again when a file of the assets changed since the last look; a change that is being made comes first */
    static void Refresh(FSharedPropertiesData& Data, class MEditor& Editor);

    /** What heads the fields of Group, such as "Material \xC2\xB7 12" */
    [[nodiscard]] static FString GetHeading(const FSharedGroup& Group);

    /** The property grid's context for the group at Index */
    [[nodiscard]] static FPropertyGridContext MakeContext(FSharedPropertiesData& Data, class MEditor& Editor, int32 Index);

    /** Remembers the value that Edit is about to change in the group at Index */
    static void BeforeEdit(FSharedPropertiesData& Data, int32 Index, const FPropertyEdit& Edit);

    /** Gives what changed in the group at Index to its other assets, and shows it */
    static void AfterEdit(FSharedPropertiesData& Data, class MEditor& Editor, int32 Index);

    /** Writes the changed group's files as one change that undo takes back; a failure changes no file */
    [[nodiscard]] static TResult<FString> Save(FSharedPropertiesData& Data, class MEditor& Editor);

    /** What the window says while it has no fields */
    [[nodiscard]] static FString GetEmptyText(const FSharedPropertiesData& Data, class MEditor& Editor);

private: // Functions
    /** Reads the values of every chosen asset that still exists */
    static void Read(FSharedPropertiesData& Data, class MEditor& Editor);

    /** Reads the values of Entry, which must be able to change */
    [[nodiscard]] static TResult<FAssetValues> ReadValues(class MEditor& Editor, const struct FAssetEntry& Entry);

    /** Finds which values differ between the assets of Group */
    static void FindMixed(FSharedGroup& Group);

    /** Writes the files of Group; the ids of those that changed, all of them or none */
    [[nodiscard]] static TResult<TArray<FAssetId>> Write(class MEditor& Editor, const FSharedGroup& Group);
};
