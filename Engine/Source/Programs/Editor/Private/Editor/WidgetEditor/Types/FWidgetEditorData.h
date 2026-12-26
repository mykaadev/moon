#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "GameUI/Objects/MWidgetScreen.h"
#include "GameUI/Types/GameUITypes.h"

// What the mouse does to the chosen widget
enum class EWidgetDrag : uint8
{
    None,
    Move,
    Resize,
};

// A picture size that the designer shows the screen at
struct FWidgetResolution final
{
    /** Its name, such as 1080p */
    FStringView Name;

    /** What uses it */
    FStringView Summary;

    /** Its size in pixels */
    FVector2 Size;
};

// One name that the widgets give, with the value that the designer shows for it
struct FWidgetPreviewView final
{
    /** The name, and what it stands for */
    FWidgetBindingName Binding;

    /** Where the game gets the value */
    FString Source;

    /** True when it names a component's property that is not there */
    bool bWrong = false;
};

// The widget editor's state. Its library writes it; its view reads it to draw
struct FWidgetEditorData final
{
    /** The .widget file that is open */
    FAssetId Asset;

    /** Why the file cannot be read; empty when it can */
    FString Problem;

    /** The screen, with a change that is being made; null when the file cannot be read */
    TUniquePtr<MWidgetScreen> Screen;

    /** The chosen widget, by its place in the tree; IndexNone for the screen itself */
    int32 Selected = IndexNone;

    /** True when the file does not have the last change yet */
    bool bChanged = false;

    /** The picture size it is shown at, by its place among the resolutions */
    int32 Resolution = 0;

    /** True while the area that every display shows is outlined */
    bool bSafeArea = true;

    /** The names that the widgets give */
    TArray<FWidgetPreviewView> Names;

    /** The values that the designer shows for the names */
    FWidgetBindings Preview;

    /** Points on the display per unit of the screen, as last drawn */
    float PictureScale = 1.0f;

    /** Where the picture was pressed in the last frame; it waits a frame, so that a field that is left stores its text in the old widget */
    TOptional<FVector2> Press;

    /** What the mouse does now */
    EWidgetDrag Drag = EWidgetDrag::None;

    /** How far the mouse went since the press, in units of the screen */
    FVector2 Dragged;

    /** The widget's offset and size before the drag; a size of 0 fits the words */
    FVector2 OffsetBefore;
    FVector2 SizeBefore;

    /** The size on the picture before the drag, in units of the screen, which a resize starts from */
    FVector2 ShownBefore;

    /** The registry's change count when the editor last looked for changed files */
    uint64 SeenChanges = 0;
};
