#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Registries/MRegistry.h"
#include "UI/Types/FUIPanel.h"
#include "UI/Types/FUIPanelDesc.h"
#include "UI/Types/FUIPanelState.h"
#include "UI/Types/UITypes.h"

// The panels the UI draws, docked or floating
class MUIPanelRegistry final : public MRegistry
{
public: // Functions
    /** Makes an empty registry that takes panels at any time */
    MUIPanelRegistry() { bRegistersAfterFreeze = true; }

    /** Adds a panel; checks its id is new, naming both modules otherwise */
    void Register(FUIPanelDesc Desc);

    /** An id equal to Id whose text the registry keeps while it lives */
    [[nodiscard]] FName KeepId(FName Id);

    /** Removes the panel Id. Does nothing when there is none */
    void Unregister(FName Id);

    /** Opens or closes the panel Id */
    void SetOpen(FName Id, bool bOpen);

    /** Changes the title on the tab of the panel Id, such as after a rename */
    void SetTitle(FName Id, FStringView Title);

    /** Runs the Create of the panel Id when it has not run yet */
    void CreateOnce(FName Id);

    /** True when the panel Id is registered and open */
    [[nodiscard]] bool IsOpen(FName Id) const;

    /** The registered panel Id, or under one of its old ids, or null */
    [[nodiscard]] const FUIPanel* FindPanel(FName Id) const;

    /** The registered panel Id, or under one of its old ids, or null, to change */
    [[nodiscard]] FUIPanel* FindPanel(FName Id);

    /** The description of the registered panel Id, or null */
    [[nodiscard]] const FUIPanelDesc* FindDesc(FName Id) const;

    /** True when at least one panel is open */
    [[nodiscard]] bool HasOpenPanels() const;

    /** The panels, in the order they were registered */
    [[nodiscard]] const TArray<FUIPanel>& GetPanels() const { return Panels; }

    /** A number that changes whenever a panel is registered, removed, opened or closed */
    [[nodiscard]] uint64 GetRevision() const { return Revision; }

    /** The open state of every panel known, for saving */
    [[nodiscard]] FUIPanelState SaveState() const;

    /** Restores a saved state for current and later panels; ids of unknown panels are kept */
    void LoadState(const FUIPanelState& State);

    /** Forgets the saved state: every panel goes back to being open or closed as its description wants */
    void ResetState();

    /** True when a saved state was loaded or a panel was opened or closed */
    [[nodiscard]] bool HasSavedState() const { return !SavedOpen.IsEmpty() || !SavedClosed.IsEmpty(); }

private: // Variables
    /** The panels, in the order they were registered */
    TArray<FUIPanel> Panels;

    /** The text of every id kept, by its name hash; never removed, so names that view it stay valid */
    TMap<uint64, TUniquePtr<FString>> KeptIds;

    /** Ids saved as open */
    TSet<FString> SavedOpen;

    /** Ids saved as closed */
    TSet<FString> SavedClosed;

    /** Changes whenever the panels or their open state change */
    uint64 Revision = 0;
};
