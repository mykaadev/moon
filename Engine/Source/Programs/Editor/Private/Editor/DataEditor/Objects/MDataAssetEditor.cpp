#include "Editor/DataEditor/Objects/MDataAssetEditor.h"

#include "Application/Objects/MApplication.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/DataEditor/Libraries/LDataEditorLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Properties/Widgets/WPropertyTableWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Registries/MComponentRegistry.h"

MDataAssetEditor::MDataAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    LDataEditorLibrary::Read(Data, Editor);
}

void MDataAssetEditor::Read()
{
    LDataEditorLibrary::Read(Data, Editor);
}

TResult<FString> MDataAssetEditor::Save()
{
    return LDataEditorLibrary::Save(Data, Editor);
}

void MDataAssetEditor::DrawView(FVector2 Size)
{
    LDataEditorLibrary::Refresh(Data, Editor);
    LUILibrary::BeginRegion("DataEditor", Size, true);
    if (!Data.Problem.IsEmpty())
    {
        LUILibrary::TextWrapped(Data.Problem, EUITone::Error);
    }
    else if (Data.Struct == nullptr)
    {
        DrawChoices();
    }
    else
    {
        DrawTable();
    }
    LUILibrary::EndRegion();
}

void MDataAssetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    if (const FDataEditorFile* const Open = LDataEditorLibrary::FindOpen(Data);
        Open != nullptr && Fields.Draw("Values", *Data.Struct, Open->Values.Get(), LEditorFieldsLibrary::MakeContext(Editor)))
    {
        LDataEditorLibrary::MarkChanged(Data);
    }
}

void MDataAssetEditor::DrawChoices()
{
    const TArray<const FStructInfo*>& Structs = Editor.GetApplication().GetComponentTypes().GetStructs();
    if (Structs.IsEmpty())
    {
        LUILibrary::TextWrapped("The game has no data types yet. A module adds one with RegisterStruct, and this file can hold its values.", EUITone::Muted);
        return;
    }
    LUILibrary::TextInFont("What does it hold?", EUIFont::Strong);
    // The engine's modules add their types before the game does, so the last ones, the game's own, are shown first
    for (int32 Index = Structs.Num() - 1; Index >= 0; --Index)
    {
        const bool bChosen = LUILibrary::Button(Structs[Index]->DisplayName);
        LUILibrary::Tooltip(FString::Format("{}\nMakes this file hold the values of this data type.", Structs[Index]->DisplayName));
        if (bChosen)
        {
            WMenuListWidget::Notify(LDataEditorLibrary::ChooseStruct(Data, Editor, Index));
            return;
        }
    }
}

void MDataAssetEditor::DrawTable()
{
    // How many there are, and the button that makes one more
    const FString New = FString::Format("New {}", Data.Struct->DisplayName);
    LUILibrary::TextInFont(FString::Format("{} \xC2\xB7 {}", Data.Struct->DisplayName, Data.Files.Num()), EUIFont::Strong);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth(New, EUIIcon::Plus));
    const bool bNew = LUILibrary::Button(New, EUIButton::Secondary, EUIIcon::Plus);
    LUILibrary::Tooltip(FString::Format("{}\nMakes another file of this type beside this one, and opens it.", New));
    if (bNew)
    {
        WMenuListWidget::Notify(LDataEditorLibrary::MakeAnother(Data, Editor));
        return;
    }
    const TArray<FPropertyTableRow> Rows = LDataEditorLibrary::GetRows(Data, Editor);
    const FPropertyTableEvent Event = WPropertyTableWidget::Draw("DataEditor.Files", Rows, LEditorFieldsLibrary::MakeContext(Editor));
    Data.Changed = Event.Changed != IndexNone ? Event.Changed : Data.Changed;
    if (Event.Opened != IndexNone && Data.Files[Event.Opened].Asset != Data.Asset)
    {
        (void)Editor.RunCommand("asset.open", FCommandArguments().SetArgument("asset", Data.Files[Event.Opened].Asset.ToString()));
    }
}
