#pragma once

#include "CoreMinimal.h"
#include "Commands/CommandsTypes.h"
#include "Menus/Data/FMenuItem.h"
#include "ViewportPanel/Data/FViewportData.h"

// The gizmo's three snaps: whether each is on, and the size of its steps, which the user's settings keep
//
//     const float Step = FViewportSnaps::GetSize(Data, EViewportSnap::Location);
class FViewportSnaps final
{
public: // Functions
    FViewportSnaps() = delete;

    /** The snaps, in the bar's order */
    static constexpr EViewportSnap Snaps[] = {EViewportSnap::Location, EViewportSnap::Rotation, EViewportSnap::Scale};

    /** Registers the settings that keep the sizes between runs */
    static void RegisterSettings(FViewportData& Data, class MEditor& Editor);

    /** Takes the settings away again */
    static void UnregisterSettings(class MEditor& Editor);

    /** Registers the commands that choose a snap's size */
    static void RegisterCommands(class MEditorTool& Tool, FViewportData& Data, class MEditor& Editor);

    /** True while Snap is on */
    [[nodiscard]] static bool IsOn(const FViewportData& Data, EViewportSnap Snap);

    /** Switches Snap on or off */
    static void Toggle(FViewportData& Data, EViewportSnap Snap);

    /** The size of Snap's steps: centimeters, degrees or a scale */
    [[nodiscard]] static float GetSize(const FViewportData& Data, EViewportSnap Snap);

    /** What the bar shows for Snap */
    [[nodiscard]] static FViewportSnapView Describe(const FViewportData& Data, EViewportSnap Snap);

    /** The menu of Snap's sizes */
    [[nodiscard]] static TArray<FMenuItem> BuildMenu(const FViewportData& Data, class MEditor& Editor, EViewportSnap Snap);

    /** The next size of Sizes after Size, up or down; Size itself past the last one */
    [[nodiscard]] static float GetNextSize(TArrayView<const float> Sizes, float Size, bool bLarger);

private:
    /** What Snap is: its names, its unit and its sizes */
    [[nodiscard]] static const struct FViewportSnapInfo& GetInfo(EViewportSnap Snap);

    /** view.snapSize: switches a snap on with a size */
    [[nodiscard]] static TResult<FCommandResult> RunSize(
        FViewportData& Data, class MEditor& Editor, const class MCommandArguments& Arguments);

    /** view.snapSmaller and view.snapLarger: the next size of the snap that the tool in use follows */
    [[nodiscard]] static FCommandResult RunStep(FViewportData& Data, class MEditor& Editor, bool bLarger);

    /** Keeps Size for Snap in the user's settings and switches the snap on; the text that says so */
    [[nodiscard]] static FCommandResult SetSize(FViewportData& Data, class MEditor& Editor, EViewportSnap Snap, float Size);
};
