#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/LightsPanel/Types/FLightsData.h"
#include "Editor/LightsPanel/Types/LightsPanelTypes.h"

// What the Lights panel does: the lights of the shown world, and edits of them
class LLightsLibrary final
{
public: // Functions
    LLightsLibrary() = delete;

    /** The lights that match the search, each kind in a table */
    [[nodiscard]] static FLightsView GetView(const FLightsData& Data, class MEditor& Editor);

    /** Records the change Edit of the light Index of Table, before it is made */
    static void RecordEdit(FLightsData& Data, class MEditor& Editor, const FLightsTableView& Table, int32 Index, const FPropertyEdit& Edit);

    /** Does what happened in Table: a click selects, a double click frames, the switch turns off */
    static void Run(class MEditor& Editor, const FLightsTableView& Table, const FPropertyTableEvent& Event);

private:
    /** Adds the lights with a ComponentType to Table */
    template <typename ComponentType>
    static void AddLights(FLightsTableView& Table, class MEditor& Editor);

    /** Counts Table's lights in Count and Off, drops those that do not match Search, sorts by name */
    static void Finish(FLightsTableView& Table, FStringView Search, int32& Count, int32& Off);
};
