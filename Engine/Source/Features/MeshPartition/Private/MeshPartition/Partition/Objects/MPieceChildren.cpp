#include "MeshPartition/Partition/Objects/MPieceChildren.h"

#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Libraries/LGeneratedChildrenLibrary.h"
#include "World/Objects/MWorld.h"

MPieceChildren::MPieceChildren(MJobSystem* InJobs, MAssetLoader& InLoader, FEntity InMaker, FStringView InLabel, uint64 InKept)
    : Jobs(InJobs)
    , Loader(InLoader)
    , Maker(InMaker)
    , Label(InLabel)
    , Kept(InKept)
{
    // An entity that was copied may have children already
    for (const FEntity Child : LGeneratedChildrenLibrary::Gather(Maker))
    {
        const uint64 Key = Child.GetComponent<CGeneratedComponent>().Key;
        if (Key != Kept)
        {
            Children.SetNum(LMathLibrary::Max(Children.Num(), static_cast<int32>(Key) + 1));
            Children[static_cast<int32>(Key)] = Child;
        }
    }
}

MMeshPartition& MPieceChildren::Choose(uint64 Layout)
{
    if (Shown.IsValid() && ShownLayout == Layout)
    {
        Next.Reset();
        return *Shown;
    }
    if (!Next.IsValid() || NextLayout != Layout)
    {
        Next = MakeUnique<MMeshPartition>(Jobs, Loader);
        NextLayout = Layout;
    }
    return *Next;
}

void MPieceChildren::Update(const FShowPiece& Show)
{
    if (Next.IsValid())
    {
        (void)Next->Update();
        if (Next->HasEveryMesh())
        {
            // The old meshes stay until the children show the new ones
            const TUniquePtr<MMeshPartition> Old = MoveTemp(Shown);
            Shown = MoveTemp(Next);
            Next.Reset();
            ShownLayout = NextLayout;
            ShowAll(Show);
        }
        return;
    }
    if (Shown.IsValid())
    {
        for (const int32 Piece : Shown->Update())
        {
            ShowPiece(Piece, Show);
        }
    }
}

void MPieceChildren::ShowAll(const FShowPiece& Show)
{
    if (!Shown.IsValid())
    {
        return;
    }
    if (Children.Num() > Shown->Num() && !Next.IsValid())
    {
        LGeneratedChildrenLibrary::DestroyFrom(Maker, Shown->Num(), Kept);
        Children.SetNum(Shown->Num());
    }
    for (int32 Piece = 0; Piece < Shown->Num(); ++Piece)
    {
        if (Shown->GetMesh(Piece).IsValid())
        {
            ShowPiece(Piece, Show);
        }
    }
}

void MPieceChildren::Finish()
{
    if (Next.IsValid())
    {
        Next->Finish();
    }
}

void MPieceChildren::SetViews(const TArray<FDetailView>& Views)
{
    for (MMeshPartition* const Pieces : {Shown.Get(), Next.Get()})
    {
        if (Pieces != nullptr)
        {
            Pieces->SetViews(Views);
        }
    }
}

int32 MPieceChildren::GetBuildCount() const
{
    return (Shown.IsValid() ? Shown->GetBuildCount() : 0) + (Next.IsValid() ? Next->GetBuildCount() : 0);
}

FEntity MPieceChildren::GetChild(int32 Piece)
{
    return FindOrMake(Piece, (Next.IsValid() ? *Next : *Shown).GetPiece(Piece).Origin);
}

void MPieceChildren::ShowPiece(int32 Piece, const FShowPiece& Show)
{
    const FMeshPiece& Source = Shown->GetPiece(Piece);
    const FEntity Child = FindOrMake(Piece, Source.Origin);
    LGeneratedChildrenLibrary::SetMesh(Child, Shown->GetMesh(Piece));
    Child.SetIfChanged(&CStaticMeshComponent::Material, Source.Material);
    if (Show)
    {
        Show(Child, Piece);
    }
}

FEntity MPieceChildren::FindOrMake(int32 Piece, const FVector& Location)
{
    if (!Children.IsValidIndex(Piece))
    {
        Children.SetNum(Piece + 1);
    }
    FEntity& Child = Children[Piece];
    if (!Child.IsValid())
    {
        Child = LGeneratedChildrenLibrary::Make(Maker, static_cast<uint64>(Piece), FString::Format("{} {} {}", Maker.GetName(), Label, Piece));
    }
    LGeneratedChildrenLibrary::SetLocation(Child, Location);
    return Child;
}
