#include "DataEditor/MDataAssetEditor.h"

#include "Application/MApplication.h"
#include "AssetEditors/UI/SAssetFields.h"
#include "Common/Library/FEditorFields.h"
#include "Components/MComponentRegistry.h"
#include "DataEditor/Library/FDataEditor.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "Properties/UI/SPropertyTable.h"
#include "UI/Widgets/SUI.h"

MDataAssetEditor::MDataAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    FDataEditor::Read(Data, Editor);
}

void MDataAssetEditor::Read()
{
    FDataEditor::Read(Data, Editor);
}

TResult<FString> MDataAssetEditor::Save()
{
    return FDataEditor::Save(Data, Editor);
}

void MDataAssetEditor::DrawView(FVector2 Size)
{
    FDataEditor::Refresh(Data, Editor);
    SUI::BeginRegion("DataEditor", Size, true);
    if (!Data.Problem.IsEmpty())
    {
        SUI::TextWrapped(Data.Problem, EUITone::Error);
    }
    else if (Data.Struct == nullptr)
    {
        DrawChoices();
    }
    else
    {
        DrawTable();
    }
    SUI::EndRegion();
}

void MDataAssetEditor::DrawFields(SAssetFields& Fields)
{
    if (const FDataEditorFile* const Open = FDataEditor::FindOpen(Data);
        Open != nullptr && Fields.Draw("Values", *Data.Struct, Open->Values.Get(), FEditorFields::MakeContext(Editor)))
    {
        FDataEditor::MarkChanged(Data);
    }
}

void MDataAssetEditor::DrawChoices()
{
    const TArray<const FStructInfo*>& Structs = Editor.GetApplication().GetComponentTypes().GetStructs();
    if (Structs.IsEmpty())
    {
        SUI::TextWrapped("The game has no data types yet. A module adds one with RegisterStruct, and this file can hold its values.", EUITone::Muted);
        return;
    }
    SUI::TextInFont("What does it hold?", EUIFont::Strong);
    // The engine's modules add their types before the game does, so the last ones, the game's own, are shown first
    for (int32 Index = Structs.Num() - 1; Index >= 0; --Index)
    {
        const bool bChosen = SUI::Button(Structs[Index]->DisplayName);
        SUI::Tooltip(FString::Format("{}\nMakes this file hold the values of this data type.", Structs[Index]->DisplayName));
        if (bChosen)
        {
            SMenuList::Notify(FDataEditor::ChooseStruct(Data, Editor, Index));
            return;
        }
    }
}

void MDataAssetEditor::DrawTable()
{
    // How many there are, and the button that makes one more
    const FString New = FString::Format("New {}", Data.Struct->DisplayName);
    SUI::TextInFont(FString::Format("{} \xC2\xB7 {}", Data.Struct->DisplayName, Data.Files.Num()), EUIFont::Strong);
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth(New, EUIIcon::Plus));
    const bool bNew = SUI::Button(New, EUIButton::Secondary, EUIIcon::Plus);
    SUI::Tooltip(FString::Format("{}\nMakes another file of this type beside this one, and opens it.", New));
    if (bNew)
    {
        SMenuList::Notify(FDataEditor::MakeAnother(Data, Editor));
        return;
    }
    const TArray<FPropertyTableRow> Rows = FDataEditor::GetRows(Data, Editor);
    const FPropertyTableEvent Event = SPropertyTable::Draw("DataEditor.Files", Rows, FEditorFields::MakeContext(Editor));
    Data.Changed = Event.Changed != IndexNone ? Event.Changed : Data.Changed;
    if (Event.Opened != IndexNone && Data.Files[Event.Opened].Asset != Data.Asset)
    {
        (void)Editor.RunCommand("asset.open", MCommandArguments().SetArgument("asset", Data.Files[Event.Opened].Asset.ToString()));
    }
}
