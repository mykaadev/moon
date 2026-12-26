#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

void SSpriteSheetsSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<SSpriteSheetsSubsystem>(MoveTemp(Type));
}

void SSpriteSheetsSubsystem::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
}

void SSpriteSheetsSubsystem::OnFrame([[maybe_unused]] float DeltaTime)
{
    for (const FAssetId Id : Assets->GetChangedAssets())
    {
        Sheets.Remove(Id);
    }
}

const FSpriteSheet& SSpriteSheetsSubsystem::FindSheet(FAssetId Texture)
{
    return Read(Texture).Sheet;
}

const FSpritePiece* SSpriteSheetsSubsystem::FindPiece(FAssetId Texture, const FString& Name)
{
    if (Name.IsEmpty())
    {
        return nullptr;
    }
    const FReadSheet& Found = Read(Texture);
    const int32* const Place = Found.Places.Find(Name);
    return Place != nullptr ? &Found.Sheet.Pieces[*Place] : nullptr;
}

FSpriteShape SSpriteSheetsSubsystem::FindShape(const CSpriteComponent& Sprite, const FVector& Scale)
{
    const FSpritePiece* const Piece = FindPiece(Sprite.Texture, Sprite.Piece);
    return MakeShape(Sprite, Scale, Piece, Piece != nullptr ? FindSheet(Sprite.Texture).PixelSize : 1.0f);
}

FSpriteShape SSpriteSheetsSubsystem::MakeShape(const CSpriteComponent& Sprite, const FVector& Scale, const FSpritePiece* Piece, float PixelSize)
{
    const FVector2 Size = Piece != nullptr && Sprite.bSizeFromPiece ? Piece->Size * PixelSize : Sprite.Size;
    const FVector2 Pivot = Piece != nullptr ? Piece->Pivot : FVector2(0.5f, 0.5f);

    // A mirrored sprite is as wide the other way, so its pivot and its offset change sides with it
    const float Across = Sprite.bMirror ? -Scale.X : Scale.X;
    FSpriteShape Shape;
    Shape.Piece = Piece;
    Shape.Size = FVector2(Size.X * Across, Size.Y * Scale.Y);
    Shape.Middle = FVector2(((0.5f - Pivot.X) * Size.X + Sprite.Offset.X) * Across, ((0.5f - Pivot.Y) * Size.Y - Sprite.Offset.Y) * Scale.Y);
    return Shape;
}

const SSpriteSheetsSubsystem::FReadSheet& SSpriteSheetsSubsystem::Read(FAssetId Texture)
{
    if (const FReadSheet* const Found = Sheets.Find(Texture))
    {
        return *Found;
    }
    FReadSheet New;
    if (const FAssetEntry* const Entry = Assets->FindAsset(Texture))
    {
        New.Sheet = LAssetFileLibrary::LoadMetaOf(Entry->File).Sprites;
    }
    for (int32 Index = 0; Index < New.Sheet.Pieces.Num(); ++Index)
    {
        New.Places.Add(New.Sheet.Pieces[Index].Name, Index);
    }
    return Sheets.Add(Texture, MoveTemp(New));
}
