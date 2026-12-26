#include "Editor/WidgetEditor/Libraries/LWidgetEditorLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Libraries/LWidgetPathsLibrary.h"
#include "GameUI/Libraries/LWidgetTreesLibrary.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "GameUI/Types/FGameUIAssetTypes.h"

// The picture sizes to look at: what most people have, and the ones that break a screen
static constexpr FWidgetResolution Resolutions[] = {
    FWidgetResolution("1080p", "Most screens", FVector2(1920.0f, 1080.0f)),
    FWidgetResolution("21:9", "A wide monitor", FVector2(2560.0f, 1080.0f)),
    FWidgetResolution("4:3", "An old monitor", FVector2(1440.0f, 1080.0f)),
    FWidgetResolution("16:10", "A laptop or a handheld", FVector2(1280.0f, 800.0f)),
};

// What the items of the menus do
enum class EWidgetAction : int32
{
    Add,
    AddClass,
    Duplicate,
    Up,
    Down,
    TakeOut,
    Delete,
};

// The size of a new widget, in units of the screen; a text fits its words
static constexpr FVector2 NewSize = FVector2(200.0f, 100.0f);
static constexpr FVector2 NewBarSize = FVector2(200.0f, 20.0f);

TArrayView<const FWidgetResolution> LWidgetEditorLibrary::GetResolutions()
{
    return Resolutions;
}

void LWidgetEditorLibrary::Read(FWidgetEditorData& Data, MEditor& Editor)
{
    const FWidgetNode* const Chosen = FindSelected(Data);
    const FString Name = Chosen != nullptr ? Chosen->Name : FString();
    Data.bChanged = false;
    Data.Drag = EWidgetDrag::None;
    Data.Selected = IndexNone;
    Data.SeenChanges = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangeCount();
    TResult<TUniquePtr<MWidgetScreen>> Loaded = MWidgetScreen::Load(Editor.GetApplication(), Data.Asset);
    Data.Problem = Loaded.IsOk() ? FString() : Loaded.GetError().Message;
    Data.Screen = Loaded.IsOk() ? Loaded.StealValue() : TUniquePtr<MWidgetScreen>();
    if (!Data.Screen.IsValid())
    {
        return;
    }
    Data.Selected = Data.Screen->GetTree().Nodes.IndexOfByPredicate([&Name](const FWidgetNode& Node)
    {
        return Node.Name == Name;
    });
    FindNames(Data, Editor);
}

void LWidgetEditorLibrary::Refresh(FWidgetEditorData& Data, MEditor& Editor)
{
    // A change that is being made comes first
    if (Data.bChanged || Data.Drag != EWidgetDrag::None)
    {
        return;
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const bool bStyles = Registry.GetChangedAssets(Data.SeenChanges).ContainsByPredicate([&Registry, &Data](FAssetId Id)
    {
        const FAssetEntry* const Entry = Registry.FindAsset(Id);
        return Id == Data.Asset || (Entry != nullptr && (Entry->Type == FGameUIAssetTypes::Style || Entry->Type == FGameUIAssetTypes::Font));
    });
    Data.SeenChanges = Registry.GetChangeCount();
    if (bStyles)
    {
        Read(Data, Editor);
    }
}

TResult<FString> LWidgetEditorLibrary::Save(FWidgetEditorData& Data, MEditor& Editor)
{
    if (!Data.Screen.IsValid())
    {
        return MakeError("The asset is gone.");
    }

    // Two widgets never share a name, so a child always finds its parent
    if (FWidgetNode* const Chosen = FindSelected(Data))
    {
        const FStringView Typed = FStringView(Chosen->Name).TrimStartAndEnd();
        Chosen->Name = LWidgetTreesLibrary::MakeName(Data.Screen->GetTree(), Typed.IsEmpty() ? FStringView("Widget") : Typed, Data.Selected);
    }
    MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Saved = LFileEditsLibrary::ChangeAsset(
        Editor.GetTransactions(), Registry, "", Data.Asset, FGameUIAssetTypes::Widget, [&Data](const FString& Before)
    {
        return LWidgetFileLibrary::WriteTree(Data.Screen->GetTree(), FTomlNode::ReadComment(Before));
    });

    // What the file says counts, also after a change that failed
    Read(Data, Editor);
    return Saved;
}

void LWidgetEditorLibrary::MarkChanged(FWidgetEditorData& Data, MEditor& Editor)
{
    Data.bChanged = true;
    FindNames(Data, Editor);
}

FWidgetNode* LWidgetEditorLibrary::FindSelected(FWidgetEditorData& Data)
{
    return Data.Screen.IsValid() && Data.Screen->GetTree().Nodes.IsValidIndex(Data.Selected) ? &Data.Screen->EditTree().Nodes[Data.Selected] : nullptr;
}

void LWidgetEditorLibrary::FindNames(FWidgetEditorData& Data, MEditor& Editor)
{
    Data.Names.Clear();
    for (const FWidgetBindingName& Binding : LWidgetPathsLibrary::GetNames(Data.Screen->GetTree()))
    {
        const TResult<TOptional<FWidgetPath>> Path = LWidgetPathsLibrary::Parse(Binding, Editor.GetApplication().GetComponentTypes());
        FWidgetPreviewView View;
        View.Binding = Binding;
        View.bWrong = Path.IsError();
        View.Source = Path.IsError() ? Path.GetError().Message
                                     : (Path->IsSet() ? FString("The game reads it from the component.") : FString("The game's code gives it by this name."));
        Data.Names.Add(MoveTemp(View));
        AddPreview(Data.Preview, Binding);
    }
}

void LWidgetEditorLibrary::AddPreview(FWidgetBindings& Preview, const FWidgetBindingName& Binding)
{
    switch (Binding.Type)
    {
    case EWidgetBinding::Text:
        if (!Preview.Texts.Contains(Binding.Name))
        {
            Preview.Texts.Add(Binding.Name, FString(Binding.Name).Split(".").Last());
        }
        break;
    case EWidgetBinding::Number:
        if (!Preview.Numbers.Contains(Binding.Name))
        {
            Preview.Numbers.Add(Binding.Name, 0.7f);
        }
        break;
    case EWidgetBinding::Flag:
        if (!Preview.Flags.Contains(Binding.Name))
        {
            Preview.Flags.Add(Binding.Name, true);
        }
        break;
    case EWidgetBinding::Color:
    case EWidgetBinding::Point:
        // A color stays the style's until one is picked, and a point is the middle of the picture
        break;
    }
}

FUIIcon LWidgetEditorLibrary::GetIcon(EWidgetType Type)
{
    switch (Type)
    {
    case EWidgetType::Panel:  return EUIIcon::Square;
    case EWidgetType::Text:   return EUIIcon::Type;
    case EWidgetType::Bar:    return EUIIcon::LayoutPanelTop;
    case EWidgetType::Image:  return EUIIcon::Image;
    case EWidgetType::Button: return EUIIcon::MousePointer;
    case EWidgetType::Custom: return EUIIcon::Code;
    }
    return EUIIcon::Square;
}

TArray<FMenuItem> LWidgetEditorLibrary::BuildAddMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const FEnumInfo& Types = LReflectionLibrary::GetEnum<EWidgetType>();
    for (int32 Index = 0; Index < Types.Names.Num(); ++Index)
    {
        if (static_cast<EWidgetType>(Types.Values[Index]) != EWidgetType::Custom)
        {
            Items.Add(LMenusLibrary::Action(Types.DisplayNames[Index], EWidgetAction::Add, false, true, Types.Names[Index]));
        }
    }
    const TArray<FString> Classes = Editor.GetApplication().GetRegistries().GetRegistry<MWidgetTypeRegistry>().GetNames();
    if (!Classes.IsEmpty())
    {
        Items.Add(LMenusLibrary::Section("From the game"));
    }
    for (const FString& Class : Classes)
    {
        Items.Add(LMenusLibrary::Action(Class, EWidgetAction::AddClass, false, true, Class, "A widget that a class of the game draws"));
    }
    return Items;
}

TArray<FMenuItem> LWidgetEditorLibrary::BuildWidgetMenu(FWidgetEditorData& Data)
{
    const FWidgetNode* const Chosen = FindSelected(Data);
    TArray<FMenuItem> Items;
    if (Chosen == nullptr)
    {
        return Items;
    }
    const auto AddItem = [&Items](FStringView Label, EWidgetAction Action, FStringView Shortcut, FStringView Tooltip, bool bEnabled = true)
    {
        FMenuItem Item = LMenusLibrary::Action(Label, Action, false, bEnabled, {}, Tooltip);
        Item.Shortcut = FString(Shortcut);
        Items.Add(MoveTemp(Item));
    };
    AddItem("Duplicate", EWidgetAction::Duplicate, "Ctrl D", "Copies it with the widgets in it");
    AddItem("Send Back", EWidgetAction::Up, "", "One step up in the list: drawn earlier, behind the others");
    AddItem("Bring Forward", EWidgetAction::Down, "", "One step down in the list: drawn later, over the others");
    AddItem("Take Out", EWidgetAction::TakeOut, "", "Out of the widget that it sits in", Chosen->ParentIndex >= 0);
    Items.Add(LMenusLibrary::Separator());
    AddItem("Delete", EWidgetAction::Delete, "Del", "Deletes it with the widgets in it");
    Items.Last().Tone = EUITone::Error;
    return Items;
}

TResult<FString> LWidgetEditorLibrary::RunMenuItem(FWidgetEditorData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (!Data.Screen.IsValid())
    {
        return FString();
    }
    const EWidgetAction Action = static_cast<EWidgetAction>(Item.Action);
    if (Action == EWidgetAction::Add || Action == EWidgetAction::AddClass)
    {
        const FEnumInfo& Types = LReflectionLibrary::GetEnum<EWidgetType>();
        const bool bClass = Action == EWidgetAction::AddClass;
        Add(Data, Editor, bClass ? EWidgetType::Custom : static_cast<EWidgetType>(Types.Values[Types.FindName(Item.Value)]),
            bClass ? FStringView(Item.Value) : FStringView());
        return FString();
    }
    const FWidgetNode* const Chosen = FindSelected(Data);
    if (Chosen == nullptr)
    {
        return FString();
    }
    switch (Action)
    {
    case EWidgetAction::Add:
    case EWidgetAction::AddClass:
        break;
    case EWidgetAction::Duplicate:
        Duplicate(Data, Editor);
        break;
    case EWidgetAction::Up:
    case EWidgetAction::Down:
        Data.Selected = LWidgetTreesLibrary::MoveBy(Data.Screen->EditTree(), Data.Selected, Action == EWidgetAction::Up ? -1 : 1);
        MarkChanged(Data, Editor);
        break;
    case EWidgetAction::TakeOut:
        PutIn(Data, Editor, Data.Selected, Data.Screen->GetTree().Nodes[Chosen->ParentIndex].ParentIndex);
        break;
    case EWidgetAction::Delete:
        Delete(Data, Editor);
        break;
    }
    return FString();
}

void LWidgetEditorLibrary::Add(FWidgetEditorData& Data, MEditor& Editor, EWidgetType Type, FStringView Class)
{
    FWidgetTree& Tree = Data.Screen->EditTree();
    const FWidgetNode* const Chosen = FindSelected(Data);
    const bool bInside = Chosen != nullptr && Chosen->Type == EWidgetType::Panel;
    const int32 Parent = Chosen == nullptr ? -1 : (bInside ? Data.Selected : Chosen->ParentIndex);
    FWidgetNode Node;
    Node.Type = Type;
    Node.Class = FString(Class);
    Node.Anchor = EWidgetAnchor::Center;
    Node.Name = Class.IsEmpty() ? FString(LReflectionLibrary::GetEnum<EWidgetType>().Names[static_cast<int32>(Type)]) : FString(Class);
    Node.Text = Type == EWidgetType::Text || Type == EWidgetType::Button ? Node.Name : FString();
    Node.Size = Type == EWidgetType::Text ? FVector2() : (Type == EWidgetType::Bar || Type == EWidgetType::Button ? NewBarSize : NewSize);
    Node.Align = Type == EWidgetType::Button ? EWidgetAlign::Center : EWidgetAlign::Left;
    Node.Value = Type == EWidgetType::Bar ? FString("Value") : FString();
    Node.Object = Class.IsEmpty() ? FWidgetObject() : Editor.GetApplication().GetRegistries().GetRegistry<MWidgetTypeRegistry>().Make(Class);

    // The first style is a better start than none
    Node.Style = Data.Screen->GetStyles().Styles.IsEmpty() ? FString() : Data.Screen->GetStyles().Styles[0].Name;
    Data.Selected = LWidgetTreesLibrary::Add(Tree, MoveTemp(Node), Parent);
    MarkChanged(Data, Editor);
}

void LWidgetEditorLibrary::Delete(FWidgetEditorData& Data, MEditor& Editor)
{
    if (FindSelected(Data) != nullptr)
    {
        LWidgetTreesLibrary::Remove(Data.Screen->EditTree(), Data.Selected);
        Data.Selected = IndexNone;
        MarkChanged(Data, Editor);
    }
}

void LWidgetEditorLibrary::Duplicate(FWidgetEditorData& Data, MEditor& Editor)
{
    if (FindSelected(Data) != nullptr)
    {
        Data.Selected = LWidgetTreesLibrary::Duplicate(Data.Screen->EditTree(), Data.Selected);
        MarkChanged(Data, Editor);
    }
}

void LWidgetEditorLibrary::PutIn(FWidgetEditorData& Data, MEditor& Editor, int32 Index, int32 Parent)
{
    const TArray<FWidgetNode>& Nodes = Data.Screen->GetTree().Nodes;
    if (Nodes.IsValidIndex(Index) && Nodes[Index].ParentIndex != Parent)
    {
        Data.Selected = LWidgetTreesLibrary::PutIn(Data.Screen->EditTree(), Index, Parent);
        MarkChanged(Data, Editor);
    }
}

void LWidgetEditorLibrary::SelectAt(FWidgetEditorData& Data, FVector2 Point)
{
    // The widget drawn last is in front
    Data.Selected = IndexNone;
    const TArray<FWidgetRect>& Rects = Data.Screen->GetRects();
    for (int32 Index = 0; Index < Rects.Num(); ++Index)
    {
        Data.Selected = Rects[Index].bShown && Rects[Index].Contains(Point) ? Index : Data.Selected;
    }
}

void LWidgetEditorLibrary::StartDrag(FWidgetEditorData& Data, EWidgetDrag Drag)
{
    const FWidgetNode* const Chosen = FindSelected(Data);
    const TArray<FWidgetRect>& Rects = Data.Screen->GetRects();
    if (Chosen == nullptr || !Rects.IsValidIndex(Data.Selected))
    {
        return;
    }
    Data.Drag = Drag;
    Data.Dragged = FVector2::Zero();
    Data.OffsetBefore = Chosen->Offset;
    Data.SizeBefore = Chosen->Size;
    Data.ShownBefore = Rects[Data.Selected].Size * (1.0f / Data.PictureScale);
}

int32 LWidgetEditorLibrary::GetSide(EWidgetAnchor Anchor, int32 Axis)
{
    return Anchor == EWidgetAnchor::Fill ? 0 : (static_cast<int32>(Anchor) / Axis) % 3;
}

void LWidgetEditorLibrary::DragBy(FWidgetEditorData& Data, FVector2 Delta)
{
    FWidgetNode* const Chosen = FindSelected(Data);
    if (Chosen == nullptr || Data.Drag == EWidgetDrag::None)
    {
        return;
    }
    Data.Dragged = Data.Dragged + Delta;
    if (Data.Dragged == FVector2::Zero())
    {
        // Until the mouse moves it only clicks, which leaves the widget as it was
        Chosen->Offset = Data.OffsetBefore;
        Chosen->Size = Data.SizeBefore;
        return;
    }
    const int32 Column = GetSide(Chosen->Anchor, 1);
    const int32 Row = GetSide(Chosen->Anchor, 3);

    // Inward is to the left at a right edge; a widget in the middle grows on both sides
    const auto MoveAlong = [](float Before, float By, int32 Side)
    {
        return LMathLibrary::Round(Before + (Side == 2 ? -By : By));
    };
    const auto GrowAlong = [](float Before, float By, int32 Side)
    {
        return LMathLibrary::Max(1.0f, LMathLibrary::Round(Before + (Side == 2 ? -By : (Side == 1 ? By * 2.0f : By))));
    };
    if (Data.Drag == EWidgetDrag::Move)
    {
        Chosen->Offset = FVector2(MoveAlong(Data.OffsetBefore.X, Data.Dragged.X, Column), MoveAlong(Data.OffsetBefore.Y, Data.Dragged.Y, Row));
        return;
    }

    // A text that fits its words grows from the size it has on the picture
    Chosen->Size = FVector2(GrowAlong(Data.ShownBefore.X, Data.Dragged.X, Column), GrowAlong(Data.ShownBefore.Y, Data.Dragged.Y, Row));
}

void LWidgetEditorLibrary::EndDrag(FWidgetEditorData& Data)
{
    const FWidgetNode* const Chosen = FindSelected(Data);
    if (Chosen != nullptr && Data.Drag != EWidgetDrag::None)
    {
        Data.bChanged |= Chosen->Offset != Data.OffsetBefore || (Data.Drag == EWidgetDrag::Resize && Data.Dragged != FVector2::Zero());
    }
    Data.Drag = EWidgetDrag::None;
}

void LWidgetEditorLibrary::Nudge(FWidgetEditorData& Data, FVector2 Step)
{
    StartDrag(Data, EWidgetDrag::Move);
    DragBy(Data, Step);
    EndDrag(Data);
}

void LWidgetEditorLibrary::SetAnchor(FWidgetEditorData& Data, EWidgetAnchor Anchor)
{
    if (FWidgetNode* const Chosen = FindSelected(Data); Chosen != nullptr && Chosen->Anchor != Anchor)
    {
        Chosen->Anchor = Anchor;
        Chosen->Offset = FVector2::Zero();
        Data.bChanged = true;
    }
}

FVector2 LWidgetEditorLibrary::GetHandle(const FWidgetRect& Rect, EWidgetAnchor Anchor)
{
    return FVector2(GetSide(Anchor, 1) == 2 ? Rect.Position.X : Rect.Position.X + Rect.Size.X,
        GetSide(Anchor, 3) == 2 ? Rect.Position.Y : Rect.Position.Y + Rect.Size.Y);
}

FVector2 LWidgetEditorLibrary::GetAnchorPoint(const FWidgetRect& Parent, EWidgetAnchor Anchor)
{
    return Parent.Position
        + FVector2(Parent.Size.X * 0.5f * static_cast<float>(GetSide(Anchor, 1)), Parent.Size.Y * 0.5f * static_cast<float>(GetSide(Anchor, 3)));
}
