#include "StyleEditor/Library/FStyleEditor.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "GameUI/FGameUIAssetTypes.h"
#include "GameUI/Library/FWidgetFile.h"
#include "MEditor.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FReflection.h"
#include "Toml/FTomlNode.h"
#include "Transactions/Library/FFileEdits.h"
#include "UI/Widgets/SUI.h"

void FStyleEditor::Read(FStyleEditorData& Data, MEditor& Editor)
{
    Data.bChanged = false;
    const TResult<FString> Text = Editor.GetApplication().GetSubsystem<MAssetRegistry>().LoadText(Data.Asset, FGameUIAssetTypes::Style);
    TResult<FWidgetStyleSet> Set =
        Text.IsOk() ? FWidgetFile::ParseStyles(*Text, "The file") : TResult<FWidgetStyleSet>(Text.GetError());
    Data.Problem = Set.IsOk() ? FString() : Set.GetError().Message;
    Data.Set = Set.IsOk() ? Set.StealValue() : FWidgetStyleSet();
    Data.Selected = FMath::Min(Data.Selected, Data.Set.Styles.Num() - 1);
}

void FStyleEditor::Refresh(FStyleEditorData& Data, MEditor& Editor)
{
    if (!Data.bChanged && Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangedAssets().Contains(Data.Asset))
    {
        Read(Data, Editor);
    }
}

TResult<FString> FStyleEditor::Save(FStyleEditorData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }

    // Two styles never share a name, so a widget always finds the one it picked
    if (FWidgetStyle* const Chosen = FindSelected(Data))
    {
        const FStringView Typed = FStringView(Chosen->Name).TrimStartAndEnd();
        Chosen->Name = MakeName(Data, Typed.IsEmpty() ? FStringView("Style") : Typed, Data.Selected);
    }
    const FString Name = MAssetRegistry::GetDisplayName(*Entry);
    const TResult<FString> Before = Registry.LoadText(Data.Asset, FGameUIAssetTypes::Style);
    TResult<void> Written = MAssetRegistry::CheckCanChange(*Entry);
    if (Written.IsOk() && Before.IsOk())
    {
        Written = FFileEdits::Change(Editor.GetTransactions(), FString::Format("Change {}", Name), EChangeSource::Editor, Entry->SourcePath,
            FWidgetFile::WriteStyles(Data.Set, FTomlNode::ReadComment(*Before)));
    }

    // What the file says counts, also after a change that failed
    Read(Data, Editor);
    ENGINE_RETURN_IF_ERROR(Before);
    ENGINE_RETURN_IF_ERROR(Written);
    return FString::Format("Saved {}.", Name);
}

FWidgetStyle* FStyleEditor::FindSelected(FStyleEditorData& Data)
{
    return Data.Set.Styles.IsValidIndex(Data.Selected) ? &Data.Set.Styles[Data.Selected] : nullptr;
}

void FStyleEditor::Add(FStyleEditorData& Data)
{
    const FWidgetStyle* const Chosen = FindSelected(Data);
    FWidgetStyle Style = Chosen != nullptr ? *Chosen : FWidgetStyle();
    Style.Name = MakeName(Data, Style.Name.IsEmpty() ? FStringView("Style") : FStringView(Style.Name), IndexNone);
    Data.Selected = Data.Set.Styles.Add(MoveTemp(Style));
    Data.bChanged = true;
}

void FStyleEditor::Delete(FStyleEditorData& Data)
{
    if (FindSelected(Data) != nullptr)
    {
        Data.Set.Styles.RemoveAt(Data.Selected);
        Data.Selected = IndexNone;
        Data.bChanged = true;
    }
}

TArray<FPropertyTableRow> FStyleEditor::GetRows(FStyleEditorData& Data)
{
    TArray<FPropertyTableRow> Rows;
    for (int32 Index = 0; Index < Data.Set.Styles.Num(); ++Index)
    {
        FPropertyTableRow& Row = Rows.Emplace();
        Row.Name = Data.Set.Styles[Index].Name;
        Row.Icon = EUIIcon::Palette;
        Row.Color = SUI::GetStyle().Colors.TextMuted;
        Row.Struct = &FReflection::GetStruct<FWidgetStyle>();
        Row.Object = &Data.Set.Styles[Index];
        Row.bSelected = Index == Data.Selected;
    }
    return Rows;
}

FString FStyleEditor::MakeName(const FStyleEditorData& Data, FStringView Base, int32 Except)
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
