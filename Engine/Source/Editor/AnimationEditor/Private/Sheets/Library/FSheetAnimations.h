#pragma once

#include "CoreMinimal.h"
#include "Commands/CommandsTypes.h"
#include "Sheets/Data/FSheetDialogData.h"

// Makes flipbooks and a set of animations of a texture whose pieces lie in rows
class FSheetAnimations final
{
public: // Functions
    FSheetAnimations() = delete;

    /** Reads the rows of the texture Texture into Data */
    [[nodiscard]] static TResult<void> Read(FSheetDialogData& Data, class MEditorContext& Editor, FAssetId Texture);

    /** Makes a flipbook of each named row beside the texture and puts them into the set, as one undo step; answers with the set */
    [[nodiscard]] static TResult<FCommandResult> Make(const FSheetDialogData& Data, MEditorContext& Editor);

    /** The number of rows that have a name */
    [[nodiscard]] static int32 CountNamed(const FSheetDialogData& Data);

private: // Functions
    /** Makes the asset Name of the type Type with Text beside the texture */
    [[nodiscard]] static TResult<FCommandResult> MakeAsset(const FSheetDialogData& Data, MEditorContext& Editor, FStringView Name, FStringView Type, FStringView Text);
};
