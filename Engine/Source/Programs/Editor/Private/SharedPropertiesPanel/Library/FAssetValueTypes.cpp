#include "SharedPropertiesPanel/Library/FAssetValueTypes.h"

#include "Application/MApplication.h"
#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "DataFiles/Library/FDataFiles.h"
#include "EditorRegistries/MAssetValues.h"
#include "MEditor.h"
#include "Materials/Library/FMaterials.h"
#include "Reflection/Library/FReflection.h"
#include "Rendering/MRenderAssets.h"

void FAssetValueTypes::Register(MAssetValues& Types)
{
    for (const FName Type : {FAssetsAssetTypes::Mesh, FAssetsAssetTypes::Texture})
    {
        FAssetValuesDesc Import;
        Import.Type = Type;
        Import.Read = &ReadImport;
        Import.MakeEdit = [](MEditorContext&, const FAssetEntry& Entry, const FAssetValues& Values)
        {
            return EditImport(Entry, Values);
        };
        if (Type == FAssetsAssetTypes::Mesh)
        {
            Import.OnSaved = [](MEditorContext& Editor, const TArray<FAssetId>& Assets, const TArray<const FAssetValues*>& Values)
            {
                TArray<FAssetId> InClusters;
                for (int32 Index = 0; Index < Assets.Num(); ++Index)
                {
                    if (static_cast<const FMeshImportSettings*>(Values[Index]->Values.Get())->bSelene)
                    {
                        InClusters.Add(Assets[Index]);
                    }
                }
                FAssetViewer::CookClusters(static_cast<MEditor&>(Editor), InClusters);
            };
        }
        Types.Register(MoveTemp(Import));
    }

    FAssetValuesDesc Material;
    Material.Type = FAssetsAssetTypes::Material;
    Material.Read = &ReadMaterial;
    Material.MakeEdit = [](MEditorContext& Editor, const FAssetEntry& Entry, const FAssetValues& Values) -> TResult<FFileEdit>
    {
        const FAssetId BasedOn = static_cast<const FMaterial*>(Values.Values.Get())->BasedOn;
        ENGINE_RETURN_IF_ERROR(FMaterials::CheckBase(Editor.GetApplication().GetSubsystem<MAssetRegistry>(), Entry.Id, BasedOn));
        return EditData(Entry, [&Values](const FString&)
        {
            return FMaterials::Write(*static_cast<const FMaterial*>(Values.Values.Get()), *static_cast<const FMaterial*>(Values.Base.Get()));
        });
    };
    Material.Show = [](MEditorContext& Editor, FAssetId Asset, const FAssetValues& Values)
    {
        Editor.GetApplication().GetSubsystem<MRenderAssets>().ShowMaterial(Asset, *static_cast<const FMaterial*>(Values.Values.Get()));
    };
    Types.Register(MoveTemp(Material));

    FAssetValuesDesc Data;
    Data.Type = FAssetsAssetTypes::Data;
    Data.Read = &ReadData;
    Data.MakeEdit = [](MEditorContext&, const FAssetEntry& Entry, const FAssetValues& Values)
    {
        return EditData(Entry, [&Values](const FString& Before)
        {
            return FDataFiles::Write(*Values.Values.GetStruct(), Values.Values.Get(), Before);
        });
    };
    Types.Register(MoveTemp(Data));
}

TResult<FAssetValues> FAssetValueTypes::ReadImport(MEditorContext& Editor, const FAssetEntry& Entry)
{
    TResult<FAssetMeta> Meta = FAssetFile::LoadMeta(Entry.File);
    ENGINE_RETURN_IF_ERROR(Meta);
    const FImportSettings Import = FAssetFile::FindImport(*Meta);
    FAssetValues Values;
    Values.Name = FString::Format("{} {}", Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetLabel(Entry.Type), Import.Struct->DisplayName);
    Values.Values = MStructObject(*Import.Struct);
    for (const FPropertyInfo& Property : Import.Struct->Properties)
    {
        FReflection::Copy(Property, Values.Values.Get(), Import.Values);
    }
    return Values;
}

TResult<FFileEdit> FAssetValueTypes::EditImport(const FAssetEntry& Entry, const FAssetValues& Values)
{
    // The head is read again, so only the import settings change
    const TResult<FString> Before = FAssetFile::LoadHead(Entry.File);
    ENGINE_RETURN_IF_ERROR(Before);
    TResult<FAssetMeta> Meta = FAssetFile::ParseMeta(*Before, Entry.File);
    ENGINE_RETURN_IF_ERROR(Meta);
    const FImportSettings Import = FAssetFile::FindImport(*Meta);
    for (const FPropertyInfo& Property : Import.Struct->Properties)
    {
        FReflection::Copy(Property, Import.Values, Values.Values.Get());
    }
    const FString Head = FAssetFile::WriteMeta(*Meta);
    FFileEdit Edit;
    Edit.Path = Entry.File;
    Edit.bHead = true;
    Edit.Before = *Before;
    Edit.After = FString(Head.View().Left(Head.View().Find(FAssetFile::DataMark)));
    return Edit;
}

TResult<FAssetValues> FAssetValueTypes::ReadMaterial(MEditorContext& Editor, const FAssetEntry& Entry)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FMaterial> Whole = FMaterials::Load(Registry, Entry.Id);
    ENGINE_RETURN_IF_ERROR(Whole);
    TResult<FMaterial> Base = Whole->BasedOn.IsValid() ? FMaterials::Load(Registry, Whole->BasedOn) : TResult<FMaterial>(FMaterial());
    ENGINE_RETURN_IF_ERROR(Base);
    Base->BasedOn = {};
    const FStructInfo& Struct = FReflection::GetStruct<FMaterial>();
    FAssetValues Values;
    Values.Name = Struct.DisplayName;
    Values.Values = MStructObject(Struct);
    Values.Base = MStructObject(Struct);
    *static_cast<FMaterial*>(Values.Values.Get()) = *Whole;
    *static_cast<FMaterial*>(Values.Base.Get()) = *Base;
    return Values;
}

TResult<FAssetValues> FAssetValueTypes::ReadData(MEditorContext& Editor, const FAssetEntry& Entry)
{
    MApplication& Application = Editor.GetApplication();
    const FString Name = MAssetRegistry::GetDisplayName(Entry);
    const TResult<FString> Text = Application.GetSubsystem<MAssetRegistry>().LoadText(Entry.Id, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(Text);
    const TResult<const FStructInfo*> Struct = FDataFiles::FindStruct(Application.GetComponentTypes(), *Text, Name);
    ENGINE_RETURN_IF_ERROR(Struct);
    FAssetValues Values;
    Values.Name = (*Struct)->DisplayName;
    Values.Values = MStructObject(**Struct);
    ENGINE_RETURN_IF_ERROR(FDataFiles::Read(**Struct, Values.Values.Get(), *Text, Name));
    return Values;
}

TResult<FFileEdit> FAssetValueTypes::EditData(const FAssetEntry& Entry, const TFunction<FString(const FString& Before)>& MakeText)
{
    const TResult<FString> Before = FAssetFile::LoadText(Entry.File);
    ENGINE_RETURN_IF_ERROR(Before);
    FFileEdit Edit;
    Edit.Path = Entry.File;
    Edit.Before = *Before;
    Edit.After = MakeText(*Before);
    return Edit;
}
