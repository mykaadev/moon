#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIWidgetRecord.h"

// The logic of the UI inspector: finds the widget at a point of the screen among the widgets
// of a frame, and describes it and the containers that hold it
//
//     const TArray<int32> Path = FUIInspector::FindPathAt(Recorder.GetLastFrame(), {120.0f, 48.0f});
//     const FString Report = FUIInspector::DescribePath(Recorder.GetLastFrame(), Path);
class FUIInspector final
{
public: // Functions
    FUIInspector() = delete;

    /** The widget recorder of the UI being drawn, or null in a program that draws no UI */
    [[nodiscard]] static class MUIWidgetRecorder* FindRecorder();

    /** The indices of the widget at Point and of every container that holds it, outermost first; empty when no widget is there. The smallest widget at Point wins, and of two the same size the one drawn later */
    [[nodiscard]] static TArray<int32> FindPathAt(TArrayView<const FUIWidgetRecord> Widgets, FVector2 Point);

    /** One line about the widget at the end of Path and its containers, such as "DragFloat 'Location.0' in Window 'Details' › Properties 'Transform'" */
    [[nodiscard]] static FString DescribeWidget(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path);

    /** Every widget of Path on its own lines, outermost first: kind, id, box, state, style tokens and the line that drew it */
    [[nodiscard]] static FString DescribePath(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path);

    /** File from its Engine or Projects folder on, such as "Engine/Source/Engine/UI/Private/UI/Widgets/SUI.cpp"; the whole name when it has neither */
    [[nodiscard]] static FStringView GetShortFile(FStringView File);

    /** The state words of Widget, such as "hovered focused", or "-" when it has none */
    [[nodiscard]] static FString DescribeState(const FUIWidgetRecord& Widget);
};
