#pragma once

#include "CoreMinimal.h"
#include "World/FEntityId.h"

// One document open in the editor, in a tab of its own: a world, its undo history, and the
// scene or prefab file it shows. The first document is always the scene; prefabs open beside it
class MEditorDocument final
{
public: // Functions
    /**
     * An empty document, whose objects use Types and whose world's subsystems initialize with Session, in the content
     * folder ContentDirectory, with instances read through the session's prefab library when it has one
     */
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
    /** What was selected when the panels last showed the document, by lasting ids, the primary one last */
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
