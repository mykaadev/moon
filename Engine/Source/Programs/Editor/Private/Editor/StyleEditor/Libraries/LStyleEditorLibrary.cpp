#include "Editor/StyleEditor/Libraries/LStyleEditorLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "UI/Libraries/LUILibrary.h"

void LStyleEditorLibrary::Read(FStyleEditorData& Data, MEditor& Editor)
{
    Data.bChanged = false;
    const TResult<FString> Text = Editor.GetApplication().GetSubsystem<MAssetRegistry>().LoadText(Data.Asset, FGameUIAssetTypes::Style);
    TResult<FWidgetStyleSet> Set =
        Text.IsOk() ? LWidgetFileLibrary::ParseStyles(*Text, "The file") : TResult<FWidgetStyleSet>(Text.GetError());
    Data.Problem = Set.IsOk() ? FString() : Set.GetError().Message;
    Data.Set = Set.IsOk() ? Set.StealValue() : FWidgetStyleSet();
    Data.Selected = LMathLibrary::Min(Data.Selected, Data.Set.Styles.Num() - 1);
}

void LStyleEditorLibrary::Refresh(FStyleEditorData& Data, MEditor& Editor)
{
    if (!Data.bChanged && Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangedAssets().Contains(Data.Asset))
    {
        Read(Data, Editor);
    }
}

TResult<FString> LStyleEditorLibrary::Save(FStyleEditorData& Data, MEditor& Editor)
{
    // Two styles never share a name, so a widget always finds the one it picked
    if (FWidgetStyle* const Chosen = FindSelected(Data))
    {
        const FStringView Typed = FStringView(Chosen->Name).TrimStartAndEnd();
        Chosen->Name = MakeName(Data, Typed.IsEmpty() ? FStringView("Style") : Typed, Data.Selected);
    }
    MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Saved = LFileEditsLibrary::ChangeAsset(
        Editor.GetTransactions(), Registry, "", Data.Asset, FGameUIAssetTypes::Style, [&Data](const FString& Before)
    {
        return LWidgetFileLibrary::WriteStyles(Data.Set, FTomlNode::ReadComment(Before));
    });

    // What the file says counts, also after a change that failed
    Read(Data, Editor);
    return Saved;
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
