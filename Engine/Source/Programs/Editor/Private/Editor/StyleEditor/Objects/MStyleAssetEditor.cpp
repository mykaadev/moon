#include "Editor/StyleEditor/Objects/MStyleAssetEditor.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/StyleEditor/Libraries/LStyleEditorLibrary.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "EditorFramework/Properties/Widgets/WPropertyTableWidget.h"
#include "UI/Libraries/LUILibrary.h"

// The menu of a style's row
static constexpr FStringView MenuId = "StyleEditor.Row";

MStyleAssetEditor::MStyleAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    LStyleEditorLibrary::Read(Data, Editor);
}

void MStyleAssetEditor::Read()
{
    LStyleEditorLibrary::Read(Data, Editor);
}

TResult<FString> MStyleAssetEditor::Save()
{
    return LStyleEditorLibrary::Save(Data, Editor);
}

void MStyleAssetEditor::DrawView(FVector2 Size)
{
    LStyleEditorLibrary::Refresh(Data, Editor);
    LUILibrary::BeginRegion("StyleEditor", Size, true);
    if (!Data.Problem.IsEmpty())
    {
        LUILibrary::TextWrapped(Data.Problem, EUITone::Error);
        LUILibrary::EndRegion();
        return;
    }
    LUILibrary::TextInFont("Styles", EUIFont::Strong);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth("New Style", EUIIcon::Plus));
    if (LUILibrary::Button("New Style", EUIButton::Secondary, EUIIcon::Plus))
    {
        LStyleEditorLibrary::Add(Data);
    }
    LUILibrary::Tooltip("Adds a style, a copy of the chosen one");
    const TArray<FPropertyTableRow> Rows = LStyleEditorLibrary::GetRows(Data);
    FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    Context.HiddenProperties = {"Name"};
    const FPropertyTableEvent Event = WPropertyTableWidget::Draw("StyleEditor.Styles", Rows, Context);
    Data.bChanged |= Event.Changed != IndexNone;
    for (const int32 Chosen : {Event.Picked, Event.Changed, Event.Menu})
    {
        Data.Selected = Chosen != IndexNone ? Chosen : Data.Selected;
    }
    RunActions(Event.Menu != IndexNone);
    LUILibrary::EndRegion();
}

void MStyleAssetEditor::RunActions(bool bOpenMenu)
{
    if (bOpenMenu)
    {
        LUILibrary::OpenPopupMenu(MenuId);
    }
    bool bDuplicate = false;
    bool bDelete = false;
    if (LUILibrary::BeginPopupMenu(MenuId))
    {
        bDuplicate = LUILibrary::MenuItem("Duplicate", "Ctrl D");
        bDelete = LUILibrary::ToneMenuItem("Delete", "Del", EUITone::Error);
        LUILibrary::EndPopupMenu();
    }
    if (LUILibrary::IsPanelFocused() && LStyleEditorLibrary::FindSelected(Data) != nullptr)
    {
        LUILibrary::HoldShortcut("Ctrl D");
        LUILibrary::HoldShortcut("Del");
        bDuplicate |= LUILibrary::IsShortcutPressed("Ctrl D");
        bDelete |= LUILibrary::IsShortcutPressed("Del");
    }
    if (bDuplicate)
    {
        LStyleEditorLibrary::Add(Data);
    }
    else if (bDelete)
    {
        LStyleEditorLibrary::Delete(Data);
    }
}

void MStyleAssetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    if (FWidgetStyle* const Chosen = LStyleEditorLibrary::FindSelected(Data))
    {
        Data.bChanged |= Fields.Draw("Chosen Style", LReflectionLibrary::GetStruct<FWidgetStyle>(), Chosen, LEditorFieldsLibrary::MakeContext(Editor));
    }
}
