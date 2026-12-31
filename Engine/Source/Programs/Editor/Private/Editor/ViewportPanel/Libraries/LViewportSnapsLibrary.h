#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"

// The gizmo's three snaps: whether each is on and its step size, kept in the user's settings
class LViewportSnapsLibrary final
{
public: // Functions
    LViewportSnapsLibrary() = delete;

    /** The smallest size that a snap can have */
    static constexpr float SmallestSize = 0.001f;

    /** The snaps, in the bar's order */
    static constexpr EViewportSnap Snaps[] = {EViewportSnap::Location, EViewportSnap::Rotation, EViewportSnap::Scale};

    /** Registers the settings that keep the sizes between runs */
    static void RegisterSettings(FViewportData& Data, class MEditor& Editor);

    /** Takes the settings away again */
    static void UnregisterSettings(class MEditor& Editor);

    /** Registers the commands that switch a snap and choose its size */
    static void RegisterCommands(class MEditorTool& Tool, FViewportData& Data, class MEditor& Editor);

    /** True while Snap is on */
    [[nodiscard]] static bool IsOn(const FViewportData& Data, EViewportSnap Snap);

    /** Switches Snap on or off */
    static void Toggle(FViewportData& Data, EViewportSnap Snap);

    /** The snap that the tool in use follows; the one of moves while the tool only selects */
    [[nodiscard]] static EViewportSnap GetSnapOfTool(const FViewportData& Data);

    /** The size of Snap's steps: centimeters, degrees or a scale */
    [[nodiscard]] static float GetSize(const FViewportData& Data, EViewportSnap Snap);

    /** Keeps Size for Snap in the user's settings and switches the snap on; the text that says so */
    static FCommandResult SetSize(FViewportData& Data, class MEditor& Editor, EViewportSnap Snap, float Size);

    /** What the bar and its menu show for Snap */
    [[nodiscard]] static FViewportSnapView Describe(const FViewportData& Data, EViewportSnap Snap);

    /** The next size of Sizes after Size, up or down; Size itself past the last one */
    [[nodiscard]] static float GetNextSize(TArrayView<const float> Sizes, float Size, bool bLarger);

private:
    /** What Snap is: its names, its unit and its sizes */
    [[nodiscard]] static const struct FViewportSnapInfo& GetInfo(EViewportSnap Snap);

    /** view.snapSize: switches a snap on with a size */
    [[nodiscard]] static TResult<FCommandResult> RunSize(
        FViewportData& Data, class MEditor& Editor, const class FCommandArguments& Arguments);

    /** view.snapSmaller and view.snapLarger: the next size of the snap that the tool in use follows */
    [[nodiscard]] static FCommandResult RunStep(FViewportData& Data, class MEditor& Editor, bool bLarger);
};
