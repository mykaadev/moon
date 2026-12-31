#include "Editor/DataEditor/Objects/MDataAssetEditor.h"

#include "Application/Objects/MApplication.h"
#include "Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"
#include "Editor/DataEditor/Libraries/LDataEditorLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Properties/Widgets/WPropertyTableWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Registries/MComponentRegistry.h"

// The width of the search, in UI pixels
static constexpr float SearchWidth = 220.0f;

MDataAssetEditor::MDataAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Tab = Asset;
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

TResult<void> MDataAssetEditor::Select(FStringView Name)
{
    return LDataEditorLibrary::Select(Data, Editor, Name);
}

void MDataAssetEditor::AddFacts(TArray<FAssetFactSectionView>& Sections) const
{
    if (!Data.bTable)
    {
        return;
    }
    FAssetFactSectionView Table = FAssetFactSectionView("Table");
    Table.AddFact("Rows", FString::Format("{}", Data.Files.Num()));
    Table.AddFact("Holds", Data.Struct != nullptr ? FString(Data.Struct->DisplayName) : FString("Nothing yet"));
    Sections.Add(MoveTemp(Table));
    Sections.Add(LAssetViewerLibrary::MakeUsers("Row Used By", Data.Users, Editor));
}

void MDataAssetEditor::DrawView(FVector2 Size)
{
    LDataEditorLibrary::Refresh(Data, Editor);
    LUILibrary::BeginRegion("DataEditor", Size, true);
    RunKeys();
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
        Open != nullptr && Fields.Draw("Values", *Data.Struct, Open->Values.Get(), LEditorFieldsLibrary::MakeContext(Editor), {}, Data.bTable ? Open->Name.View() : FStringView()))
    {
        LDataEditorLibrary::MarkChanged(Data);
    }
}

void MDataAssetEditor::DrawChoices()
{
    const TArray<const FStructInfo*>& Structs = Editor.GetApplication().GetComponentTypes().GetStructs();
    if (Structs.IsEmpty())
    {
        LUILibrary::TextWrapped("The game has no data types yet. A module adds one with RegisterStruct, and this asset can hold its values.", EUITone::Muted);
        return;
    }
    LUILibrary::TextInFont(Data.bTable ? "What does each row hold?" : "What does it hold?", EUIFont::Strong);
    // The engine's modules add their types before the game does, so the last ones, the game's own, are shown first
    for (int32 Index = Structs.Num() - 1; Index >= 0; --Index)
    {
        const bool bChosen = LUILibrary::Button(Structs[Index]->DisplayName);
        LUILibrary::Tooltip(FString::Format("{}\n{}", Structs[Index]->DisplayName, Data.bTable ? "Every row of the table is one of these." : "Makes this file hold the values of this data type."));
        if (bChosen)
        {
            WMenuListWidget::Notify(LDataEditorLibrary::ChooseStruct(Data, Editor, Index));
            return;
        }
    }
}

void MDataAssetEditor::DrawTable()
{
    DrawTableBar();
    DrawBreaks();
    if (Data.Struct == nullptr)
    {
        return;
    }
    const FUITableSort Before = Data.Sort;
    const TArray<FPropertyTableRow> Rows = LDataEditorLibrary::GetRows(Data, Editor);
    const FPropertyTableEvent Event = WPropertyTableWidget::Draw("DataEditor.Files", Rows, LEditorFieldsLibrary::MakeContext(Editor), 0.0f, {}, &Data.Sort);
    Data.Changed = Event.Changed != IndexNone ? Data.Shown[Event.Changed] : Data.Changed;
    if (Event.Menu != IndexNone)
    {
        if (!Rows[Event.Menu].bSelected)
        {
            LDataEditorLibrary::Press(Data, Editor, Event.Menu, false, false);
        }
        LUILibrary::OpenPopupMenu("DataEditor.Row");
    }
    else if (Event.Picked != IndexNone)
    {
        LDataEditorLibrary::Press(Data, Editor, Event.Picked, LUILibrary::IsCtrlDown(), LUILibrary::IsShiftDown());
    }
    DrawMenu("DataEditor.Row", false);
    if (Event.Named != IndexNone)
    {
        WMenuListWidget::Notify(LDataEditorLibrary::EndRename(Data, Editor));
    }
    if (Data.Sort != Before)
    {
        LDataEditorLibrary::Arrange(Data, Editor);
    }
    if (Event.Opened != IndexNone && Data.Files[Data.Shown[Event.Opened]].Asset != Data.Tab)
    {
        WMenuListWidget::Notify(LDataEditorLibrary::Run(Data, Editor, Data.bTable ? EDataEditorAction::Rename : EDataEditorAction::Open));
    }
}

void MDataAssetEditor::DrawTableBar()
{
    // How many there are, the search, and at the right what makes one more and the menu
    const FString New = Data.bTable ? FString("New Row") : FString::Format("New {}", Data.Struct->DisplayName);
    LUILibrary::AlignToFields();
    LUILibrary::TextInFont(FString::Format("{} \xC2\xB7 {}", Data.Struct->DisplayName, Data.Files.Num()), EUIFont::Strong);
    LUILibrary::SameLine();
    LUILibrary::SetNextWidth(LUILibrary::Scaled(SearchWidth));
    if (LUILibrary::SearchBox("DataEditor.Search", Data.Search, "Search rows"))
    {
        LDataEditorLibrary::Arrange(Data, Editor);
    }
    if (Data.Shown.Num() != Data.Files.Num())
    {
        LUILibrary::SameLine();
        LUILibrary::Text(FString::Format("{} found", Data.Shown.Num()), EUITone::Muted);
    }
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth(New, EUIIcon::Plus) + LUILibrary::GetFieldHeight() + LUILibrary::GetItemSpacing().X);
    const bool bNew = LUILibrary::Button(New, EUIButton::Secondary, EUIIcon::Plus);
    LUILibrary::Tooltip(Data.bTable ? FString("New Row\nAdds a row at the end of the table.")
                                    : FString::Format("{}\nMakes another file of this type beside this one, and opens it.", New));
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::Ellipsis, "More\nCopy to and paste from a spreadsheet, and turn files into a table or back."))
    {
        LUILibrary::OpenPopupMenu("DataEditor.More");
    }
    DrawMenu("DataEditor.More", true);
    if (bNew)
    {
        WMenuListWidget::Notify(LDataEditorLibrary::MakeAnother(Data, Editor));
    }
}

void MDataAssetEditor::DrawBreaks()
{
    if (Data.Breaks.IsEmpty())
    {
        return;
    }
    LUILibrary::Text(Data.Breaks, EUITone::Warning);
    LUILibrary::SameLine();
    const bool bDelete = LUILibrary::Button("Delete Anyway", EUIButton::Danger);
    LUILibrary::Tooltip("Delete Anyway\nWhat uses it then points at nothing. Undo brings it back.");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Keep It", EUIButton::Ghost))
    {
        Data.Breaks.Clear();
    }
    if (bDelete)
    {
        WMenuListWidget::Notify(LDataEditorLibrary::Run(Data, Editor, EDataEditorAction::DeleteAnyway));
    }
}

void MDataAssetEditor::DrawMenu(FStringView Id, bool bAll)
{
    if (!LUILibrary::BeginPopupMenu(Id))
    {
        return;
    }
    const TArray<FMenuItem> Items = LDataEditorLibrary::BuildMenu(Data, Editor, bAll);
    WMenuListWidget::DrawAndRun(Items, [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return Item.Type == EMenuItemType::Action ? LDataEditorLibrary::Run(Data, Editor, static_cast<EDataEditorAction>(Item.Action)) : LMenusLibrary::Run(Editor, Item);
    });
    LUILibrary::EndPopupMenu();
}

void MDataAssetEditor::RunKeys()
{
    if (!LUILibrary::IsRegionFocused() || Data.Struct == nullptr || Editor.IsPlaying())
    {
        return;
    }

    // Held, so that Delete here never changes the scene. The keys are those that the scene uses, also when a person changed them
    struct FPair
    {
        EContentAction Key;
        EDataEditorAction Action;
    };
    static constexpr FPair Pairs[] = {
        {EContentAction::Delete, EDataEditorAction::Delete},
        {EContentAction::Rename, EDataEditorAction::Rename},
        {EContentAction::Duplicate, EDataEditorAction::Duplicate},
        {EContentAction::Copy, EDataEditorAction::Copy},
        {EContentAction::Paste, EDataEditorAction::Paste},
        {EContentAction::SelectAll, EDataEditorAction::SelectAll},
    };
    for (const FContentKeyView& Key : LContentBrowserLibrary::GetKeys(Editor))
    {
        for (const FPair& Pair : Pairs)
        {
            if (Pair.Key != Key.Action)
            {
                continue;
            }
            LUILibrary::HoldShortcut(Key.Keys);
            if (LUILibrary::IsShortcutPressed(Key.Keys))
            {
                WMenuListWidget::Notify(LDataEditorLibrary::Run(Data, Editor, Pair.Action));
            }
        }
    }
}
