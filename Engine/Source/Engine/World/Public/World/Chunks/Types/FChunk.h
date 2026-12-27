#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// A part of a game that gets a packed file of its own, such as a level that players get later. Its asset has its name
struct MSTRUCT(DisplayName("Chunk"), Tooltip("a part of the game that goes into a file of its own, such as a level that players get later")) FChunk final
{
    /** What goes into it, with all that only this uses */
    MPROPERTY(EditAnywhere, Tooltip("Scenes and other assets. What only they use goes along; what other parts of the game use too stays in the base game"))
    TArray<FAssetId> Assets;

    /** Folders of Content whose assets go into it, such as "Scenes/Forest" */
    MPROPERTY(EditAnywhere, Tooltip("Folders in Content, such as Scenes/Forest: all that is in them goes in"))
    TArray<FString> Folders;

    /** True to encrypt it, also when the base game is not */
    MPROPERTY(EditAnywhere, DisplayName("Encrypted"), Tooltip("Encrypts it, also when the base game is not"))
    bool bEncrypted = false;
};
