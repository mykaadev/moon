#include "GameUI/Widgets/WWidgetScreenWidget.h"

#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "GameUI/Libraries/LWidgetLayoutLibrary.h"
#include "GameUI/Objects/MWidgetScreen.h"
#include "GameUI/Types/FWidgetDrawing.h"
#include "GameUI/Types/FWidgetHold.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIWidgetRecorder.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The width of the bar beside a list that scrolls, in units of the screen
static constexpr float ScrollWidth = 3.0f;

void WWidgetScreenWidget::DrawWidgets(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, float Scale)
{
    // While the inspector looks, each widget records inside its parent's record
    const TArray<FWidgetPlace>& Places = Screen.Layout.GetPlaces();
    MUIWidgetRecorder* const Recorder = LUILibrary::FindRecording();
    TArray<int32> Records;
    const int32 ScreenRecord = Recorder != nullptr ? RecordScreen(Canvas, Screen, *Recorder) : -1;
    if (Recorder != nullptr)
    {
        Records.SetNum(Places.Num(), -1);
    }
    int32 Clip = IndexNone;
    for (int32 Index = 0; Index < Places.Num(); ++Index)
    {
        const FWidgetPlace& Place = Places[Index];
        const FWidgetRect* const Box = Screen.Layout.FindClip(Place);
        if (!Place.Rect.bShown || (Box != nullptr && !Box->Overlaps(Place.Rect)))
        {
            continue;
        }
        if (Place.Clip != Clip)
        {
            if (Clip != IndexNone)
            {
                Canvas.EndClip();
            }
            if (Box != nullptr)
            {
                Canvas.BeginClip(Box->Position, Box->Position + Box->Size);
            }
            Clip = Place.Clip;
        }
        DrawWidget(Canvas, Screen, Index, Scale);
        if (Recorder != nullptr)
        {
            Records[Index] = RecordWidget(Canvas, Screen, Index, Place.Parent != IndexNone ? Records[Place.Parent] : ScreenRecord, *Recorder);
        }
    }
    if (Clip != IndexNone)
    {
        Canvas.EndClip();
    }
    DrawScrolls(Canvas, Screen, Scale);
}

void WWidgetScreenWidget::DrawWidget(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, int32 Index, float Scale)
{
    const FWidgetPlace& Place = Screen.Layout.GetPlaces()[Index];
    const FWidgetNode& Node = Screen.Tree.Nodes[Place.Node];
    const FWidgetStyle& Style = LWidgetLayoutLibrary::FindStyle(Screen.Styles, Node.Style);
    const FWidgetValues& Values = Screen.Layout.GetValues(Place);
    const FWidgetHold* const Hold = Screen.FindHold(Place);

    // A finger chooses what it touches, so on a touch screen nothing waits to be chosen
    const bool bShowsFocus = Screen.Input.GetPlayerDevice() != EInputDevice::Touch;
    const FColor Background = (bShowsFocus && Index == Screen.Layout.GetFocused()) || (Hold != nullptr && Node.IsButton()) ? Style.FocusBackground : Style.Background;
    if (Background.A > 0)
    {
        Canvas.FillRect(Place.Rect.Position, Place.Rect.Position + Place.Rect.Size, Background, Style.Rounding * Scale);
    }
    if (Node.What.IsSet())
    {
        Node.What.Get()->Draw(FWidgetDrawing(Canvas, Place.Rect, Values, Style, Place.Words, Screen.Localization, Screen.Assets, Values.FindColor(Node.Color),
            Screen.GetStyleFont(Node.Style), Scale, bShowsFocus && Screen.Layout.IsFocused(Index), Hold));
    }
}

void WWidgetScreenWidget::DrawScrolls(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, float Scale)
{
    for (const MWidgetLayout::FScroll& Scroll : Screen.Layout.GetScrolls())
    {
        if (Scroll.Place == IndexNone)
        {
            continue;
        }
        const FWidgetPlace& Place = Screen.Layout.GetPlaces()[Scroll.Place];
        const float Height = Scroll.Height * Scale;
        if (Height <= Place.Rect.Size.Y + 0.5f)
        {
            continue;
        }
        const FColor Color = LWidgetLayoutLibrary::FindStyle(Screen.Styles, Screen.Tree.Nodes[Place.Node].Style).Fill;
        const float Part = Place.Rect.Size.Y / Height;
        const FVector2 Min = Place.Rect.Position + FVector2(Place.Rect.Size.X - ScrollWidth * Scale, Scroll.Offset * Scale * Part);
        Canvas.FillRect(Min, Min + FVector2(ScrollWidth * Scale, Place.Rect.Size.Y * Part), Color, ScrollWidth * Scale * 0.5f);
    }
}

int32 WWidgetScreenWidget::RecordScreen(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, MUIWidgetRecorder& Recorder)
{
    const FStringView File = Screen.WidgetFile;
    const int32 Slash = File.FindLastChar('/');
    const FStringView Name = Slash == IndexNone ? File : File.RightChop(Slash + 1);
    const int32 Dot = Name.FindLastChar('.');
    FUIWidgetRecord Record;
    Record.Type = "Screen";
    Record.Id = FString(Dot == IndexNone ? Name : Name.Left(Dot));
    Record.Min = Canvas.GetOrigin();
    Record.Max = Canvas.GetOrigin() + Canvas.GetSize();
    Record.Site = FUISite::Here();
    Record.bHovered = Canvas.IsHovered();
    Record.AssetFile = Screen.WidgetFile;
    Record.AssetLine = Screen.Tree.Line;
    if (!Screen.StyleFile.IsEmpty())
    {
        const FStringView Styles = Screen.StyleFile;
        FUIWidgetRecord::FFact Fact;
        Fact.Name = "Styles";
        Fact.Value = FString(Styles.RightChop(Styles.FindLastChar('/') + 1));
        Record.Facts.Add(MoveTemp(Fact));
    }
    return Recorder.AddWidget(MoveTemp(Record), Canvas.IsBehindPanels());
}

int32 WWidgetScreenWidget::RecordWidget(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, int32 Index, int32 Parent, MUIWidgetRecorder& Recorder)
{
    const FWidgetPlace& Place = Screen.Layout.GetPlaces()[Index];
    const FWidgetNode& Node = Screen.Tree.Nodes[Place.Node];
    const FVector2 Min = Canvas.GetOrigin() + Place.Rect.Position;
    FUIWidgetRecord Record;
    Record.Type = Node.What.IsSet() ? FStringView(Node.What.GetStruct()->DisplayName) : FStringView("Widget");
    Record.Id = Place.Item != IndexNone ? FString::Format("{} {}", Node.Name, Place.Item) : Node.Name;
    Record.Min = Min;
    Record.Max = Min + Place.Rect.Size;
    Record.Parent = Parent;
    Record.Site = FUISite::Here();
    Record.bHovered = Canvas.IsHovered() && Place.Rect.Contains(Canvas.GetMousePosition());
    Record.bFocused = Index == Screen.Layout.GetFocused();
    Record.AssetFile = Screen.WidgetFile;
    Record.AssetLine = Node.Line;

    // The fields the file sets, as it writes them
    const auto AddFact = [&Record](FStringView Name, FString Value)
    {
        FUIWidgetRecord::FFact& Fact = Record.Facts.Emplace();
        Fact.Name = Name;
        Fact.Value = MoveTemp(Value);
    };
    const FEnumInfo& Anchors = LReflectionLibrary::GetEnum<EWidgetAnchor>();
    AddFact("Anchor", FString::Format("{} \xC2\xB7 {:g}, {:g}", Anchors.Names[Anchors.Find(static_cast<int64>(Node.Anchor))], Node.Offset.X, Node.Offset.Y));
    const auto AddText = [&AddFact](FStringView Name, const FString& Value)
    {
        if (!Value.IsEmpty())
        {
            AddFact(Name, Value);
        }
    };
    AddText("Follow", Node.Follow);
    AddText("Style", Node.Style);
    if (const FStructInfo* const Struct = Node.What.GetStruct())
    {
        for (const FPropertyInfo& Property : Struct->Properties)
        {
            if (!LReflectionLibrary::IsDefault(*Struct, Property, Node.What.GetAddress()))
            {
                const void* const Value = Property.GetAddress(const_cast<void*>(Node.What.GetAddress()));
                AddFact(Property.Name, Property.Type == EPropertyType::String ? *static_cast<const FString*>(Value) : LPropertyTextLibrary::WriteValue(Property, Value));
            }
        }
    }
    AddText("Color", Node.Color);
    AddText("Visible", Node.Visible);
    return Recorder.AddWidget(MoveTemp(Record));
}
