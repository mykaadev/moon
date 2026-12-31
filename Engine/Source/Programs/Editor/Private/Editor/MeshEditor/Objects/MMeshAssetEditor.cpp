#include "Editor/MeshEditor/Objects/MMeshAssetEditor.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Editor/Common/Libraries/LAssetMetaEditsLibrary.h"
#include "Editor/MeshEditor/Libraries/LMeshFactsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Types/AssetEditorsTypes.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Libraries/LUILibrary.h"

MMeshAssetEditor::MMeshAssetEditor(MEditor& InEditor, FAssetId InAsset)
    : Editor(InEditor)
    , Asset(InAsset)
    , Model(InEditor, false)
{
    Model.Show(Asset);
}

void MMeshAssetEditor::AddFacts(TArray<FAssetFactSectionView>& Sections) const
{
    if (const TSharedPtr<const FMeshData> Mesh = Model.FindMesh(); Mesh.IsValid())
    {
        LMeshFactsLibrary::AddFacts(Sections, *Mesh);
        return;
    }
    Sections.Emplace("Geometry").AddFact("Triangles", "reading\xE2\x80\xA6");
}

void MMeshAssetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    // The import settings are right above it
    const TSharedPtr<const FMeshData> Mesh = Model.FindMesh();
    const TOptional<FAssetSizeHintView> Hint =
        Mesh.IsValid() && !Fields.GetData().bReadOnly ? LMeshFactsLibrary::FindSizeHint(Mesh->BoundsMax - Mesh->BoundsMin) : TOptional<FAssetSizeHintView>();
    if (!Hint.IsSet())
    {
        return;
    }
    LUILibrary::Text(Hint->Text, EUITone::Warning);
    if (LUILibrary::Button(Hint->Fix))
    {
        WMenuListWidget::Notify(Scale(Hint->Factor));
    }
    LUILibrary::Tooltip(FString::Format("{}\nImports the model again at the new size.", Hint->Fix));
}

TResult<FString> MMeshAssetEditor::Scale(float Factor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Asset);
    const FString Name = Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString();
    ENGINE_RETURN_IF_ERROR(LAssetMetaEditsLibrary::Change(Editor, Asset, FString::Format("Import Settings of {}", Name), [Factor](FAssetMeta& Meta)
    {
        Meta.MeshImport.Scale *= Factor;
    }));
    return FString::Format("Saved the import settings of {}.", Name);
}
