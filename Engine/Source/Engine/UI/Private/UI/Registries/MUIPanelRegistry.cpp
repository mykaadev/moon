#include "UI/Registries/MUIPanelRegistry.h"

void MUIPanelRegistry::Register(FUIPanelDesc Desc)
{
    ENGINE_CHECKF(!Desc.Id.IsEmpty(), "A panel needs an id.");
    // The panel kept under the same name hash, if any
    const FUIPanel* const Found = Panels.FindByPredicate([&Desc](const FUIPanel& Panel)
    {
        return Panel.Desc.Id == Desc.Id;
    });
    CheckRegister(Desc.Id, Found != nullptr ? &Found->Desc.Id : nullptr, Found != nullptr ? FStringView(Found->Module) : FStringView());

    // A state saved under an old id counts for the panel
    const auto IsSavedIn = [&Desc](const TSet<FString>& Saved)
    {
        for (const FString& Id : Saved)
        {
            if (Desc.HasId(FName::FromRuntime(Id)))
            {
                return true;
            }
        }
        return false;
    };
    Desc.Id = KeepId(Desc.Id);
    for (FName& OldId : Desc.OldIds)
    {
        OldId = KeepId(OldId);
    }
    const bool bOpen = IsSavedIn(SavedOpen) || (!IsSavedIn(SavedClosed) && Desc.bOpenByDefault);
    FUIPanel Panel = FUIPanel(MoveTemp(Desc));
    Panel.bOpen = bOpen;
    Panel.Module = FString(GetRegisteringModule());
    Panels.Add(MoveTemp(Panel));
    ++Revision;
}

FName MUIPanelRegistry::KeepId(FName Id)
{
    TUniquePtr<FString>& Text = KeptIds.FindOrAdd(Id.GetTypeHash());
    if (!Text)
    {
        Text = MakeUnique<FString>(Id.GetText());
    }
    return FName::FromRuntime(*Text);
}

void MUIPanelRegistry::Unregister(FName Id)
{
    const FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr)
    {
        return;
    }

    // Keep the state, so the panel opens the same way when it registers again
    if (!Panel->Desc.bDocument)
    {
        (Panel->bOpen ? SavedOpen : SavedClosed).Add(FString(Panel->Desc.Id.GetText()));
        (Panel->bOpen ? SavedClosed : SavedOpen).Remove(FString(Panel->Desc.Id.GetText()));
    }
    Panels.RemoveAt(static_cast<int32>(Panel - Panels.GetData()));
    ++Revision;
}

void MUIPanelRegistry::SetOpen(FName Id, bool bOpen)
{
    FUIPanel* const Panel = FindPanel(Id);
    if (Panel != nullptr && Panel->bOpen != bOpen)
    {
        Panel->bOpen = bOpen;
        ++Revision;
    }
}

void MUIPanelRegistry::SetTitle(FName Id, FStringView Title)
{
    if (FUIPanel* const Panel = FindPanel(Id); Panel != nullptr && Panel->Desc.Title != Title)
    {
        Panel->Desc.Title = FString(Title);
    }
}

void MUIPanelRegistry::CreateOnce(FName Id)
{
    FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr || Panel->bCreated)
    {
        return;
    }
    Panel->bCreated = true;
    if (Panel->Desc.Create)
    {
        // A copy: creating may register panels, which may move the list and the panel with it
        const TFunction<void()> Create = Panel->Desc.Create;
        Create();
    }
}

const FUIPanel* MUIPanelRegistry::FindPanel(FName Id) const
{
    return Panels.FindByPredicate([Id](const FUIPanel& Panel)
    {
        return Panel.Desc.HasId(Id);
    });
}

FUIPanel* MUIPanelRegistry::FindPanel(FName Id)
{
    return const_cast<FUIPanel*>(static_cast<const MUIPanelRegistry&>(*this).FindPanel(Id));
}

const FUIPanelDesc* MUIPanelRegistry::FindDesc(FName Id) const
{
    const FUIPanel* const Panel = FindPanel(Id);
    return Panel != nullptr ? &Panel->Desc : nullptr;
}

bool MUIPanelRegistry::IsOpen(FName Id) const
{
    const FUIPanel* const Panel = FindPanel(Id);
    return Panel != nullptr && Panel->bOpen;
}

bool MUIPanelRegistry::HasOpenPanels() const
{
    return Panels.ContainsByPredicate([](const FUIPanel& Panel)
    {
        return Panel.bOpen;
    });
}

FUIPanelState MUIPanelRegistry::SaveState() const
{
    TSet<FString> Open = SavedOpen;
    TSet<FString> Closed = SavedClosed;
    for (const FUIPanel& Panel : Panels)
    {
        if (Panel.Desc.bDocument)
        {
            continue;
        }
        (Panel.bOpen ? Open : Closed).Add(FString(Panel.Desc.Id.GetText()));
        (Panel.bOpen ? Closed : Open).Remove(FString(Panel.Desc.Id.GetText()));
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
        SetOpen(FName::FromRuntime(Id), true);
    }
    for (const FString& Id : State.Closed)
    {
        SavedClosed.Add(Id);
        SavedOpen.Remove(Id);
        SetOpen(FName::FromRuntime(Id), false);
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
