#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Types/FToolViewInput.h"
#include "SplineEditor/SplinePanel/Types/FSplinePanelData.h"
#include "World/Splines/Types/FSplinePoint.h"

// Draws and changes the spline of the selected entity in the viewport, one undo step for each click or drag
class LSplineEditsLibrary final
{
public: // Functions
    LSplineEditsLibrary() = delete;

    /** Works the handles with Input, or draws while the spline tool has the button; true when it takes the button */
    static bool HandleInput(FSplinePanelData& Data, class IEditorContext& Editor, const FToolViewInput& Input);

    /** The line, its width and its handles */
    static void AddShapes(const FSplinePanelData& Data, class IEditorContext& Editor, FColor Color, TArray<struct FDebugShape>& Out);

    /** The selected entity when it has a spline; invalid otherwise */
    [[nodiscard]] static FEntity FindEntity(const class IEditorContext& Editor);

    /** True while clicks in the viewport add points */
    [[nodiscard]] static bool IsDrawing(const class IEditorContext& Editor);

    /** Has clicks in the viewport add points to the selected spline, or stops that */
    static void SetDrawing(class IEditorContext& Editor, bool bDrawing);

    /** Puts Point into the spline of Entity before point Index, as one step to undo; at the end for IndexNone */
    static void AddPoint(class IEditorContext& Editor, FEntity Entity, const FSplinePoint& Point, int32 Index = IndexNone);

    /** Takes point Index out of the spline of Entity, as one step to undo */
    static void RemovePoint(class IEditorContext& Editor, FEntity Entity, int32 Index);

    /** Changes the spline of Entity with Change, as one step to undo that is called Title */
    static void Change(class IEditorContext& Editor, FEntity Entity, FStringView Title,
        const TFunction<void(struct CSplineComponent&)>& Change);

private: // Functions
    /** Draws: shows where the next point goes, and adds it with a press */
    static void Draw(FSplinePanelData& Data, class IEditorContext& Editor, const FToolViewInput& Input, bool bPressed);

    /** The handle under the mouse */
    [[nodiscard]] static FSplineSpot FindSpot(const FSplinePanelData& Data, const FToolViewInput& Input);

    /** Takes hold of the handle under the mouse */
    static void BeginDrag(FSplinePanelData& Data, class IEditorContext& Editor, const FToolViewInput& Input);

    /** Moves what is held to where the mouse is */
    static void UpdateDrag(FSplinePanelData& Data, class IEditorContext& Editor, const FToolViewInput& Input);

    /** Lets go, and keeps one undo step when something moved; bCancel takes the drag back instead */
    static void EndDrag(FSplinePanelData& Data, class IEditorContext& Editor, bool bCancel);

    /** The place under the mouse for something on Entity's spline */
    [[nodiscard]] static TOptional<FVector> FindPlace(
        class IEditorContext& Editor, FEntity Entity, const FToolViewInput& Input);

    /** Where the sight line meets the flat plane at the height of Point */
    [[nodiscard]] static TOptional<FVector> FindFlat(const FToolViewInput& Input, const FVector& Point);

    /** The two ends of the line across point Index of Entity's spline, in the world */
    static void GetWidthEnds(FEntity Entity, int32 Index, FVector& OutLeft, FVector& OutRight);
};
