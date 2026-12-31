#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/FKindChoice.h"
#include "Editor/WidgetEditor/Types/FWidgetEditorData.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"

// The widget editor: adds, places and binds the widgets of a screen of game UI
class LWidgetEditorLibrary final
{
public: // Functions
    LWidgetEditorLibrary() = delete;

    /** Makes the screen from its file, its styles and its fonts; the chosen widget stays so when its name is still there */
    [[nodiscard]] static TResult<void> Load(FWidgetEditorData& Data, class MEditor& Editor);

    /** True once after the file, a style file or a font changed on the disk, also while the editor did not show */
    [[nodiscard]] static bool IsOutdated(FWidgetEditorData& Data, class MEditor& Editor);

    /** The text of the widgets, each with its own name; Before is what the file says now, whose comment stays */
    [[nodiscard]] static FString Write(FWidgetEditorData& Data, const FString& Before);

    /** Marks the widgets as changed and looks at their names again */
    static void MarkChanged(FWidgetEditorData& Data, class MEditor& Editor);

    /** The chosen widget, or null */
    [[nodiscard]] static FWidgetNode* FindSelected(FWidgetEditorData& Data);

    /** The sizes that the designer shows the screen at */
    [[nodiscard]] static TArrayView<const FWidgetResolution> GetResolutions();

    /** The menu of every widget that can be added */
    [[nodiscard]] static TArray<FMenuItem> BuildAddMenu();

    /** The menu of the chosen widget */
    [[nodiscard]] static TArray<FMenuItem> BuildWidgetMenu(FWidgetEditorData& Data);

    /** Runs an item of one of the menus */
    [[nodiscard]] static TResult<FString> RunMenuItem(FWidgetEditorData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** Deletes the chosen widget and the widgets in it */
    static void Delete(FWidgetEditorData& Data, class MEditor& Editor);

    /** Copies the chosen widget and the widgets in it */
    static void Duplicate(FWidgetEditorData& Data, class MEditor& Editor);

    /** Puts the widget at Index in the one at Parent, or in the screen with IndexNone */
    static void PutIn(FWidgetEditorData& Data, class MEditor& Editor, int32 Index, int32 Parent);

    /** Chooses the widget in front at Point on the picture, or the screen */
    static void SelectAt(FWidgetEditorData& Data, FVector2 Point);

    /** Starts moving or resizing the chosen widget */
    static void StartDrag(FWidgetEditorData& Data, EWidgetDrag Drag);

    /** Goes on with the drag by Delta units of the screen */
    static void DragBy(FWidgetEditorData& Data, FVector2 Delta);

    /** Ends the drag; the widget is changed when it moved */
    static void EndDrag(FWidgetEditorData& Data);

    /** Moves the chosen widget by Step units of the screen */
    static void Nudge(FWidgetEditorData& Data, FVector2 Step);

    /** Keeps the chosen widget to Anchor, right at it */
    static void SetAnchor(FWidgetEditorData& Data, EWidgetAnchor Anchor);

    /** Where the handle that resizes Rect is: the corner away from the anchor */
    [[nodiscard]] static FVector2 GetHandle(const FWidgetRect& Rect, EWidgetAnchor Anchor);

    /** The point of Parent that a widget with Anchor keeps to */
    [[nodiscard]] static FVector2 GetAnchorPoint(const FWidgetRect& Parent, EWidgetAnchor Anchor);

    /** Where the chosen widget was last drawn, the first time for one in a list; null when it was not */
    [[nodiscard]] static const FWidgetPlace* FindSelectedPlace(const FWidgetEditorData& Data);

private:
    /** Looks for the names that the widgets give, and fills in a value for each new one */
    static void FindNames(FWidgetEditorData& Data, class MEditor& Editor);

    /** Gives each new widget name a value to show */
    static void AddPreview(FWidgetBindings& Preview, const FWidgetBindingName& Binding);

    /** Adds a widget that shows Type, inside the chosen panel or list, or beside the chosen widget */
    static void Add(FWidgetEditorData& Data, class MEditor& Editor, const FKindChoice& Type);

    /** Where Anchor is along an axis, 1 for X or 3 for Y: 0 the start, 1 the middle, 2 the end */
    [[nodiscard]] static int32 GetSide(EWidgetAnchor Anchor, int32 Axis);
};
