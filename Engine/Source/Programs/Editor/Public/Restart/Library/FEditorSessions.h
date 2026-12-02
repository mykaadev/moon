#pragma once

#include "CoreMinimal.h"
#include "Restart/Data/FEditorSession.h"

// The file that carries an editor session across a restart, in the user's data folder:
// Engine/Sessions/<Project>Editor.toml
//
//     FEditorSessions::Save(Session, "MoonMiner");
//     const TResult<FEditorSession> Loaded = FEditorSessions::Load("MoonMiner");
class FEditorSessions final
{
public: // Functions
    FEditorSessions() = delete;

    /** The session file of ProjectName's editor */
    [[nodiscard]] static TResult<FString> GetFile(FStringView ProjectName);

    /** Writes Session as the session of ProjectName's editor */
    static TResult<void> Save(const FEditorSession& Session, FStringView ProjectName);

    /** Reads the session of ProjectName's editor, and removes the file so it is used once */
    [[nodiscard]] static TResult<FEditorSession> Load(FStringView ProjectName);

    /** The session as the file holds it */
    [[nodiscard]] static FString Write(const FEditorSession& Session);

    /** A session from the text of a file */
    [[nodiscard]] static TResult<FEditorSession> Read(FStringView Text);
};
