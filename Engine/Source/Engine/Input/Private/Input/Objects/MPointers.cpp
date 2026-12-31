#include "Input/Objects/MPointers.h"

#include "Input/Objects/MPointerOwner.h"

MPointers::~MPointers()
{
    for (const TArray<MPointerOwner*>* const List : {&Asked, &Offered})
    {
        for (MPointerOwner* const Owner : *List)
        {
            Owner->Pointers = nullptr;
        }
    }
}

void MPointers::Offer(MPointerOwner& Owner)
{
    Owner.Pointers = this;
    Offered.Remove(&Owner);
    Offered.Add(&Owner);
}

void MPointers::BeginFrame()
{
    Asked = MoveTemp(Offered);
    Offered.Clear();
    for (int32 Index = 0; Index < Pointers.Num(); ++Index)
    {
        FPointer& Pointer = Pointers[Index];
        Pointer.LastPosition = Pointer.Position;

        // What it holds does not show anymore, or no frame told its owner of the end
        if (Pointer.Owner != nullptr && (Pointer.bEnded || !Asked.Contains(Pointer.Owner)))
        {
            Pointer.bCanceled = true;
            Release(Index);
        }
    }
    Pointers.RemoveAll([](const FPointer& Pointer) { return Pointer.bEnded; });
}

bool MPointers::Begin(EPointerKind Kind, uint64 Device, FVector2 Position)
{
    End(Kind, Device, true);
    FPointer Pointer;
    Pointer.Id = NextId++;
    Pointer.Kind = Kind;
    Pointer.Device = Device;
    Pointer.Start = Position;
    Pointer.Position = Position;
    Pointer.LastPosition = Position;
    for (int32 Index = Asked.Num() - 1; Index >= 0 && Pointer.Owner == nullptr; --Index)
    {
        Pointer.Owner = Asked[Index]->ClaimPointer(Pointer) ? Asked[Index] : nullptr;
    }
    Pointer.bClaimed = Pointer.Owner != nullptr;
    Pointers.Add(Pointer);
    return !Pointer.bClaimed;
}

void MPointers::Move(EPointerKind Kind, uint64 Device, FVector2 Position, float TapDistance)
{
    if (FPointer* const Pointer = Find(Kind, Device))
    {
        Pointer->Position = Position;
        Pointer->bMoved = Pointer->bMoved || (Position - Pointer->Start).Length() > TapDistance;
    }
}

void MPointers::End(EPointerKind Kind, uint64 Device, bool bCanceled)
{
    if (FPointer* const Pointer = Find(Kind, Device))
    {
        Pointer->bEnded = true;
        Pointer->bCanceled = bCanceled;
    }
}

void MPointers::CancelAll()
{
    for (FPointer& Pointer : Pointers)
    {
        Pointer.bCanceled = Pointer.bCanceled || !Pointer.bEnded;
        Pointer.bEnded = true;
    }
}

void MPointers::Update(float DeltaTime)
{
    // By place, as an owner may end others
    for (int32 Index = 0; Index < Pointers.Num(); ++Index)
    {
        Pointers[Index].Seconds += DeltaTime;
        if (Pointers[Index].Owner != nullptr)
        {
            Pointers[Index].Owner->HoldPointer(Pointers[Index]);
        }
        if (Pointers[Index].bEnded)
        {
            Release(Index);
        }
    }
}

bool MPointers::ClaimWheel(FVector2 Position) const
{
    return Asked.ContainsByPredicate([Position](MPointerOwner* Owner) { return Owner->ClaimWheel(Position); });
}

void MPointers::Forget(const MPointerOwner& Owner)
{
    const auto IsOwner = [&Owner](const MPointerOwner* Known) { return Known == &Owner; };
    Asked.RemoveAll(IsOwner);
    Offered.RemoveAll(IsOwner);
    for (FPointer& Pointer : Pointers)
    {
        Pointer.Owner = Pointer.Owner == &Owner ? nullptr : Pointer.Owner;
    }
}

void MPointers::Release(int32 Index)
{
    if (MPointerOwner* const Owner = Pointers[Index].Owner)
    {
        Pointers[Index].Owner = nullptr;
        Owner->ReleasePointer(Pointers[Index]);
    }
}

FPointer* MPointers::Find(EPointerKind Kind, uint64 Device)
{
    return Pointers.FindByPredicate([Kind, Device](const FPointer& Pointer)
    {
        return Pointer.Kind == Kind && Pointer.Device == Device && !Pointer.bEnded;
    });
}
