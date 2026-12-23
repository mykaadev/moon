#pragma once

#include "CoreMinimal.h"
#include "Panels/Data/FToolViewInput.h"
#include "SplinePanel/Data/FSplinePanelData.h"

// Draws and changes the spline of the selected entity in the viewport, one undo step for each click or drag
class FSplineEdits final
{
public: // Functions
    FSplineEdits() = delete;

    /** Works the handles with Input, or draws while the spline tool has the button; true when it takes the button */
    static bool HandleInput(FSplinePanelData& Data, class MEditorContext& Editor, const FToolViewInput& Input);

    /** The line, its width and its handles */
    static void AddShapes(const FSplinePanelData& Data, class MEditorContext& Editor, FColor Color, TArray<struct FDebugShape>& Out);

    /** The selected entity when it has a spline; invalid otherwise */
    [[nodiscard]] static MEntity FindEntity(const class MEditorContext& Editor);

    /** True while clicks in the viewport add points */
    [[nodiscard]] static bool IsDrawing(const class MEditorContext& Editor);

    /** Has clicks in the viewport add points to the selected spline, or stops that */
    static void SetDrawing(class MEditorContext& Editor, bool bDrawing);

    /** Puts Point into the spline of Entity before point Index, as one step to undo; at the end for IndexNone */
    static void AddPoint(class MEditorContext& Editor, MEntity Entity, const FSplinePoint& Point, int32 Index = IndexNone);

    /** Takes point Index out of the spline of Entity, as one step to undo */
    static void RemovePoint(class MEditorContext& Editor, MEntity Entity, int32 Index);

    /** Changes the spline of Entity with Change, as one step to undo that is called Title */
    static void Change(class MEditorContext& Editor, MEntity Entity, FStringView Title,
        const TFunction<void(struct FSplineComponent&)>& Change);

private: // Functions
    /** Draws: shows where the next point goes, and adds it with a press */
    static void Draw(FSplinePanelData& Data, class MEditorContext& Editor, const FToolViewInput& Input, bool bPressed);

    /** The handle under the mouse */
    [[nodiscard]] static FSplineSpot FindSpot(const FSplinePanelData& Data, const FToolViewInput& Input);

    /** Takes hold of the handle under the mouse */
    static void BeginDrag(FSplinePanelData& Data, class MEditorContext& Editor, const FToolViewInput& Input);

    /** Moves what is held to where the mouse is */
    static void UpdateDrag(FSplinePanelData& Data, class MEditorContext& Editor, const FToolViewInput& Input);

    /** Lets go, and keeps one undo step when something moved; bCancel takes the drag back instead */
    static void EndDrag(FSplinePanelData& Data, class MEditorContext& Editor, bool bCancel);

    /** The place under the mouse for something on Entity's spline */
    [[nodiscard]] static TOptional<FVector> FindPlace(
        class MEditorContext& Editor, MEntity Entity, const FToolViewInput& Input);

    /** Where the sight line meets the flat plane at the height of Point */
    [[nodiscard]] static TOptional<FVector> FindFlat(const FToolViewInput& Input, const FVector& Point);

    /** The two ends of the line across point Index of Entity's spline, in the world */
    static void GetWidthEnds(MEntity Entity, int32 Index, FVector& OutLeft, FVector& OutRight);
};
