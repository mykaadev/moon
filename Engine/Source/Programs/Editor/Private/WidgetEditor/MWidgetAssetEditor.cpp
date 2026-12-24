#include "WidgetEditor/MWidgetAssetEditor.h"

#include "Application/MApplication.h"
#include "AssetEditors/UI/SAssetFields.h"
#include "Common/Library/FEditorFields.h"
#include "GameUI/MWidgetTypes.h"
#include "MEditor.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FReflection.h"
#include "WidgetEditor/Library/FWidgetEditor.h"
#include "WidgetEditor/UI/SWidgetEditor.h"

MWidgetAssetEditor::MWidgetAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    FWidgetEditor::Read(Data, Editor);
}

void MWidgetAssetEditor::Read()
{
    // A drag goes on, such as one whose press ended a field and so saved the file; Refresh reads it once the drag ended
    if (Data.Drag == EWidgetDrag::None)
    {
        FWidgetEditor::Read(Data, Editor);
    }
}

TResult<FString> MWidgetAssetEditor::Save()
{
    return FWidgetEditor::Save(Data, Editor);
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
    SWidgetEditor(Editor, Data).Draw(Size);
}

void MWidgetAssetEditor::DrawFields(SAssetFields& Fields)
{
    if (!Data.Screen.IsValid())
    {
        return;
    }
    FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
    Context.GetChoices = [this](const FPropertyRowView& Row) -> TOptional<TArray<FString>>
    {
        if (Row.Struct != &FReflection::GetStruct<FWidgetNode>())
        {
            return {};
        }
        if (Row.Property->Name == "Class")
        {
            return Editor.GetApplication().GetRegistries().GetRegistry<MWidgetTypes>().GetNames();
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
    if (FWidgetNode* const Chosen = FWidgetEditor::FindSelected(Data))
    {
        SWidgetEditor(Editor, Data).DrawAnchors();
        const FString ClassBefore = Chosen->Class;
        if (Fields.Draw("Chosen Widget", FReflection::GetStruct<FWidgetNode>(), Chosen, Context))
        {
            if (Chosen->Class != ClassBefore)
            {
                Chosen->Object = Editor.GetApplication().GetRegistries().GetRegistry<MWidgetTypes>().Make(Chosen->Class);
            }
            FWidgetEditor::MarkChanged(Data, Editor);
        }
        if (Chosen->Type == EWidgetType::Custom && Chosen->Object.Struct != nullptr
            && Fields.Draw(Chosen->Object.Struct->DisplayName, *Chosen->Object.Struct, Chosen->Object.Object, Context))
        {
            FWidgetEditor::MarkChanged(Data, Editor);
        }
    }
    if (Fields.Draw("Screen", FReflection::GetStruct<FWidgetTree>(), &Data.Screen->EditTree(), Context))
    {
        FWidgetEditor::MarkChanged(Data, Editor);
    }
}
