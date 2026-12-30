#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// What the editor hides in its viewport, and what the viewport cannot pick. A mark holds for the children too, and a game never sees it
class MEditorMarks final
{
public: // Functions
    /** True when Entity, or one of its parents, is hidden */
    [[nodiscard]] bool IsHidden(FEntity Entity) const { return IsMarked(Hidden, Entity); }

    /** Hides Entity, or shows it again */
    void SetHidden(FEntity Entity, bool bHidden);

    /** Hides these entities of World, and shows every other of it */
    void HideOnly(const class MWorld& World, TArrayView<const FEntity> Entities);

    /** How many times what is hidden changed, so views know to look again */
    [[nodiscard]] uint32 GetHiddenChanges() const { return HiddenChanges; }

    /** True when Entity, or one of its parents, is locked */
    [[nodiscard]] bool IsLocked(FEntity Entity) const { return IsMarked(Locked, Entity); }

    /** Keeps the viewport from picking Entity, or lets it again */
    void SetLocked(FEntity Entity, bool bLocked);

    /** The entities that are locked themselves */
    [[nodiscard]] const TSet<FEntity>& GetLocked() const { return Locked; }

private: // Functions
    /** True when Entity, or one of its parents, is in Marked */
    [[nodiscard]] static bool IsMarked(const TSet<FEntity>& Marked, FEntity Entity);

    /** Puts Entity into Marked, or takes it out */
    static void Mark(TSet<FEntity>& Marked, FEntity Entity, bool bMarked);

private: // Variables
    /** The hidden entities, and how many times they changed */
    TSet<FEntity> Hidden;
    uint32 HiddenChanges = 0;

    /** The entities that the viewport cannot pick */
    TSet<FEntity> Locked;
};
