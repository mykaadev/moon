#include "SplineEditor/SplinePanel/Widgets/WSplinePanelWidget.h"

#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "SplineEditor/SplinePanel/Libraries/LSplineEditsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Objects/MSplinePath.h"
#include "World/Splines/Types/FSplinePoint.h"

WSplinePanelWidget::WSplinePanelWidget(IEditorContext& InEditor, FSplinePanelData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WSplinePanelWidget::Draw()
{
    const FEntity Entity = LSplineEditsLibrary::FindEntity(Editor);
    if (!Entity.IsValid())
    {
        const FEntity Selected = Editor.GetSelection();
        LUILibrary::TextWrapped("Select an entity with a Spline to draw or change its line in the viewport.", EUITone::Muted);
        if (Selected.IsValid() && !Editor.IsPlaying())
        {
            LUILibrary::Space();
            if (LUILibrary::Button(FString::Format("Add a Spline to '{}'", Selected.GetName()), EUIButton::Primary, EUIIcon::Plus))
            {
                FCommandArguments Arguments;
                Arguments.SetArgument("entity", LWorldCommandsLibrary::GetReference(Selected));
                Arguments.SetArgument("component", "Spline");
                if (Editor.RunCommand("component.add", Arguments).IsSet())
                {
                    LSplineEditsLibrary::SetDrawing(Editor, true);
                }
            }
        }
        return;
    }
    const CSplineComponent& Spline = Entity.GetComponent<CSplineComponent>();
    LUILibrary::Text(Entity.GetName());
    LUILibrary::Text(FString::Format("{}, {} m long", FString::FormatCount(Spline.Points.Num(), "point", "points"),
                  LMathLibrary::RoundToInt(MSplinePath(Spline, Entity.ComputeWorldTransform()).GetLength() * 0.01f)),
        EUITone::Muted);
    LUILibrary::Space();
    bool bDrawing = LSplineEditsLibrary::IsDrawing(Editor);
    if (LUILibrary::Switch("Draw in the viewport", bDrawing))
    {
        LSplineEditsLibrary::SetDrawing(Editor, bDrawing);
    }
    LUILibrary::Tooltip("Each click adds a point at the end. A click on the first point closes the line. Enter stops");
    bool bClosed = Spline.bClosed;
    if (LUILibrary::Switch("Closed", bClosed))
    {
        LSplineEditsLibrary::Change(Editor, Entity, bClosed ? "Close Spline" : "Open Spline", [bClosed](CSplineComponent& Each)
        {
            Each.bClosed = bClosed;
        });
    }
    LUILibrary::Tooltip("The line goes from its last point back to its first, such as around a lake");
    LUILibrary::Space();
    DrawPoint(Entity);
    LUILibrary::Space();
    LUILibrary::TextWrapped(LSplineEditsLibrary::IsDrawing(Editor)
            ? "Click to add points. Click the last point or press Enter to stop, the first one to close the line."
            : "Drag a point to move it, with Shift up and down. Ctrl and a click on the line adds one, Del takes the "
              "selected one away. The marks beside it set the width.",
        EUITone::Faint);
}

void WSplinePanelWidget::DrawPoint(FEntity Entity)
{
    const CSplineComponent& Spline = Entity.GetComponent<CSplineComponent>();
    const int32 Index = Data.Point;
    if (!Spline.Points.IsValidIndex(Index))
    {
        LUILibrary::TextWrapped("Click a point to select it.", EUITone::Muted);
        return;
    }
    const FSplinePoint& Point = Spline.Points[Index];
    LUILibrary::Heading(FString::Format("Point {}", Index + 1));
    LUILibrary::Text(FString::Format("{:.1f} m wide", Point.Width * 0.01f), EUITone::Muted);
    bool bCorner = Point.bCorner;
    if (LUILibrary::Switch("Sharp Corner", bCorner))
    {
        LSplineEditsLibrary::Change(Editor, Entity, "Set Spline Corner", [Index, bCorner](CSplineComponent& Each)
        {
            Each.Points[Index].bCorner = bCorner;
        });
    }
    LUILibrary::Tooltip("On: the line turns sharply here. Off: it bends");
    if (LUILibrary::Button("Delete Point", EUIButton::Secondary, EUIIcon::Trash))
    {
        LSplineEditsLibrary::RemovePoint(Editor, Entity, Index);
        Data.Point = IndexNone;
    }
}
