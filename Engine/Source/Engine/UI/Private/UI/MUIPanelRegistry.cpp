#include "UI/MUIPanelRegistry.h"

void MUIPanelRegistry::Register(FUIPanelDesc Desc)
{
    ENGINE_CHECKF(!Desc.Id.IsEmpty(), "A panel needs an id.");
    // The panel kept under the same name hash, if any
    const FName Key = FName::FromRuntime(Desc.Id);
    const FUIPanel* const Found = Panels.FindByPredicate([&Key](const FUIPanel& Panel)
    {
        return FName::FromRuntime(Panel.Desc.Id).GetTypeHash() == Key.GetTypeHash();
    });
    if (Found == nullptr)
    {
        CheckRegister(Key, nullptr, FStringView());
    }
    else
    {
        const FName FoundKey = FName::FromRuntime(Found->Desc.Id);
        CheckRegister(Key, &FoundKey, Found->Module);
    }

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
    Panel.Module = FString(GetRegisteringModule());
    Panels.Add(MoveTemp(Panel));
    ++Revision;
}

void MUIPanelRegistry::Unregister(FStringView Id)
{
    const FUIPanel* const Panel = Find(Id);
    if (Panel == nullptr)
    {
        return;
    }

    // Keep the state, so the panel opens the same way when it registers again
    (Panel->bOpen ? SavedOpen : SavedClosed).Add(Panel->Desc.Id);
    (Panel->bOpen ? SavedClosed : SavedOpen).Remove(Panel->Desc.Id);
    Panels.RemoveAt(static_cast<int32>(Panel - Panels.GetData()));
    ++Revision;
}

void MUIPanelRegistry::SetOpen(FStringView Id, bool bOpen)
{
    FUIPanel* const Panel = Find(Id);
    if (Panel != nullptr && Panel->bOpen != bOpen)
    {
        Panel->bOpen = bOpen;
        ++Revision;
    }
}

void MUIPanelRegistry::CreateOnce(FStringView Id)
{
    FUIPanel* const Panel = Find(Id);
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

const FUIPanel* MUIPanelRegistry::Find(FStringView Id) const
{
    return Panels.FindByPredicate([Id](const FUIPanel& Panel)
    {
        return Panel.Desc.HasId(Id);
    });
}

FUIPanel* MUIPanelRegistry::Find(FStringView Id)
{
    return const_cast<FUIPanel*>(static_cast<const MUIPanelRegistry&>(*this).Find(Id));
}

const FUIPanelDesc* MUIPanelRegistry::FindDesc(FStringView Id) const
{
    const FUIPanel* const Panel = Find(Id);
    return Panel != nullptr ? &Panel->Desc : nullptr;
}

bool MUIPanelRegistry::IsOpen(FStringView Id) const
{
    const FUIPanel* const Panel = Find(Id);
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
