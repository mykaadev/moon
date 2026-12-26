#include "UI/Widgets/WUICurveEditorWidget.h"

#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"

#include <imgui_internal.h>

void WUICurveEditorWidget::DrawCurve(const WUICanvasWidget& Canvas, const FCurve& Curve, const FUICurveRange& Range, FVector2 Origin, FVector2 Size, FColor Color, float Thickness)
{
    static constexpr int32 Pieces = 96;
    FVector2 Previous;
    for (int32 Step = 0; Step <= Pieces; ++Step)
    {
        const float Time = LMathLibrary::Lerp(Range.MinTime, Range.MaxTime, static_cast<float>(Step) / static_cast<float>(Pieces));
        const FVector2 Point = Origin + LUICurveGraphLibrary::ToGraph(Range, Size, Time, Curve.Evaluate(Time));
        if (Step > 0)
        {
            Canvas.Line(Previous, Point, Color, Thickness);
        }
        Previous = Point;
    }
}

void WUICurveEditorWidget::DrawPreview(FStringView Id, const FCurve& Value, float Width, FStringView EditorId)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const WUICanvasWidget Preview(FString::Format("{}.Preview", Id), FVector2(Width, LUILibrary::GetFieldHeight()));
    const FVector2 Size = Preview.GetSize();
    Preview.FillRect(FVector2::Zero(), Size, Preview.IsHovered() ? Colors.Hover : Colors.Field, LUILibrary::Scaled(2.0f));
    Preview.StrokeRect(FVector2::Zero(), Size, Colors.Line, 1.0f, LUILibrary::Scaled(2.0f));
    const FVector2 Inset = FVector2(LUILibrary::Scaled(4.0f), LUILibrary::Scaled(3.0f));
    DrawCurve(Preview, Value, LUICurveGraphLibrary::Fit(Value), Inset, Size - Inset * 2.0f, Colors.Accent, 1.0f);
    if (Preview.WasClicked())
    {
        LUILibrary::OpenPopupMenu(EditorId);
    }
    LUILibrary::Tooltip(Value.Keys.IsEmpty() ? FString("A curve without keys: click to edit") : FString::Format("{}: click to edit", LUICurveGraphLibrary::CountKeys(Value)));
}

FUICurveEditorState WUICurveEditorWidget::LoadState(const FCurve& Value)
{
    const ImGuiStorage* const Storage = ImGui::GetStateStorage();
    FUICurveEditorState State;
    State.Dragged = Storage->GetInt(ImGui::GetID("Dragged"), -1);
    State.Chosen = Storage->GetInt(ImGui::GetID("Chosen"), -1);
    State.Range = LUICurveGraphLibrary::Fit(Value);
    if (State.Dragged >= 0)
    {
        State.Range = FUICurveRange(Storage->GetFloat(ImGui::GetID("MinTime")),
            Storage->GetFloat(ImGui::GetID("MaxTime")), Storage->GetFloat(ImGui::GetID("MinValue")),
            Storage->GetFloat(ImGui::GetID("MaxValue")));
    }
    State.Grab = FVector2(Storage->GetFloat(ImGui::GetID("GrabX")), Storage->GetFloat(ImGui::GetID("GrabY")));
    return State;
}

void WUICurveEditorWidget::SaveState(const FUICurveEditorState& State)
{
    ImGuiStorage* const Storage = ImGui::GetStateStorage();
    Storage->SetInt(ImGui::GetID("Dragged"), State.Dragged);
    Storage->SetInt(ImGui::GetID("Chosen"), State.Chosen);
    Storage->SetFloat(ImGui::GetID("MinTime"), State.Range.MinTime);
    Storage->SetFloat(ImGui::GetID("MaxTime"), State.Range.MaxTime);
    Storage->SetFloat(ImGui::GetID("MinValue"), State.Range.MinValue);
    Storage->SetFloat(ImGui::GetID("MaxValue"), State.Range.MaxValue);
    Storage->SetFloat(ImGui::GetID("GrabX"), State.Grab.X);
    Storage->SetFloat(ImGui::GetID("GrabY"), State.Grab.Y);
}

void WUICurveEditorWidget::DrawGraph(const WUICanvasWidget& Graph, const FCurve& Value, const FUICurveEditorState& State, int32 Hovered)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FVector2 Size = Graph.GetSize();
    Graph.FillRect(FVector2::Zero(), Size, Colors.Field);
    for (int32 Line = 1; Line < 4; ++Line)
    {
        const float Across = Size.X * static_cast<float>(Line) / 4.0f;
        const float Down = Size.Y * static_cast<float>(Line) / 4.0f;
        Graph.Line(FVector2(Across, 0.0f), FVector2(Across, Size.Y), Colors.LineSoft);
        Graph.Line(FVector2(0.0f, Down), FVector2(Size.X, Down), Colors.LineSoft);
    }
    Graph.StrokeRect(FVector2::Zero(), Size, Colors.Line);
    {
        const MUIFontScope Font(EUIFont::MonoSmall);
        const float Bottom = Size.Y - LUILibrary::Scaled(16.0f);
        const FString Last = FString::Format("{:.3g}", State.Range.MaxTime);
        Graph.Text(FVector2(LUILibrary::Scaled(4.0f), LUILibrary::Scaled(2.0f)), FString::Format("{:.3g}", State.Range.MaxValue), Colors.TextFaint);
        Graph.Text(FVector2(LUILibrary::Scaled(4.0f), Bottom), FString::Format("{:.3g}", State.Range.MinValue), Colors.TextFaint);
        Graph.Text(FVector2(Size.X - LUILibrary::MeasureText(Last, EUIFont::MonoSmall) - LUILibrary::Scaled(4.0f), Bottom), Last, Colors.TextFaint);
    }
    DrawCurve(Graph, Value, State.Range, FVector2::Zero(), Size, Colors.Accent, LUILibrary::Scaled(1.5f));
    for (int32 Index = 0; Index < Value.Keys.Num(); ++Index)
    {
        const FVector2 Point = LUICurveGraphLibrary::ToGraph(State.Range, Size, Value.Keys[Index].Time, Value.Keys[Index].Value);
        Graph.FillCircle(Point, LUILibrary::Scaled(Index == Hovered || Index == State.Dragged ? 5.0f : 4.0f), Index == State.Chosen ? Colors.Warning : Colors.Text);
    }
}

bool WUICurveEditorWidget::UseGraphMouse(const WUICanvasWidget& Graph, FCurve& Value, FUICurveEditorState& State, int32 Hovered)
{
    const FVector2 Size = Graph.GetSize();
    const FVector2 Mouse = Graph.GetMousePosition();
    bool bChanged = false;
    if (Graph.WasPressed() && Hovered >= 0)
    {
        State.Dragged = Hovered;
        State.Chosen = Hovered;
        State.Grab = LUICurveGraphLibrary::ToGraph(State.Range, Size, Value.Keys[Hovered].Time, Value.Keys[Hovered].Value) - Mouse;
    }
    if (State.Dragged >= 0 && Graph.IsDragging(EUIMouseButton::Left))
    {
        const FVector2 Held = Mouse + State.Grab;
        const FVector2 Point = LUICurveGraphLibrary::ToCurve(State.Range, Size,
            FVector2(LMathLibrary::Clamp(Held.X, 0.0f, Size.X), LMathLibrary::Clamp(Held.Y, 0.0f, Size.Y)));
        State.Dragged = Value.MoveKey(State.Dragged, Point.X, Point.Y);
        State.Chosen = State.Dragged;
        ImGui::MarkItemEdited(ImGui::GetActiveID());
        bChanged = true;
    }
    else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        State.Dragged = -1;
    }
    if (Graph.WasDoubleClicked() && Hovered < 0)
    {
        const FVector2 Point = LUICurveGraphLibrary::ToCurve(State.Range, Size, Mouse);
        State.Chosen = Value.AddKey(Point.X, Point.Y);
        bChanged = true;
    }
    if (Graph.WasRightClicked() && Hovered >= 0)
    {
        State.Chosen = Hovered;
        LUILibrary::OpenPopupMenu("Key");
    }
    return bChanged;
}

bool WUICurveEditorWidget::DrawKeyMenu(FCurve& Value, FUICurveEditorState& State)
{
    if (!LUILibrary::BeginPopupMenu("Key"))
    {
        return false;
    }
    bool bChanged = false;
    for (const ECurveMode Mode : {ECurveMode::Constant, ECurveMode::Linear, ECurveMode::Cubic})
    {
        if (Value.Keys.IsValidIndex(State.Chosen) && LUILibrary::MenuItem(FString(FCurve::GetModeName(Mode)), "", Value.Keys[State.Chosen].Mode == Mode))
        {
            Value.Keys[State.Chosen].Mode = Mode;
            bChanged = true;
        }
    }
    if (LUILibrary::MenuItem("Smooth"))
    {
        Value.SmoothKey(State.Chosen);
        bChanged = true;
    }
    if (LUILibrary::MenuItem("Delete"))
    {
        Value.RemoveKey(State.Chosen);
        State.Chosen = -1;
        bChanged = true;
    }
    LUILibrary::EndPopupMenu();
    return bChanged;
}

bool WUICurveEditorWidget::DrawKeyNumbers(FCurve& Value, FUICurveEditorState& State)
{
    if (!Value.Keys.IsValidIndex(State.Chosen))
    {
        return false;
    }
    float Time = Value.Keys[State.Chosen].Time;
    float KeyValue = Value.Keys[State.Chosen].Value;
    const bool bTime = DrawNumber("Time", Time);
    LUILibrary::SameLine();
    const bool bValue = DrawNumber("Value", KeyValue);
    if (!bTime && !bValue)
    {
        return false;
    }
    State.Chosen = Value.MoveKey(State.Chosen, Time, KeyValue);
    return true;
}

bool WUICurveEditorWidget::DrawNumber(FStringView Label, float& Number)
{
    LUILibrary::TextInFont(Label, EUIFont::Small, EUITone::Muted);
    LUILibrary::SameLine();
    LUILibrary::SetNextWidth(LUILibrary::Scaled(90.0f));
    FUIDragFloat Options;
    Options.Speed = 0.01f;
    Options.Decimals = 3;
    return LUILibrary::DragFloat(Label, Number, Options);
}

bool WUICurveEditorWidget::DrawShapes(FCurve& Value)
{
    LUILibrary::TextInFont("Shapes", EUIFont::Small, EUITone::Muted);
    LUILibrary::SameLine();
    float MinTime = 0.0f;
    float MaxTime = 1.0f;
    float MinValue = 0.0f;
    float MaxValue = 1.0f;
    Value.GetRange(MinTime, MaxTime, MinValue, MaxValue);
    MaxTime = MaxTime > MinTime ? MaxTime : MinTime + 1.0f;
    MaxValue = MaxValue > MinValue ? MaxValue : MinValue + 1.0f;
    bool bChanged = false;
    if (LUILibrary::Button("Line", EUIButton::Outline))
    {
        Value = FCurve::MakeLine(MinTime, MinValue, MaxTime, MaxValue);
        bChanged = true;
    }
    LUILibrary::Tooltip("Line\nReplaces the curve with a straight line from start to end.");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Ease", EUIButton::Outline))
    {
        FCurveKey Start;
        Start.Time = MinTime;
        Start.Value = MinValue;
        FCurveKey End;
        End.Time = MaxTime;
        End.Value = MaxValue;
        Value.Keys = {Start, End};
        bChanged = true;
    }
    LUILibrary::Tooltip("Ease\nReplaces the curve with a smooth rise that starts and ends slowly.");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Flat", EUIButton::Outline))
    {
        FCurveKey Flat;
        Flat.Time = MinTime;
        Flat.Value = MaxValue;
        Flat.Mode = ECurveMode::Constant;
        Value.Keys = {Flat};
        bChanged = true;
    }
    LUILibrary::Tooltip("Flat\nReplaces the curve with one value that never changes.");
    return bChanged;
}

bool LUILibrary::CurveField(FStringView Id, FCurve& Value, float Width)
{
    const FString EditorId = FString::Format("{}.Editor", Id);
    WUICurveEditorWidget::DrawPreview(Id, Value, Width, EditorId);
    if (!BeginPopupMenu(EditorId))
    {
        return false;
    }

    FUICurveEditorState State = WUICurveEditorWidget::LoadState(Value);
    TextInFont(FString::Format("Curve · {}", LUICurveGraphLibrary::CountKeys(Value)), EUIFont::Strong);
    TextInFont("Double-click adds a key · drag moves one · right-click for its mode", EUIFont::Small, EUITone::Faint);
    bool bChanged = false;
    // The graph ends before the controls below it, so they are not clipped
    {
        const WUICanvasWidget Graph("Graph", FVector2(Scaled(360.0f), Scaled(150.0f)));
        const int32 Hovered = Graph.IsHovered() ? LUICurveGraphLibrary::FindKey(Value, State.Range, Graph.GetSize(), Graph.GetMousePosition(), Scaled(7.0f)) : -1;
        WUICurveEditorWidget::DrawGraph(Graph, Value, State, Hovered);
        bChanged |= WUICurveEditorWidget::UseGraphMouse(Graph, Value, State, Hovered);
    }
    bChanged |= WUICurveEditorWidget::DrawKeyMenu(Value, State);
    bChanged |= WUICurveEditorWidget::DrawKeyNumbers(Value, State);
    bChanged |= WUICurveEditorWidget::DrawShapes(Value);
    WUICurveEditorWidget::SaveState(State);
    EndPopupMenu();
    return bChanged;
}
