#pragma once

#include "CoreMinimal.h"
#include "Developer/UIInspector/Data/FUIInspectorData.h"
#include "Developer/UIInspector/Data/FUIInspectorRow.h"
#include "Reflection/ReflectionTypes.h"
#include "Style/StyleNames.h"
#include "UI/Data/FUIWidgetRecord.h"

// Logic of the UI inspector: finds the widget at a point and describes it
class FUIInspector final
{
public: // Variables
    /** The setting that names the code editor: a command line with {File} and {Line} */
    static constexpr FStringView CodeEditorSetting = FStringView("ui.CodeEditor");

public: // Functions
    FUIInspector() = delete;

    /** The point that "x,y" names, in pixels of the window */
    [[nodiscard]] static TResult<FVector2> ParsePoint(FStringView Text);

    /** Indices of the widget at Point and its containers, outermost first */
    [[nodiscard]] static TArray<int32> FindPathAt(TArrayView<const FUIWidgetRecord> Widgets, FVector2 Point);

    /** The indices of Widget and of every container that holds it, outermost first; empty for -1 */
    [[nodiscard]] static TArray<int32> GetPathTo(TArrayView<const FUIWidgetRecord> Widgets, int32 Widget);

    /** One line about the Path widget and its containers */
    [[nodiscard]] static FString DescribeWidget(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path);

    /** One line per Path widget, outermost first */
    [[nodiscard]] static FString DescribePath(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path);

    /** The program and arguments that open Line of File, from CodeEditor */
    [[nodiscard]] static TArray<FString> GetCodeEditorArguments(FStringView CodeEditor, FStringView File, int32 Line);

    /** The file name of the program of the CodeEditor command line, such as "code" */
    [[nodiscard]] static FString GetCodeEditorName(FStringView CodeEditor);

    /** Opens Line of File with the CodeEditor command line. Returns what it opened, for people */
    [[nodiscard]] static TResult<FString> OpenCode(FStringView CodeEditor, FStringView File, int32 Line);

    /** Keeps the line Open Code opens for Widget in Data; none for null */
    static void SetShown(FUIInspectorData& Data, const FUIWidgetRecord* Widget);

    /** File name from its Engine or Projects folder on; the whole name when it has neither */
    [[nodiscard]] static FStringView GetShortFile(FStringView File);

    /** The state words of Widget, such as "hovered focused", or "-" when it has none */
    [[nodiscard]] static FString DescribeState(const FUIWidgetRecord& Widget);

    /** A text naming Widget among its siblings across frames: its type, id and drawing line */
    [[nodiscard]] static FString GetWidgetKey(const FUIWidgetRecord& Widget);

    /** Starts a pick when bPicking, else ends the one going on */
    static void SetPicking(FUIInspectorData& Data, bool bPicking);

    /** Picks the widget at the end of Path and folds the tree back to its path */
    static void Pick(FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path);

    /** Indices of the picked widget and its containers, outermost first */
    [[nodiscard]] static TArray<int32> FindPicked(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets);

    /** The widget tree rows: every window plus the widgets in each open row */
    [[nodiscard]] static TArray<FUIInspectorRow> GetRows(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets,
        TArrayView<const int32> Picked);

    /** True when the tree should scroll to Row */
    [[nodiscard]] static bool TakeReveal(FUIInspectorData& Data, const FUIInspectorRow& Row);

    /** The widget shown and its containers: the one under Mouse while picking, else Picked */
    [[nodiscard]] static TArray<int32> GetShown(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets,
        TArrayView<const int32> Picked, TOptional<FVector2> Mouse);

    /** Folds an open row or unfolds a folded one */
    static void ToggleFold(FUIInspectorData& Data, const FUIInspectorRow& Row);

    /** The icon of a type of widget: windows, containers, text and controls each have their own */
    [[nodiscard]] static EUIIcon GetTypeIcon(FStringView Type);

    /** The padding token Widget reads, such as "FramePadding", or empty when it reads none */
    [[nodiscard]] static FStringView FindPaddingToken(const FUIWidgetRecord& Widget);

    /** The value of the padding token Token in Metrics, in design pixels */
    [[nodiscard]] static FVector2 GetPadding(FStringView Token, const struct FUIMetrics& Metrics);

    /** The style tokens Widget reads, in order, such as "Field" and "FramePadding" */
    [[nodiscard]] static TArray<FStringView> GetTokens(const FUIWidgetRecord& Widget);

    /** Style token Token as text, such as "#RRGGBB"; unset if no such token */
    [[nodiscard]] static TOptional<FString> GetTokenText(const struct FUIStyle& Style, FStringView Token);

    /** The color of Token in Style; unset when Token is no color */
    [[nodiscard]] static TOptional<FColor> GetTokenColor(const struct FUIStyle& Style, FStringView Token);

    /** Sets Token from Text in GetTokenText's form; false for a bad value */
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
    /** The address of the token Token in Style and its type; null when it has none */
    [[nodiscard]] static void* FindToken(struct FUIStyle& Style, FStringView Token, EPropertyType& OutType);

    /** The size Text writes, when it is one from 0 to 120 */
    [[nodiscard]] static TOptional<float> ParseSize(FStringView Text);

    /** Adds the rows of the children of Parent at Depth, and theirs while they are open */
    static void AddRows(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Picked,
        const TArray<TArray<int32>>& Children, int32 Parent, int32 Depth, FStringView ParentKey, TArray<FUIInspectorRow>& OutRows);
};
