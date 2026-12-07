#include "UI/Widgets/SUI.h"

#include "Math/FCurve.h"
#include "UI/Library/FUIImGui.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

// The curve field's steps: what part of the curve a graph shows, where a point of the curve lands
// in it, and the editor's parts. The editor keeps its range in the UI's state while a key is
// dragged, so the key stays under the mouse
class FCurveFieldSteps final
{
public: // Types
    // The part of the curve a graph shows
    struct FRange final
    {
        /** The first time shown */
        float MinTime = 0.0f;

        /** The last time shown */
        float MaxTime = 1.0f;

        /** The lowest value shown */
        float MinValue = 0.0f;

        /** The highest value shown */
        float MaxValue = 1.0f;
    };

    // What the editor remembers between frames
    struct FEditorState final
    {
        /** The key being dragged, or -1 */
        int32 Dragged = -1;

        /** The key whose numbers and menu are shown, or -1 */
        int32 Chosen = -1;

        /** The range shown, held still while a key is dragged */
        FRange Range;

        /** The offset from the mouse to the dragged key, so the key moves as much as the mouse does */
        FVector2 Grab = FVector2::Zero();
    };

public: // Functions
    FCurveFieldSteps() = delete;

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

    /** "1 key" or "N keys" for Curve */
    [[nodiscard]] static FString CountKeys(const FCurve& Curve)
    {
        return FString::Format("{} {}", Curve.Keys.Num(), Curve.Keys.Num() == 1 ? "key" : "keys");
    }

    /** Draws the field, a small box with the curve, and opens the editor EditorId when it is clicked */
    static void DrawPreview(FStringView Id, const FCurve& Value, float Width, FStringView EditorId)
    {
        const FUIColors& Colors = SUI::GetStyle().Colors;
        const SUICanvas Preview(FString::Format("{}.Preview", Id), {Width, SUI::GetFieldHeight()});
        const FVector2 Size = Preview.GetSize();
        Preview.FillRect(FVector2::Zero(), Size, Preview.IsHovered() ? Colors.Hover : Colors.Field, SUI::Scaled(2.0f));
        Preview.StrokeRect(FVector2::Zero(), Size, Colors.Line, 1.0f, SUI::Scaled(2.0f));
        const FVector2 Inset{SUI::Scaled(4.0f), SUI::Scaled(3.0f)};
        DrawCurve(Preview, Value, Fit(Value), Inset, Size - Inset * 2.0f, Colors.Accent, 1.0f);
        if (Preview.WasClicked())
        {
            SUI::OpenPopupMenu(EditorId);
        }
        SUI::Tooltip(Value.Keys.IsEmpty() ? FString("A curve without keys: click to edit") : FString::Format("{}: click to edit", CountKeys(Value)));
    }

    /** The editor's state from the UI's storage, with the range fitted to Value unless a key is being dragged */
    [[nodiscard]] static FEditorState LoadState(const FCurve& Value)
    {
        const ImGuiStorage* const Storage = ImGui::GetStateStorage();
        FEditorState State;
        State.Dragged = Storage->GetInt(ImGui::GetID("Dragged"), -1);
        State.Chosen = Storage->GetInt(ImGui::GetID("Chosen"), -1);
        State.Range = Fit(Value);
        if (State.Dragged >= 0)
        {
            State.Range = {Storage->GetFloat(ImGui::GetID("MinTime")), Storage->GetFloat(ImGui::GetID("MaxTime")), Storage->GetFloat(ImGui::GetID("MinValue")),
                Storage->GetFloat(ImGui::GetID("MaxValue"))};
        }
        State.Grab = {Storage->GetFloat(ImGui::GetID("GrabX")), Storage->GetFloat(ImGui::GetID("GrabY"))};
        return State;
    }

    /** Keeps State in the UI's storage for the next frame */
    static void SaveState(const FEditorState& State)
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

    /** Draws the graph's grid, the numbers at its edges, the curve and its keys, with the key under the mouse (Hovered) larger */
    static void DrawGraph(const SUICanvas& Graph, const FCurve& Value, const FEditorState& State, int32 Hovered)
    {
        const FUIColors& Colors = SUI::GetStyle().Colors;
        const FVector2 Size = Graph.GetSize();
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
            const float Bottom = Size.Y - SUI::Scaled(16.0f);
            const FString Last = FString::Format("{:.3g}", State.Range.MaxTime);
            Graph.Text({SUI::Scaled(4.0f), SUI::Scaled(2.0f)}, FString::Format("{:.3g}", State.Range.MaxValue), Colors.TextQuiet);
            Graph.Text({SUI::Scaled(4.0f), Bottom}, FString::Format("{:.3g}", State.Range.MinValue), Colors.TextQuiet);
            Graph.Text({Size.X - SUI::MeasureText(Last, EUIFont::MonoSmall) - SUI::Scaled(4.0f), Bottom}, Last, Colors.TextQuiet);
        }
        DrawCurve(Graph, Value, State.Range, FVector2::Zero(), Size, Colors.Accent, SUI::Scaled(1.5f));
        for (int32 Index = 0; Index < Value.Keys.Num(); ++Index)
        {
            const FVector2 Point = ToGraph(State.Range, Size, Value.Keys[Index].Time, Value.Keys[Index].Value);
            Graph.FillCircle(Point, SUI::Scaled(Index == Hovered || Index == State.Dragged ? 5.0f : 4.0f), Index == State.Chosen ? Colors.Warning : Colors.Text);
        }
    }

    /** Does what the mouse does in the graph: a press picks a key and starts its drag, a drag moves it, a double-click on empty space adds a key, and a right-click opens a key's menu. Returns true when Value changed */
    [[nodiscard]] static bool UseGraphMouse(const SUICanvas& Graph, FCurve& Value, FEditorState& State, int32 Hovered)
    {
        const FVector2 Size = Graph.GetSize();
        const FVector2 Mouse = Graph.GetMousePosition();
        bool bChanged = false;
        if (Graph.WasPressed() && Hovered >= 0)
        {
            State.Dragged = Hovered;
            State.Chosen = Hovered;
            State.Grab = ToGraph(State.Range, Size, Value.Keys[Hovered].Time, Value.Keys[Hovered].Value) - Mouse;
        }
        if (State.Dragged >= 0 && Graph.IsDragging(EUIMouseButton::Left))
        {
            const FVector2 Held = Mouse + State.Grab;
            const FVector2 Point = ToCurve(State.Range, Size, {FMath::Clamp(Held.X, 0.0f, Size.X), FMath::Clamp(Held.Y, 0.0f, Size.Y)});
            State.Dragged = Value.MoveKey(State.Dragged, Point.X, Point.Y);
            State.Chosen = State.Dragged;
            bChanged = true;
        }
        else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            State.Dragged = -1;
        }
        if (Graph.WasDoubleClicked() && Hovered < 0)
        {
            const FVector2 Point = ToCurve(State.Range, Size, Mouse);
            State.Chosen = Value.AddKey(Point.X, Point.Y);
            bChanged = true;
        }
        if (Graph.WasRightClicked() && Hovered >= 0)
        {
            State.Chosen = Hovered;
            SUI::OpenPopupMenu("Key");
        }
        return bChanged;
    }

    /** Draws the chosen key's menu while it is open: its mode, Smooth and Delete. Returns true when Value changed */
    [[nodiscard]] static bool DrawKeyMenu(FCurve& Value, FEditorState& State)
    {
        if (!SUI::BeginPopupMenu("Key"))
        {
            return false;
        }
        bool bChanged = false;
        for (const ECurveMode Mode : {ECurveMode::Constant, ECurveMode::Linear, ECurveMode::Cubic})
        {
            if (Value.Keys.IsValidIndex(State.Chosen) && SUI::MenuItem(FString(FCurve::GetModeName(Mode)), "", Value.Keys[State.Chosen].Mode == Mode))
            {
                Value.Keys[State.Chosen].Mode = Mode;
                bChanged = true;
            }
        }
        if (SUI::MenuItem("Smooth"))
        {
            Value.SmoothKey(State.Chosen);
            bChanged = true;
        }
        if (SUI::MenuItem("Delete"))
        {
            Value.RemoveKey(State.Chosen);
            State.Chosen = -1;
            bChanged = true;
        }
        SUI::EndPopupMenu();
        return bChanged;
    }

    /** Draws the chosen key's time and value, to type exact numbers. Returns true when Value changed */
    [[nodiscard]] static bool DrawKeyNumbers(FCurve& Value, FEditorState& State)
    {
        if (!Value.Keys.IsValidIndex(State.Chosen))
        {
            return false;
        }
        float Time = Value.Keys[State.Chosen].Time;
        float KeyValue = Value.Keys[State.Chosen].Value;
        const bool bTime = DrawNumber("Time", Time);
        SUI::SameLine();
        const bool bValue = DrawNumber("Value", KeyValue);
        if (!bTime && !bValue)
        {
            return false;
        }
        State.Chosen = Value.MoveKey(State.Chosen, Time, KeyValue);
        return true;
    }

    /** Draws Label and a field that drags Number. Returns true when it changed */
    [[nodiscard]] static bool DrawNumber(FStringView Label, float& Number)
    {
        SUI::TextInFont(Label, EUIFont::Small, EUITone::Muted);
        SUI::SameLine();
        SUI::SetNextWidth(SUI::Scaled(90.0f));
        return SUI::DragFloat(Label, Number, {.Speed = 0.01f, .Decimals = 3});
    }

    /** Draws the buttons that turn Value into a common shape over its times and values. Returns true when Value changed */
    [[nodiscard]] static bool DrawShapes(FCurve& Value)
    {
        SUI::TextInFont("Shapes", EUIFont::Small, EUITone::Muted);
        SUI::SameLine();
        float MinTime = 0.0f;
        float MaxTime = 1.0f;
        float MinValue = 0.0f;
        float MaxValue = 1.0f;
        Value.GetRange(MinTime, MaxTime, MinValue, MaxValue);
        MaxTime = MaxTime > MinTime ? MaxTime : MinTime + 1.0f;
        MaxValue = MaxValue > MinValue ? MaxValue : MinValue + 1.0f;
        bool bChanged = false;
        if (SUI::Button("Line", EUIButton::Outline))
        {
            Value = FCurve::MakeLine(MinTime, MinValue, MaxTime, MaxValue);
            bChanged = true;
        }
        SUI::SameLine();
        if (SUI::Button("Ease", EUIButton::Outline))
        {
            Value.Keys = {{.Time = MinTime, .Value = MinValue}, {.Time = MaxTime, .Value = MaxValue}};
            bChanged = true;
        }
        SUI::SameLine();
        if (SUI::Button("Flat", EUIButton::Outline))
        {
            Value.Keys = {{.Time = MinTime, .Value = MaxValue, .Mode = ECurveMode::Constant}};
            bChanged = true;
        }
        return bChanged;
    }
};

bool SUI::CurveField(FStringView Id, FCurve& Value, float Width)
{
    const FString EditorId = FString::Format("{}.Editor", Id);
    FCurveFieldSteps::DrawPreview(Id, Value, Width, EditorId);
    if (!BeginPopupMenu(EditorId))
    {
        return false;
    }

    FCurveFieldSteps::FEditorState State = FCurveFieldSteps::LoadState(Value);
    TextInFont(FString::Format("Curve \xC2\xB7 {}", FCurveFieldSteps::CountKeys(Value)), EUIFont::Strong);
    TextInFont("Double-click adds a key \xC2\xB7 drag moves one \xC2\xB7 right-click for its mode", EUIFont::Small, EUITone::Faint);
    bool bChanged = false;
    // The graph ends before the controls below it, so they are not clipped
    {
        const SUICanvas Graph("Graph", {Scaled(360.0f), Scaled(150.0f)});
        const int32 Hovered = Graph.IsHovered() ? FCurveFieldSteps::FindKey(Value, State.Range, Graph.GetSize(), Graph.GetMousePosition()) : -1;
        FCurveFieldSteps::DrawGraph(Graph, Value, State, Hovered);
        bChanged |= FCurveFieldSteps::UseGraphMouse(Graph, Value, State, Hovered);
    }
    bChanged |= FCurveFieldSteps::DrawKeyMenu(Value, State);
    bChanged |= FCurveFieldSteps::DrawKeyNumbers(Value, State);
    bChanged |= FCurveFieldSteps::DrawShapes(Value);
    FCurveFieldSteps::SaveState(State);
    EndPopupMenu();
    return bChanged;
}
