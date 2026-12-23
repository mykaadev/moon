#include "SharedPropertiesPanel/UI/SSharedPropertiesPanel.h"

#include "AssetEditors/UI/SAssetFields.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "SharedPropertiesPanel/Library/FSharedProperties.h"
#include "UI/Widgets/SUI.h"

SSharedPropertiesPanel::SSharedPropertiesPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FSharedProperties::RegisterCommands(*this, Data, Editor);
    FUIPanelDesc Panel(FEditorPanels::SharedProperties, "Shared Properties");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.Icon = EUIIcon::Layers;
    Panel.DefaultSize = FVector2(400.0f, 480.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void SSharedPropertiesPanel::Draw()
{
    // Not in Update, as many files can change while nobody sees the window
    FSharedProperties::Refresh(Data, Editor);
    if (!Data.Assets.IsEmpty())
    {
        DrawHeader();
    }
    if (Data.Groups.IsEmpty())
    {
        SUI::TextWrapped(FSharedProperties::GetEmptyText(Data, Editor), EUITone::Faint);
        return;
    }
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    (void)SUI::SearchBox("SharedProperties.Search", Data.Fields.Search, "Search properties");
    SUI::BeginRegion("SharedProperties.Fields", SUI::GetAvailableSize());
    DrawGroups();
    SUI::EndRegion();
}

void SSharedPropertiesPanel::DrawHeader() const
{
    SUI::TextInFont(Data.Title, EUIFont::Strong);
    SUI::Tooltip(Data.Names);
    if (!Data.LeftOut.IsEmpty())
    {
        SUI::SameLine();
        SUI::Text(Data.LeftOut, EUITone::Warning);
        SUI::Tooltip(Data.LeftOutReasons);
    }
}

void SSharedPropertiesPanel::DrawGroups()
{
    SAssetFields Fields = SAssetFields(Data.Fields, SUI::GetAvailableSize().X);
    for (int32 Index = 0; Index < Data.Groups.Num(); ++Index)
    {
        const FSharedGroup& Group = Data.Groups[Index];
        const MStructObject& Shown = Group.Assets.Last().Values.Values;
        const FPropertyEditFunction BeforeEdit = [this, Index](const FPropertyEdit& Edit)
        {
            FSharedProperties::BeforeEdit(Data, Index, Edit);
        };
        if (Fields.Draw(FSharedProperties::GetHeading(Group), *Shown.GetStruct(), Shown.Get(),
                FSharedProperties::MakeContext(Data, Editor, Index), BeforeEdit))
        {
            FSharedProperties::AfterEdit(Data, Editor, Index);
        }
    }
    if (Data.Changed != IndexNone && !SUI::IsFieldChanging())
    {
        SMenuList::Notify(FSharedProperties::Save(Data, Editor));
    }
}
