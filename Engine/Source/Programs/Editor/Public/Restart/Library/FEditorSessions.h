#pragma once

#include "CoreMinimal.h"
#include "Restart/Data/FEditorSession.h"

// An editor session across a restart: what the editor shows, kept in a file in the user's data
// folder, Engine/Sessions/<Project>Editor.toml, and shown again when the new editor starts
//
//     FEditorSessions::Save(FEditorSessions::Capture(Editor), "Playground");
//     if (const TResult<FEditorSession> Loaded = FEditorSessions::Load("Playground"); Loaded.IsOk()) { FEditorSessions::Restore(Editor, *Loaded); }
class FEditorSessions final
{
public: // Functions
    FEditorSessions() = delete;

    /** What Editor shows now: the documents, the selection and the views */
    [[nodiscard]] static FEditorSession Capture(class MEditor& Editor);

    /** Reopens in Editor what Session names: the scene, the prefab tabs, the active tab, the selection and the views */
    static void Restore(class MEditor& Editor, const FEditorSession& Session);

    /** Writes Session as the session of ProjectName's editor */
    static TResult<void> Save(const FEditorSession& Session, FStringView ProjectName);

    /** Reads the session of ProjectName's editor, and removes the file so it is used once */
    [[nodiscard]] static TResult<FEditorSession> Load(FStringView ProjectName);

    /** The session as the file holds it */
    [[nodiscard]] static FString Write(const FEditorSession& Session);

    /** A session from the text of a file */
    [[nodiscard]] static TResult<FEditorSession> Read(FStringView Text);

private: // Variables
    /** The folder of the user's data that holds the session files */
    static constexpr FStringView Folder = "Sessions";
};
