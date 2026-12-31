#pragma once

#include "Assets/Types/FAssetId.h"
#include "Authoring/Graphs/Types/FGraphPicture.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Objects/MStructObject.h"
#include "EditorFramework/Graphs/Objects/MGraphPane.h"
#include "EditorFramework/Graphs/Types/FGraphViewState.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"
#include "World/Graphs/Types/GraphKindTypes.h"

// A pane of modules in a graph window
struct FGraphEditorPane final
{
    /** Its name on its tab */
    FString Title;

    /** What draws it */
    TUniquePtr<MGraphPane> Pane;
};

// The graph editor's state. Its library writes it; its view reads it to draw
struct FGraphEditorData final
{
    /** The asset that is open */
    FAssetId Asset;

    /** The kind of its graph */
    const struct FGraphKindDesc* Kind = nullptr;

    /** Why the file cannot be read; empty when it can */
    FString Problem;

    /** The graph, with a change of a field that is being made */
    MStructObject Values;

    /** True when the file does not have the last change yet */
    bool bChanged = false;

    /** The nodes whose values changed in their boxes and which the file does not have yet */
    TArray<FString> Edited;

    /** True when the asset cannot change, such as one of a module */
    bool bReadOnly = false;

    /** The group or node whose inside shows; empty for the top */
    FString Level;

    /** The picture of that level */
    FGraphPicture Picture;

    /** The nodes that show all of their values, by their ids */
    TArray<FString> Unfolded;

    /** What is wrong with the graph */
    TArray<FGraphProblem> Problems;

    /** How a person looks at it, and what is chosen */
    FGraphViewState View;

    /** What modules add at the left */
    TArray<FGraphEditorPane> Panes;

    /** How many of them have a panel; these come first */
    int32 PanelCount = 0;

    /** The one that shows, false in bShowPane while all are hidden, and their width in UI pixels */
    int32 Pane = 0;
    bool bShowPane = true;
    float PaneWidth = 250.0f;

    /** The part whose fields show. It follows what is chosen a frame later, so that a field that is left writes to its own part */
    FString Shown;

    /** What opened the menu: where it is and what it is about */
    FGraphEvent Pending;

    /** The rows of the open menu, and true while it has a search */
    TArray<FMenuItem> Menu;
    bool bSearchMenu = false;

    /** True to open the menu in this frame */
    bool bOpenMenu = false;
};
