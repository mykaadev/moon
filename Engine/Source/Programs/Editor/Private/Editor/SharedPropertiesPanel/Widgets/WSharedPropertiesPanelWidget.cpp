#include "Editor/SharedPropertiesPanel/Widgets/WSharedPropertiesPanelWidget.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/SharedPropertiesPanel/Libraries/LSharedPropertiesLibrary.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Libraries/LUILibrary.h"

WSharedPropertiesPanelWidget::WSharedPropertiesPanelWidget(MEditor& InEditor, FSharedPropertiesData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WSharedPropertiesPanelWidget::Draw()
{
    // Not in Update, as many files can change while nobody sees the window
    LSharedPropertiesLibrary::Refresh(Data, Editor);
    if (!Data.Assets.IsEmpty())
    {
        DrawHeader();
    }
    if (Data.Groups.IsEmpty())
    {
        LUILibrary::TextWrapped(LSharedPropertiesLibrary::GetEmptyText(Data, Editor), EUITone::Faint);
        return;
    }
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
    (void)LUILibrary::SearchBox("SharedProperties.Search", Data.Fields.Search, "Search properties");
    LUILibrary::BeginRegion("SharedProperties.Fields", LUILibrary::GetAvailableSize());
    DrawGroups();
    LUILibrary::EndRegion();
}

void WSharedPropertiesPanelWidget::DrawHeader() const
{
    LUILibrary::TextInFont(Data.Title, EUIFont::Strong);
    LUILibrary::Tooltip(Data.Names);
    if (!Data.LeftOut.IsEmpty())
    {
        LUILibrary::SameLine();
        LUILibrary::Text(Data.LeftOut, EUITone::Warning);
        LUILibrary::Tooltip(Data.LeftOutReasons);
    }
}

void WSharedPropertiesPanelWidget::DrawGroups()
{
    WAssetFieldsWidget Fields = WAssetFieldsWidget(Data.Fields, LUILibrary::GetAvailableSize().X);
    for (int32 Index = 0; Index < Data.Groups.Num(); ++Index)
    {
        const FSharedGroup& Group = Data.Groups[Index];
        const MStructObject& Shown = Group.Assets.Last().Values.Values;
        const FPropertyEditFunction BeforeEdit = [this, Index](const FPropertyEdit& Edit)
        {
            LSharedPropertiesLibrary::BeforeEdit(Data, Index, Edit);
        };
        if (Fields.Draw(LSharedPropertiesLibrary::GetHeading(Group), *Shown.GetStruct(), Shown.Get(),
                LSharedPropertiesLibrary::MakeContext(Data, Editor, Index), BeforeEdit))
        {
            LSharedPropertiesLibrary::AfterEdit(Data, Editor, Index);
        }
    }
    if (Data.Changed != IndexNone && !LUILibrary::IsFieldChanging())
    {
        WMenuListWidget::Notify(LSharedPropertiesLibrary::Save(Data, Editor));
    }
}
