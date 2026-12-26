#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Restart/Types/FEditorSession.h"

// Keeps what the editor shows across a restart in a file in the user's data folder
class LEditorSessionsLibrary final
{
public: // Functions
    LEditorSessionsLibrary() = delete;

    /** What Editor shows now: the documents, the selection and the views */
    [[nodiscard]] static FEditorSession Capture(class MEditor& Editor);

    /** Reopens in Editor what Session names: scene, tabs, selection and views */
    static void Restore(class MEditor& Editor, const FEditorSession& Session);

    /** Opens the scene and the prefab tabs of Session */
    static void Open(class MEditor& Editor, const FEditorSession& Session);

    /** Shows the tab, the selection and the views of Session, once its documents are open */
    static void Show(class MEditor& Editor, const FEditorSession& Session);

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
