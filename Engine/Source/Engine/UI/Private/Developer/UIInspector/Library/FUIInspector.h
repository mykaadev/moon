#pragma once

#include "CoreMinimal.h"
#include "Developer/UIInspector/Data/FUIInspectorData.h"
#include "Developer/UIInspector/Data/FUIInspectorRow.h"
#include "Reflection/ReflectionTypes.h"
#include "Style/StyleNames.h"
#include "UI/Data/FUIWidgetRecord.h"

// The logic of the UI inspector: finds the widget at a point of the screen among the widgets
// of a frame, describes it and the containers that hold it, and changes the style tokens it
// reads for as long as the program runs
//
//     const TArray<int32> Path = FUIInspector::FindPathAt(Recorder.GetLastFrame(), {120.0f, 48.0f});
//     const FString Report = FUIInspector::DescribePath(Recorder.GetLastFrame(), Path);
class FUIInspector final
{
public: // Variables
    /** The setting that names the code editor: a command line where {File} and {Line} stand for the line to open */
    static constexpr FStringView CodeEditorSetting{"ui.CodeEditor"};

public: // Functions
    FUIInspector() = delete;

    /** The context of the UI being drawn, or null in a program that draws no UI */
    [[nodiscard]] static class MUIContext* FindContext();

    /** The widget recorder of the UI being drawn, or null in a program that draws no UI */
    [[nodiscard]] static class MUIWidgetRecorder* FindRecorder();

    /** The indices of the widget at Point and of every container that holds it, outermost first; empty when no widget is there. Only the windows in front at Point count; among their widgets the smallest wins, and of two the same size the one drawn later */
    [[nodiscard]] static TArray<int32> FindPathAt(TArrayView<const FUIWidgetRecord> Widgets, FVector2 Point);

    /** The indices of Widget and of every container that holds it, outermost first; empty for -1 */
    [[nodiscard]] static TArray<int32> GetPathTo(TArrayView<const FUIWidgetRecord> Widgets, int32 Widget);

    /** One line about the widget at the end of Path and its containers, such as "DragFloat 'Location.0' in Window 'Details' › Properties 'Transform'" */
    [[nodiscard]] static FString DescribeWidget(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path);

    /** Every widget of Path on its own lines, outermost first: kind, id, box, state, style tokens, more facts, the line of the file that lays it out and the line that drew it */
    [[nodiscard]] static FString DescribePath(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path);

    /** The program and arguments that open Line of File, from CodeEditor: its words, with {File} and {Line} replaced */
    [[nodiscard]] static TArray<FString> GetCodeEditorArguments(FStringView CodeEditor, FStringView File, int32 Line);

    /** The code editor setting's command line, or empty when there is none */
    [[nodiscard]] static FString GetCodeEditor();

    /** The file name of the code editor's program, such as "code"; empty when none is set */
    [[nodiscard]] static FString GetCodeEditorName();

    /** Opens Line of File in the code editor that the code editor setting names. Returns what it opened, for people */
    [[nodiscard]] static TResult<FString> OpenCode(FStringView File, int32 Line);

    /** Keeps the line Open Code opens for Widget in Data: the line of the file that lays it out, else the line of code that drew it; none for null */
    static void SetShown(FUIInspectorData& Data, const FUIWidgetRecord* Widget);

    /** File from its Engine or Projects folder on, such as "Engine/Source/Engine/UI/Private/UI/Widgets/SUI.cpp"; the whole name when it has neither */
    [[nodiscard]] static FStringView GetShortFile(FStringView File);

    /** The state words of Widget, such as "hovered focused", or "-" when it has none */
    [[nodiscard]] static FString DescribeState(const FUIWidgetRecord& Widget);

    /** A text that names Widget among the widgets beside it from frame to frame: its kind, id and the line that drew it */
    [[nodiscard]] static FString GetWidgetKey(const FUIWidgetRecord& Widget);

    /** Picks the widget at the end of Path, which ends a pick going on and folds the tree back to its path */
    static void Pick(FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path);

    /** The indices of the picked widget and of its containers in Widgets, outermost first; as far as it is found, so empty when nothing is picked or its window is gone */
    [[nodiscard]] static TArray<int32> FindPicked(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets);

    /** The rows of the widget tree: every window, and the widgets inside each open row. A row is open when it holds the picked widget, unless the user folded it */
    [[nodiscard]] static TArray<FUIInspectorRow> GetRows(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets,
        TArrayView<const int32> Picked);

    /** True once for the row of a new pick, and in every frame for the row under the mouse while picking; the tree scrolls to it */
    [[nodiscard]] static bool TakeReveal(FUIInspectorData& Data, const FUIInspectorRow& Row);

    /** The widget the panel shows and its containers: while picking, the one under Mouse (unset over the panel itself); else, or with none there, Picked */
    [[nodiscard]] static TArray<int32> GetShown(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets,
        TArrayView<const int32> Picked, TOptional<FVector2> Mouse);

    /** Folds an open row or unfolds a folded one */
    static void ToggleFold(FUIInspectorData& Data, const FUIInspectorRow& Row);

    /** The icon of a kind of widget: windows, containers, text and controls each have their own */
    [[nodiscard]] static EUIIcon GetKindIcon(FStringView Kind);

    /** The padding token Widget reads, such as "FramePadding", or empty when it reads none */
    [[nodiscard]] static FStringView FindPaddingToken(const FUIWidgetRecord& Widget);

    /** The value of the padding token Token in Metrics, in design pixels */
    [[nodiscard]] static FVector2 GetPadding(FStringView Token, const struct FUIMetrics& Metrics);

    /** The style tokens Widget reads, in order, such as "Field" and "FramePadding" */
    [[nodiscard]] static TArray<FStringView> GetTokens(const FUIWidgetRecord& Widget);

    /** The value of the style token Token in Style as text: "#RRGGBB" for a color ("#RRGGBBAA" when see-through), "8, 6" for a pair of sizes, "3" for a size; unset when Style has no such token */
    [[nodiscard]] static TOptional<FString> GetTokenText(const struct FUIStyle& Style, FStringView Token);

    /** The color of Token in Style; unset when Token is no color */
    [[nodiscard]] static TOptional<FColor> GetTokenColor(const struct FUIStyle& Style, FStringView Token);

    /** Sets Token in Style to the value Text writes, in the form GetTokenText gives; false, with Style unchanged, when Text writes no value of the token's kind or a size outside 0 to 120 */
    static bool SetToken(struct FUIStyle& Style, FStringView Token, FStringView Text);

    /** Keeps Text as the user's value of Token, and Token's value in Style before its first change */
    static void EditToken(FUIInspectorData& Data, const struct FUIStyle& Style, FStringView Token, FStringView Text);

    /** The text the user gave Token, or its value in Style when they gave none */
    [[nodiscard]] static FString GetTokenEdit(const FUIInspectorData& Data, const struct FUIStyle& Style, FStringView Token);

    /** True when the user gave Token a text other than its value before the first change */
    [[nodiscard]] static bool IsTokenChanged(const FUIInspectorData& Data, FStringView Token);

    /** Puts Token in Style back to its value before the first change, and forgets the change */
    static void ResetToken(FUIInspectorData& Data, struct FUIStyle& Style, FStringView Token);

    /** Puts every changed token in Style back, and forgets the changes */
    static void ResetTokens(FUIInspectorData& Data, struct FUIStyle& Style);

    /** Sets every changed token with a valid value in Style. True when Style changed */
    [[nodiscard]] static bool ApplyTokenEdits(const FUIInspectorData& Data, struct FUIStyle& Style);

private:
    /** The address of the token Token in Style and its kind of value; null when Style has no such token */
    [[nodiscard]] static void* FindToken(struct FUIStyle& Style, FStringView Token, EPropertyKind& OutKind);

    /** The size Text writes, when it is one from 0 to 120 */
    [[nodiscard]] static TOptional<float> ParseSize(FStringView Text);

    /** Adds the rows of the children of Parent (-1 for the windows) at Depth, and theirs while they are open */
    static void AddRows(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Picked,
        const TArray<TArray<int32>>& Children, int32 Parent, int32 Depth, FStringView ParentKey, TArray<FUIInspectorRow>& OutRows);
};
