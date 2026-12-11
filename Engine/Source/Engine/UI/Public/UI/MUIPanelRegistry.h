#pragma once

#include "CoreMinimal.h"
#include "Modules/MRegistry.h"
#include "UI/Data/FUIPanel.h"
#include "UI/Data/FUIPanelDesc.h"
#include "UI/Data/FUIPanelState.h"
#include "UI/UITypes.h"

// The panels that the UI draws, docked or floating. The UI module makes it; tools and games add
// their panels when they start and remove them when they stop, so it takes panels after the
// registries froze
class MUIPanelRegistry final : public MRegistry
{
public: // Functions
    /** Makes an empty registry that takes panels at any time */
    MUIPanelRegistry() { bRegistersAfterFreeze = true; }

    /** Adds a panel. Checks that its id is new, naming both modules otherwise */
    void Register(FUIPanelDesc Desc);

    /** Removes the panel Id. Does nothing when there is none */
    void Unregister(FStringView Id);

    /** Opens or closes the panel Id */
    void SetOpen(FStringView Id, bool bOpen);

    /** Runs the Create of the panel Id when it has not run yet */
    void CreateOnce(FStringView Id);

    /** True when the panel Id is registered and open */
    [[nodiscard]] bool IsOpen(FStringView Id) const;

    /** The registered panel Id, or under one of its old ids, or null */
    [[nodiscard]] const FUIPanel* Find(FStringView Id) const;

    /** The registered panel Id, or under one of its old ids, or null, to change */
    [[nodiscard]] FUIPanel* Find(FStringView Id);

    /** The description of the registered panel Id, or null */
    [[nodiscard]] const FUIPanelDesc* FindDesc(FStringView Id) const;

    /** True when at least one panel is open */
    [[nodiscard]] bool HasOpenPanels() const;

    /** The panels, in the order they were registered */
    [[nodiscard]] const TArray<FUIPanel>& GetPanels() const { return Panels; }

    /** A number that changes whenever a panel is registered, removed, opened or closed */
    [[nodiscard]] uint64 GetRevision() const { return Revision; }

    /** The open state of every panel known, for saving */
    [[nodiscard]] FUIPanelState SaveState() const;

    /** Restores a saved state. Applies to the panels registered now and to those that register later; ids of unknown panels are kept */
    void LoadState(const FUIPanelState& State);

    /** Forgets the saved state: every panel goes back to being open or closed as its description wants */
    void ResetState();

    /** True when a saved state was loaded or a panel was opened or closed, so the panels are no longer as their defaults left them */
    [[nodiscard]] bool HasSavedState() const { return !SavedOpen.IsEmpty() || !SavedClosed.IsEmpty(); }

private: // Variables
    /** The panels, in the order they were registered */
    TArray<FUIPanel> Panels;

    /** Ids saved as open */
    TSet<FString> SavedOpen;

    /** Ids saved as closed */
    TSet<FString> SavedClosed;

    /** Changes whenever the panels or their open state change */
    uint64 Revision = 0;
};
