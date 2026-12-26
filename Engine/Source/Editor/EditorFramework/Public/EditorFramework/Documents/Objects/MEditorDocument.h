#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntityId.h"

// One document open in an editor tab, with its world and undo history
class MEditorDocument final
{
public: // Functions
    /** Makes an empty document using Types and Session, in the content folder ContentDirectory */
    MEditorDocument(const class MComponentRegistry& Types, class MSession& Session, FStringView ContentDirectory);

    /** Releases the document, its history and its world, in that order */
    ~MEditorDocument();

    MEditorDocument(const MEditorDocument&) = delete;
    MEditorDocument& operator=(const MEditorDocument&) = delete;

    /** The world that holds the document's entities */
    [[nodiscard]] class MWorld& GetWorld() const { return *World; }

    /** The document's undo history */
    [[nodiscard]] class MTransactions& GetTransactions() const { return *Transactions; }

    /** The scene or prefab file */
    [[nodiscard]] class MSceneDocument& GetFile() const { return *File; }

public: // Variables
    /** What was selected when the panels last showed the document */
    TArray<FEntityId> Selected;

    /** The Outliner folder that was selected then, or empty */
    FString SelectedFolder;

private: // Variables
    /** The world */
    TUniquePtr<class MWorld> World;

    /** The undo history of the world */
    TUniquePtr<class MTransactions> Transactions;

    /** The file, read and written through the history's world */
    TUniquePtr<class MSceneDocument> File;
};
