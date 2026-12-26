#pragma once

#include "AnimationEditor/Sheets/Types/FSheetDialogData.h"
#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"

// Makes flipbooks and a set of animations of a texture whose pieces lie in rows
class LSheetAnimationsLibrary final
{
public: // Functions
    LSheetAnimationsLibrary() = delete;

    /** Reads the rows of the texture Texture into Data */
    [[nodiscard]] static TResult<void> Read(FSheetDialogData& Data, class IEditorContext& Editor, FAssetId Texture);

    /** Makes a flipbook of each named row beside the texture and puts them into the set, as one undo step; answers with the set */
    [[nodiscard]] static TResult<FCommandResult> Make(const FSheetDialogData& Data, IEditorContext& Editor);

    /** The number of rows that have a name */
    [[nodiscard]] static int32 CountNamed(const FSheetDialogData& Data);

private: // Functions
    /** Makes the asset Name of the type Type with Text beside the texture */
    [[nodiscard]] static TResult<FCommandResult> MakeAsset(const FSheetDialogData& Data, IEditorContext& Editor, FStringView Name, FStringView Type, FStringView Text);
};
