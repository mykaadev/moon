#include "UI/MUIPanelRegistry.h"

void MUIPanelRegistry::Register(FUIPanelDesc Desc)
{
    ENGINE_CHECKF(!Desc.Id.IsEmpty(), "A panel needs an id.");
    ENGINE_CHECKF(Panels.FindByPredicate([&Desc](const FUIPanel& Panel)
                      { return Panel.Desc.Id == Desc.Id; })
            == nullptr,
        "A panel with the id '{}' is already registered.", Desc.Id);

    // A state saved under an old id counts for the panel
    const auto IsSavedIn = [&Desc](const TSet<FString>& Saved)
    {
        for (const FString& Id : Saved)
        {
            if (Desc.HasId(Id))
            {
                return true;
            }
        }
        return false;
    };
    FUIPanel Panel;
    Panel.bOpen = IsSavedIn(SavedOpen) || (!IsSavedIn(SavedClosed) && Desc.bOpenByDefault);
    Panel.Desc = MoveTemp(Desc);
    Panels.Add(MoveTemp(Panel));
    ++Revision;
}

void MUIPanelRegistry::Unregister(FStringView Id)
{
    const int32 Index = Panels.IndexOfByPredicate([Id](const FUIPanel& Panel)
        { return Panel.Desc.HasId(Id); });
    if (Index == IndexNone)
    {
        return;
    }

    // Keep the state, so the panel opens the same way when it registers again
    const FUIPanel& Panel = Panels[Index];
    (Panel.bOpen ? SavedOpen : SavedClosed).Add(Panel.Desc.Id);
    (Panel.bOpen ? SavedClosed : SavedOpen).Remove(Panel.Desc.Id);
    Panels.RemoveAt(Index);
    ++Revision;
}

void MUIPanelRegistry::SetOpen(FStringView Id, bool bOpen)
{
    FUIPanel* const Panel = Panels.FindByPredicate([Id](const FUIPanel& Candidate)
        { return Candidate.Desc.HasId(Id); });
    if (Panel != nullptr && Panel->bOpen != bOpen)
    {
        Panel->bOpen = bOpen;
        ++Revision;
    }
}

const FUIPanelDesc* MUIPanelRegistry::FindDesc(FStringView Id) const
{
    for (const FUIPanel& Panel : Panels)
    {
        if (Panel.Desc.HasId(Id))
        {
            return &Panel.Desc;
        }
    }
    return nullptr;
}

bool MUIPanelRegistry::IsOpen(FStringView Id) const
{
    const FUIPanel* const Panel = Panels.FindByPredicate([Id](const FUIPanel& Candidate)
        { return Candidate.Desc.HasId(Id); });
    return Panel != nullptr && Panel->bOpen;
}

bool MUIPanelRegistry::HasOpenPanels() const
{
    return Panels.ContainsByPredicate([](const FUIPanel& Panel)
        { return Panel.bOpen; });
}

FUIPanelState MUIPanelRegistry::SaveState() const
{
    TSet<FString> Open = SavedOpen;
    TSet<FString> Closed = SavedClosed;
    for (const FUIPanel& Panel : Panels)
    {
        (Panel.bOpen ? Open : Closed).Add(Panel.Desc.Id);
        (Panel.bOpen ? Closed : Open).Remove(Panel.Desc.Id);
    }

    FUIPanelState State;
    State.Open = Open.ToArray();
    State.Closed = Closed.ToArray();
    State.Open.Sort();
    State.Closed.Sort();
    return State;
}

void MUIPanelRegistry::LoadState(const FUIPanelState& State)
{
    for (const FString& Id : State.Open)
    {
        SavedOpen.Add(Id);
        SavedClosed.Remove(Id);
        SetOpen(Id, true);
    }
    for (const FString& Id : State.Closed)
    {
        SavedClosed.Add(Id);
        SavedOpen.Remove(Id);
        SetOpen(Id, false);
    }
}

void MUIPanelRegistry::ResetState()
{
    SavedOpen.Clear();
    SavedClosed.Clear();
    for (const FUIPanel& Panel : Panels)
    {
        SetOpen(Panel.Desc.Id, Panel.Desc.bOpenByDefault);
    }
}
