#include "Editor/StyleEditor/Libraries/LStyleEditorLibrary.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "UI/Libraries/LUILibrary.h"

TResult<void> LStyleEditorLibrary::Read(FStyleEditorData& Data, const FString& Text)
{
    TResult<FWidgetStyleSet> Set = LWidgetFileLibrary::ParseStyles(Text, "The file");
    ENGINE_RETURN_IF_ERROR(Set);
    Data.Set = Set.StealValue();
    Data.Selected = LMathLibrary::Min(Data.Selected, Data.Set.Styles.Num() - 1);
    return {};
}

FString LStyleEditorLibrary::Write(FStyleEditorData& Data, const FString& Before)
{
    // Two styles never share a name, so a widget always finds the one it picked
    if (FWidgetStyle* const Chosen = FindSelected(Data))
    {
        const FStringView Typed = FStringView(Chosen->Name).TrimStartAndEnd();
        Chosen->Name = MakeName(Data, Typed.IsEmpty() ? FStringView("Style") : Typed, Data.Selected);
    }
    return LWidgetFileLibrary::WriteStyles(Data.Set, FTomlNode::ReadComment(Before));
}

FWidgetStyle* LStyleEditorLibrary::FindSelected(FStyleEditorData& Data)
{
    return Data.Set.Styles.IsValidIndex(Data.Selected) ? &Data.Set.Styles[Data.Selected] : nullptr;
}

void LStyleEditorLibrary::Add(FStyleEditorData& Data)
{
    const FWidgetStyle* const Chosen = FindSelected(Data);
    FWidgetStyle Style = Chosen != nullptr ? *Chosen : FWidgetStyle();
    Style.Name = MakeName(Data, Style.Name.IsEmpty() ? FStringView("Style") : FStringView(Style.Name), IndexNone);
    Data.Selected = Data.Set.Styles.Add(MoveTemp(Style));
    Data.bChanged = true;
}

void LStyleEditorLibrary::Delete(FStyleEditorData& Data)
{
    if (FindSelected(Data) != nullptr)
    {
        Data.Set.Styles.RemoveAt(Data.Selected);
        Data.Selected = IndexNone;
        Data.bChanged = true;
    }
}

TArray<FPropertyTableRow> LStyleEditorLibrary::GetRows(FStyleEditorData& Data)
{
    TArray<FPropertyTableRow> Rows;
    for (int32 Index = 0; Index < Data.Set.Styles.Num(); ++Index)
    {
        FPropertyTableRow& Row = Rows.Emplace();
        Row.Name = Data.Set.Styles[Index].Name;
        Row.Icon = EUIIcon::Palette;
        Row.Color = LUILibrary::GetStyle().Colors.TextMuted;
        Row.Struct = &LReflectionLibrary::GetStruct<FWidgetStyle>();
        Row.Object = &Data.Set.Styles[Index];
        Row.bSelected = Index == Data.Selected;
    }
    return Rows;
}

FString LStyleEditorLibrary::MakeName(const FStyleEditorData& Data, FStringView Base, int32 Except)
{
    const auto IsTaken = [&Data, Except](FStringView Name)
    {
        const int32 Found = Data.Set.Styles.IndexOfByPredicate([Name](const FWidgetStyle& Style)
        {
            return Style.Name == Name;
        });
        return Found != IndexNone && Found != Except;
    };
    FString Name = FString(Base);
    for (int32 Number = 2; IsTaken(Name); ++Number)
    {
        Name = FString::Format("{}{}", Base, Number);
    }
    return Name;
}
