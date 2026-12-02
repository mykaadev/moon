#include "UI/Widgets/SUI.h"

#include "Math/FCurve.h"
#include "UI/Library/FUIImGui.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

// The curve field's steps: what part of the curve a graph shows, and where a point of the curve
// lands in it. A graph keeps its range in the UI's state while a key is dragged, so the key
// stays under the mouse
class FCurveFieldSteps final
{
public: // Functions
    FCurveFieldSteps() = delete;

    // The part of the curve a graph shows
    struct FRange final
    {
        /** The first and last time shown */
        float MinTime = 0.0f;
        float MaxTime = 1.0f;

        /** The lowest and highest value shown */
        float MinValue = 0.0f;
        float MaxValue = 1.0f;
    };

    /** The keys' range with room around it, never empty */
    [[nodiscard]] static FRange Fit(const FCurve& Curve)
    {
        FRange Range;
        Curve.GetRange(Range.MinTime, Range.MaxTime, Range.MinValue, Range.MaxValue);
        // A single time or value gets room around it in proportion to its size
        const float TimeSpan = Range.MaxTime - Range.MinTime > 1.0e-4f ? Range.MaxTime - Range.MinTime : FMath::Max(FMath::Abs(Range.MaxTime), 1.0f);
        const float ValueSpan = Range.MaxValue - Range.MinValue > 1.0e-4f ? Range.MaxValue - Range.MinValue : FMath::Max(FMath::Abs(Range.MaxValue), 1.0f);
        Range.MinTime -= TimeSpan * 0.08f;
        Range.MaxTime = Range.MinTime + TimeSpan * 1.16f;
        Range.MinValue -= ValueSpan * 0.15f;
        Range.MaxValue = Range.MinValue + ValueSpan * 1.3f;
        return Range;
    }

    /** Where the curve point (Time, Value) lands in a graph of Size */
    [[nodiscard]] static FVector2 ToGraph(const FRange& Range, FVector2 Size, float Time, float Value)
    {
        return {(Time - Range.MinTime) / (Range.MaxTime - Range.MinTime) * Size.X, Size.Y - (Value - Range.MinValue) / (Range.MaxValue - Range.MinValue) * Size.Y};
    }

    /** The curve point at Point of a graph of Size */
    [[nodiscard]] static FVector2 ToCurve(const FRange& Range, FVector2 Size, FVector2 Point)
    {
        return {Range.MinTime + Point.X / Size.X * (Range.MaxTime - Range.MinTime), Range.MinValue + (Size.Y - Point.Y) / Size.Y * (Range.MaxValue - Range.MinValue)};
    }

    /** Draws the curve across a graph of Size whose corner is at Origin of the canvas, as a line of short pieces */
    static void DrawCurve(const SUICanvas& Canvas, const FCurve& Curve, const FRange& Range, FVector2 Origin, FVector2 Size, FColor Color, float Thickness)
    {
        static constexpr int32 Pieces = 96;
        FVector2 Previous{};
        for (int32 Step = 0; Step <= Pieces; ++Step)
        {
            const float Time = FMath::Lerp(Range.MinTime, Range.MaxTime, static_cast<float>(Step) / static_cast<float>(Pieces));
            const FVector2 Point = Origin + ToGraph(Range, Size, Time, Curve.Evaluate(Time));
            if (Step > 0)
            {
                Canvas.Line(Previous, Point, Color, Thickness);
            }
            Previous = Point;
        }
    }

    /** The key under Mouse in a graph of Size, or -1 */
    [[nodiscard]] static int32 FindKey(const FCurve& Curve, const FRange& Range, FVector2 Size, FVector2 Mouse)
    {
        const float Reach = SUI::Scaled(7.0f);
        for (int32 Index = Curve.Keys.Num() - 1; Index >= 0; --Index)
        {
            const FVector2 Point = ToGraph(Range, Size, Curve.Keys[Index].Time, Curve.Keys[Index].Value);
            if ((Point - Mouse).Length() <= Reach)
            {
                return Index;
            }
        }
        return -1;
    }
};

bool SUI::CurveField(FStringView Id, FCurve& Value, float Width)
{
    const FUIColors& Colors = GetStyle().Colors;
    const FString EditorId = FString::Format("{}.Editor", Id);
    bool bChanged = false;

    // The field: the curve in a small box; a click opens the editor
    {
        const SUICanvas Preview(FString::Format("{}.Preview", Id), {Width, GetFieldHeight()});
        const FVector2 Size = Preview.GetSize();
        Preview.FillRect(FVector2::Zero(), Size, Preview.IsHovered() ? Colors.Hover : Colors.Field, Scaled(2.0f));
        Preview.StrokeRect(FVector2::Zero(), Size, Colors.Line, 1.0f, Scaled(2.0f));
        const FVector2 Inset{Scaled(4.0f), Scaled(3.0f)};
        FCurveFieldSteps::DrawCurve(Preview, Value, FCurveFieldSteps::Fit(Value), Inset, Size - Inset * 2.0f, Colors.Accent, 1.0f);
        if (Preview.WasClicked())
        {
            OpenPopupMenu(EditorId);
        }
        Tooltip(Value.Keys.IsEmpty() ? FString("A curve without keys: click to edit") : FString::Format("{} {}: click to edit", Value.Keys.Num(), Value.Keys.Num() == 1 ? "key" : "keys"));
    }
    if (!BeginPopupMenu(EditorId))
    {
        return false;
    }

    // The editor, whose graph ends before the popup does
    {
        // The editor's state: the range shown, the key being dragged and the chosen key
        ImGuiStorage* const State = ImGui::GetStateStorage();
        const ImGuiID DraggedKey = ImGui::GetID("Dragged");
        const ImGuiID ChosenKey = ImGui::GetID("Chosen");
        const ImGuiID RangeKeys[] = {ImGui::GetID("MinTime"), ImGui::GetID("MaxTime"), ImGui::GetID("MinValue"), ImGui::GetID("MaxValue")};
        const ImGuiID GrabKeys[] = {ImGui::GetID("GrabX"), ImGui::GetID("GrabY")};
        int32 Dragged = State->GetInt(DraggedKey, -1);
        int32 Chosen = State->GetInt(ChosenKey, -1);
        FCurveFieldSteps::FRange Range = FCurveFieldSteps::Fit(Value);
        if (Dragged >= 0)
        {
            Range = {State->GetFloat(RangeKeys[0]), State->GetFloat(RangeKeys[1]), State->GetFloat(RangeKeys[2]), State->GetFloat(RangeKeys[3])};
        }

        // The graph: a grid with its edges' numbers, the curve, and the keys
        TextInFont(FString::Format("Curve \xC2\xB7 {} {}", Value.Keys.Num(), Value.Keys.Num() == 1 ? "key" : "keys"), EUIFont::Strong);
        TextInFont("Double-click adds a key \xC2\xB7 drag moves one \xC2\xB7 right-click for its mode", EUIFont::Small, EUITone::Faint);
        // The graph and what the mouse does in it, which end before the controls below it, so they are not clipped
        {
            const SUICanvas Graph("Graph", {Scaled(360.0f), Scaled(150.0f)});
            const FVector2 Size = Graph.GetSize();
            const FVector2 Mouse = Graph.GetMousePosition();
            Graph.FillRect(FVector2::Zero(), Size, Colors.Field);
            for (int32 Line = 1; Line < 4; ++Line)
            {
                const float Across = Size.X * static_cast<float>(Line) / 4.0f;
                const float Down = Size.Y * static_cast<float>(Line) / 4.0f;
                Graph.Line({Across, 0.0f}, {Across, Size.Y}, Colors.LineSoft);
                Graph.Line({0.0f, Down}, {Size.X, Down}, Colors.LineSoft);
            }
            Graph.StrokeRect(FVector2::Zero(), Size, Colors.Line);
            {
                const SUIFontScope Font(EUIFont::MonoSmall);
                Graph.Text({Scaled(4.0f), Scaled(2.0f)}, FString::Format("{:.3g}", Range.MaxValue), Colors.TextQuiet);
                Graph.Text({Scaled(4.0f), Size.Y - Scaled(16.0f)}, FString::Format("{:.3g}", Range.MinValue), Colors.TextQuiet);
                const FString Last = FString::Format("{:.3g}", Range.MaxTime);
                Graph.Text({Size.X - MeasureText(Last, EUIFont::MonoSmall) - Scaled(4.0f), Size.Y - Scaled(16.0f)}, Last, Colors.TextQuiet);
            }
            FCurveFieldSteps::DrawCurve(Graph, Value, Range, FVector2::Zero(), Size, Colors.Accent, Scaled(1.5f));
            const int32 Hovered = Graph.IsHovered() ? FCurveFieldSteps::FindKey(Value, Range, Size, Mouse) : -1;
            for (int32 Index = 0; Index < Value.Keys.Num(); ++Index)
            {
                const FVector2 Point = FCurveFieldSteps::ToGraph(Range, Size, Value.Keys[Index].Time, Value.Keys[Index].Value);
                Graph.FillCircle(Point, Scaled(Index == Hovered || Index == Dragged ? 5.0f : 4.0f), Index == Chosen ? Colors.Warning : Colors.Text);
            }

            // A press on a key picks it and starts its drag, with the range held still
            if (Graph.WasPressed() && Hovered >= 0)
            {
                Dragged = Hovered;
                Chosen = Hovered;
                State->SetFloat(RangeKeys[0], Range.MinTime);
                State->SetFloat(RangeKeys[1], Range.MaxTime);
                State->SetFloat(RangeKeys[2], Range.MinValue);
                State->SetFloat(RangeKeys[3], Range.MaxValue);

                // Where the mouse holds the key, so a drag moves it by as much as the mouse moves
                const FVector2 Grab = FCurveFieldSteps::ToGraph(Range, Size, Value.Keys[Hovered].Time, Value.Keys[Hovered].Value) - Mouse;
                State->SetFloat(GrabKeys[0], Grab.X);
                State->SetFloat(GrabKeys[1], Grab.Y);
            }
            if (Dragged >= 0 && Graph.IsDragging(EUIMouseButton::Left))
            {
                const FVector2 Held = Mouse + FVector2{State->GetFloat(GrabKeys[0]), State->GetFloat(GrabKeys[1])};
                const FVector2 Point = FCurveFieldSteps::ToCurve(Range, Size, {FMath::Clamp(Held.X, 0.0f, Size.X), FMath::Clamp(Held.Y, 0.0f, Size.Y)});
                Dragged = Value.MoveKey(Dragged, Point.X, Point.Y);
                Chosen = Dragged;
                bChanged = true;
            }
            else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                Dragged = -1;
            }

            // A double-click on the empty graph adds a key there
            if (Graph.WasDoubleClicked() && Hovered < 0)
            {
                const FVector2 Point = FCurveFieldSteps::ToCurve(Range, Size, Mouse);
                Chosen = Value.AddKey(Point.X, Point.Y);
                bChanged = true;
            }
            if (Graph.WasRightClicked() && Hovered >= 0)
            {
                Chosen = Hovered;
                OpenPopupMenu("Key");
            }
        }
        if (BeginPopupMenu("Key"))
        {
            for (const ECurveMode Mode : {ECurveMode::Constant, ECurveMode::Linear, ECurveMode::Cubic})
            {
                if (Value.Keys.IsValidIndex(Chosen) && MenuItem(FString(FCurve::GetModeName(Mode)), "", Value.Keys[Chosen].Mode == Mode))
                {
                    Value.Keys[Chosen].Mode = Mode;
                    bChanged = true;
                }
            }
            if (MenuItem("Smooth"))
            {
                Value.SmoothKey(Chosen);
                bChanged = true;
            }
            if (MenuItem("Delete"))
            {
                Value.RemoveKey(Chosen);
                Chosen = -1;
                bChanged = true;
            }
            EndPopupMenu();
        }

        // The chosen key's numbers, to type exact values
        if (Value.Keys.IsValidIndex(Chosen))
        {
            FCurveKey& Key = Value.Keys[Chosen];
            float Time = Key.Time;
            float KeyValue = Key.Value;
            TextInFont("Time", EUIFont::Small, EUITone::Muted);
            SameLine();
            SetNextWidth(Scaled(90.0f));
            const bool bTime = DragFloat("Time", Time, {.Speed = 0.01f, .Decimals = 3});
            SameLine();
            TextInFont("Value", EUIFont::Small, EUITone::Muted);
            SameLine();
            SetNextWidth(Scaled(90.0f));
            const bool bValue = DragFloat("Value", KeyValue, {.Speed = 0.01f, .Decimals = 3});
            if (bTime || bValue)
            {
                Chosen = Value.MoveKey(Chosen, Time, KeyValue);
                bChanged = true;
            }
        }

        // Common shapes over the shown times
        TextInFont("Shapes", EUIFont::Small, EUITone::Muted);
        SameLine();
        float MinTime = 0.0f;
        float MaxTime = 1.0f;
        float MinValue = 0.0f;
        float MaxValue = 1.0f;
        Value.GetRange(MinTime, MaxTime, MinValue, MaxValue);
        MaxTime = MaxTime > MinTime ? MaxTime : MinTime + 1.0f;
        MaxValue = MaxValue > MinValue ? MaxValue : MinValue + 1.0f;
        if (Button("Line", EUIButton::Outline))
        {
            Value = FCurve::MakeLine(MinTime, MinValue, MaxTime, MaxValue);
            bChanged = true;
        }
        SameLine();
        if (Button("Ease", EUIButton::Outline))
        {
            Value.Keys = {{.Time = MinTime, .Value = MinValue}, {.Time = MaxTime, .Value = MaxValue}};
            bChanged = true;
        }
        SameLine();
        if (Button("Flat", EUIButton::Outline))
        {
            Value.Keys = {{.Time = MinTime, .Value = MaxValue, .Mode = ECurveMode::Constant}};
            bChanged = true;
        }
        State->SetInt(DraggedKey, Dragged);
        State->SetInt(ChosenKey, Chosen);
    }
    EndPopupMenu();
    return bChanged;
}
