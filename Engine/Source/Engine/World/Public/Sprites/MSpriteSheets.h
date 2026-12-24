#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Images/Data/FSpriteSheet.h"
#include "Sprites/Data/FSpriteShape.h"
#include "World/MSubsystem.h"

// The pieces of the project's textures, each read once from its file and kept until that changes
class MSpriteSheets final : public MSubsystem
{
public: // Functions
    /** Registers it with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's asset registry, which holds the textures */
    void Initialize(class MSession& Session) override;

    /** Forgets the textures whose files changed, so they are read again */
    void OnFrame(float DeltaTime) override;

    /** How sprites use Texture; the defaults for one that is not cut */
    [[nodiscard]] const FSpriteSheet& FindSheet(FAssetId Texture);

    /** The piece Name of Texture; null for an empty name or when there is none */
    [[nodiscard]] const FSpritePiece* FindPiece(FAssetId Texture, const FString& Name);

    /** Where the picture of Sprite lies on an entity with Scale */
    [[nodiscard]] FSpriteShape FindShape(const struct FSpriteComponent& Sprite, const FVector& Scale);

    /** The same for Sprite when it shows Piece, whose pixels are PixelSize large; Piece may be null */
    [[nodiscard]] static FSpriteShape MakeShape(const FSpriteComponent& Sprite, const FVector& Scale, const FSpritePiece* Piece, float PixelSize);

private: // Types
    /** A texture's sheet with its pieces by name */
    struct FReadSheet final
    {
        /** What its file says */
        FSpriteSheet Sheet;

        /** The place of each piece in the sheet, by its name */
        TMap<FString, int32> Places;
    };

private: // Functions
    /** The sheet of Texture, read now the first time */
    [[nodiscard]] const FReadSheet& Read(FAssetId Texture);

private: // Variables
    /** Finds the textures' files */
    const class MAssetRegistry* Assets = nullptr;

    /** The sheets that were read, by texture */
    TMap<FAssetId, FReadSheet> Sheets;
};
