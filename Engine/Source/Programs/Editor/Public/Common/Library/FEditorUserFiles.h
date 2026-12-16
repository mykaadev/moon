#pragma once

#include "CoreMinimal.h"

// The editor's own files in the user's data folder, one per project and type, such as
// Engine/Sessions/PlaygroundEditor.toml
//
//     FEditorUserFiles::Save("Sessions", "Playground", Text);
//     const TResult<TOptional<FString>> Saved = FEditorUserFiles::Load("Sessions", "Playground");
class FEditorUserFiles final
{
public: // Functions
    FEditorUserFiles() = delete;

    /** The file of ProjectName's editor in the folder Folder of the user's data */
    [[nodiscard]] static TResult<FString> GetFile(FStringView Folder, FStringView ProjectName);

    /** Writes Text as the file of ProjectName's editor in Folder, making the folder when it is missing */
    static TResult<void> Save(FStringView Folder, FStringView ProjectName, FStringView Text);

    /** The text of the file of ProjectName's editor in Folder; nothing when there is no file */
    [[nodiscard]] static TResult<TOptional<FString>> Load(FStringView Folder, FStringView ProjectName);
};
