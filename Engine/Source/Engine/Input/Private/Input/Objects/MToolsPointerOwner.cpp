#include "Input/Objects/MToolsPointerOwner.h"

#include "UI/Objects/MUIContext.h"

bool MToolsPointerOwner::ClaimPointer(const FPointer& Pointer)
{
    const MUIContext* const UI = MUIContext::FindCurrent();
    if (UI == nullptr)
    {
        return false;
    }
    if (Pointer.Kind == EPointerKind::Mouse)
    {
        return UI->KeepsMouse();
    }
    const bool bKeeps = UI->KeepsPlace(Pointer.Position);
    Finger = bKeeps && Finger == 0 ? Pointer.Id : Finger;
    return bKeeps;
}

void MToolsPointerOwner::HoldPointer(const FPointer& Pointer)
{
    if (MUIContext* const UI = MUIContext::FindCurrent(); UI != nullptr && Pointer.Id == Finger)
    {
        UI->HoldFinger(Pointer.Position);
    }
}

void MToolsPointerOwner::ReleasePointer(const FPointer& Pointer)
{
    if (Pointer.Id != Finger)
    {
        return;
    }
    Finger = 0;
    if (MUIContext* const UI = MUIContext::FindCurrent())
    {
        UI->ReleaseFinger();
    }
}

bool MToolsPointerOwner::ClaimWheel(FVector2)
{
    const MUIContext* const UI = MUIContext::FindCurrent();
    return UI != nullptr && UI->KeepsMouse();
}
