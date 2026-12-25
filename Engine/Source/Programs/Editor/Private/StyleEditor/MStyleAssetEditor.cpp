#include "StyleEditor/MStyleAssetEditor.h"

#include "AssetEditors/UI/SAssetFields.h"
#include "Common/Library/FEditorFields.h"
#include "MEditor.h"
#include "Properties/PropertiesTypes.h"
#include "Properties/UI/SPropertyTable.h"
#include "Reflection/Library/FReflection.h"
#include "StyleEditor/Library/FStyleEditor.h"
#include "UI/Widgets/SUI.h"

// The menu of a style's row
static constexpr FStringView MenuId = "StyleEditor.Row";

MStyleAssetEditor::MStyleAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    FStyleEditor::Read(Data, Editor);
}

void MStyleAssetEditor::Read()
{
    FStyleEditor::Read(Data, Editor);
}

TResult<FString> MStyleAssetEditor::Save()
{
    return FStyleEditor::Save(Data, Editor);
}

void MStyleAssetEditor::DrawView(FVector2 Size)
{
    FStyleEditor::Refresh(Data, Editor);
    SUI::BeginRegion("StyleEditor", Size, true);
    if (!Data.Problem.IsEmpty())
    {
        SUI::TextWrapped(Data.Problem, EUITone::Error);
        SUI::EndRegion();
        return;
    }
    SUI::TextInFont("Styles", EUIFont::Strong);
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth("New Style", EUIIcon::Plus));
    if (SUI::Button("New Style", EUIButton::Secondary, EUIIcon::Plus))
    {
        FStyleEditor::Add(Data);
    }
    SUI::Tooltip("Adds a style, a copy of the chosen one");
    const TArray<FPropertyTableRow> Rows = FStyleEditor::GetRows(Data);
    FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
    Context.HiddenProperties = {"Name"};
    const FPropertyTableEvent Event = SPropertyTable::Draw("StyleEditor.Styles", Rows, Context);
    Data.bChanged |= Event.Changed != IndexNone;
    for (const int32 Chosen : {Event.Picked, Event.Changed, Event.Menu})
    {
        Data.Selected = Chosen != IndexNone ? Chosen : Data.Selected;
    }
    RunActions(Event.Menu != IndexNone);
    SUI::EndRegion();
}

void MStyleAssetEditor::RunActions(bool bOpenMenu)
{
    if (bOpenMenu)
    {
        SUI::OpenPopupMenu(MenuId);
    }
    bool bDuplicate = false;
    bool bDelete = false;
    if (SUI::BeginPopupMenu(MenuId))
    {
        bDuplicate = SUI::MenuItem("Duplicate", "Ctrl D");
        bDelete = SUI::ToneMenuItem("Delete", "Del", EUITone::Error);
        SUI::EndPopupMenu();
    }
    if (SUI::IsPanelFocused() && FStyleEditor::FindSelected(Data) != nullptr)
    {
        SUI::HoldShortcut("Ctrl D");
        SUI::HoldShortcut("Del");
        bDuplicate |= SUI::IsShortcutPressed("Ctrl D");
        bDelete |= SUI::IsShortcutPressed("Del");
    }
    if (bDuplicate)
    {
        FStyleEditor::Add(Data);
    }
    else if (bDelete)
    {
        FStyleEditor::Delete(Data);
    }
}

void MStyleAssetEditor::DrawFields(SAssetFields& Fields)
{
    if (FWidgetStyle* const Chosen = FStyleEditor::FindSelected(Data))
    {
        Data.bChanged |= Fields.Draw("Chosen Style", FReflection::GetStruct<FWidgetStyle>(), Chosen, FEditorFields::MakeContext(Editor));
    }
}
