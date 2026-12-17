#include "Sprites/MSpriteSheets.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetRegistry.h"
#include "Components/MComponentRegistry.h"
#include "World/MSession.h"

void MSpriteSheets::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<MSpriteSheets>(MoveTemp(Type));
}

void MSpriteSheets::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
}

void MSpriteSheets::OnFrame([[maybe_unused]] float DeltaTime)
{
    for (const FAssetId Id : Assets->GetChangedAssets())
    {
        Sheets.Remove(Id);
    }
}

const FSpriteSheet& MSpriteSheets::FindSheet(FAssetId Texture)
{
    return Read(Texture).Sheet;
}

const FSpritePiece* MSpriteSheets::FindPiece(FAssetId Texture, const FString& Name)
{
    if (Name.IsEmpty())
    {
        return nullptr;
    }
    const FReadSheet& Found = Read(Texture);
    const int32* const Place = Found.Places.Find(Name);
    return Place != nullptr ? &Found.Sheet.Pieces[*Place] : nullptr;
}

FVector2 MSpriteSheets::GetOffset(const FSpritePiece* Piece, FVector2 Size)
{
    return Piece != nullptr ? FVector2((0.5f - Piece->Pivot.X) * Size.X, (0.5f - Piece->Pivot.Y) * Size.Y) : FVector2();
}

const MSpriteSheets::FReadSheet& MSpriteSheets::Read(FAssetId Texture)
{
    if (const FReadSheet* const Found = Sheets.Find(Texture))
    {
        return *Found;
    }
    FReadSheet New;
    if (const FAssetEntry* const Entry = Assets->FindAsset(Texture))
    {
        New.Sheet = FAssetMetaFile::LoadOf(Entry->SourcePath).Sprites;
    }
    for (int32 Index = 0; Index < New.Sheet.Pieces.Num(); ++Index)
    {
        New.Places.Add(New.Sheet.Pieces[Index].Name, Index);
    }
    return Sheets.Add(Texture, MoveTemp(New));
}
