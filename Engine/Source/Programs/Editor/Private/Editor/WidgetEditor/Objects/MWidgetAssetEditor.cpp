#include "Editor/WidgetEditor/Objects/MWidgetAssetEditor.h"

#include "Application/Objects/MApplication.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/WidgetEditor/Libraries/LWidgetEditorLibrary.h"
#include "Editor/WidgetEditor/Widgets/WWidgetEditorWidget.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"

MWidgetAssetEditor::MWidgetAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    LWidgetEditorLibrary::Read(Data, Editor);
}

void MWidgetAssetEditor::Read()
{
    // A drag goes on, such as one whose press ended a field and so saved the file; Refresh reads it once the drag ended
    if (Data.Drag == EWidgetDrag::None)
    {
        LWidgetEditorLibrary::Read(Data, Editor);
    }
}

TResult<FString> MWidgetAssetEditor::Save()
{
    return LWidgetEditorLibrary::Save(Data, Editor);
}

TResult<void> MWidgetAssetEditor::Select(FStringView Name)
{
    // A change of the widget that was chosen until now belongs to it
    if (HasChange())
    {
        ENGINE_RETURN_IF_ERROR(Save());
    }
    const int32 Index = Data.Screen.IsValid() ? Data.Screen->GetTree().Nodes.IndexOfByPredicate([Name](const FWidgetNode& Node)
    {
        return Node.Name == Name;
    }) : IndexNone;
    if (Index == IndexNone)
    {
        return MakeError("The screen has no widget '{}' any more.", Name);
    }
    Data.Selected = Index;
    return {};
}

void MWidgetAssetEditor::DrawView(FVector2 Size)
{
    WWidgetEditorWidget(Editor, Data).Draw(Size);
}

void MWidgetAssetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    if (!Data.Screen.IsValid())
    {
        return;
    }
    FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    Context.GetChoices = [this](const FPropertyRowView& Row) -> TOptional<TArray<FString>>
    {
        if (Row.Struct != &LReflectionLibrary::GetStruct<FWidgetNode>())
        {
            return {};
        }
        if (Row.Property->Name == "Class")
        {
            return Editor.GetApplication().GetRegistries().GetRegistry<MWidgetTypeRegistry>().GetNames();
        }
        if (Row.Property->Name != "Style")
        {
            return {};
        }
        TArray<FString> Names;
        for (const FWidgetStyle& Style : Data.Screen->GetStyles().Styles)
        {
            Names.Add(Style.Name);
        }
        return Names;
    };
    if (FWidgetNode* const Chosen = LWidgetEditorLibrary::FindSelected(Data))
    {
        WWidgetEditorWidget(Editor, Data).DrawAnchors();
        const FString ClassBefore = Chosen->Class;
        if (Fields.Draw("Chosen Widget", LReflectionLibrary::GetStruct<FWidgetNode>(), Chosen, Context))
        {
            if (Chosen->Class != ClassBefore)
            {
                Chosen->Object = Editor.GetApplication().GetRegistries().GetRegistry<MWidgetTypeRegistry>().Make(Chosen->Class);
            }
            LWidgetEditorLibrary::MarkChanged(Data, Editor);
        }
        if (Chosen->Type == EWidgetType::Custom && Chosen->Object.Struct != nullptr
            && Fields.Draw(Chosen->Object.Struct->DisplayName, *Chosen->Object.Struct, Chosen->Object.Object, Context))
        {
            LWidgetEditorLibrary::MarkChanged(Data, Editor);
        }
    }
    if (Fields.Draw("Screen", LReflectionLibrary::GetStruct<FWidgetTree>(), &Data.Screen->EditTree(), Context))
    {
        LWidgetEditorLibrary::MarkChanged(Data, Editor);
    }
}
