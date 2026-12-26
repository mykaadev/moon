#include "Editor/SharedPropertiesPanel/Libraries/LAssetValueTypesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetValuesRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"

void LAssetValueTypesLibrary::Register(MAssetValuesRegistry& Types)
{
    for (const FName Type : {FAssetsAssetTypes::Mesh, FAssetsAssetTypes::Texture})
    {
        FAssetValuesDesc Import;
        Import.Type = Type;
        Import.Read = &ReadImport;
        Import.MakeEdit = [](IEditorContext&, const FAssetEntry& Entry, const FAssetValues& Values)
        {
            return EditImport(Entry, Values);
        };
        Types.Register(MoveTemp(Import));
    }

    FAssetValuesDesc Material;
    Material.Type = FAssetsAssetTypes::Material;
    Material.Read = &ReadMaterial;
    Material.MakeEdit = [](IEditorContext& Editor, const FAssetEntry& Entry, const FAssetValues& Values) -> TResult<FFileEdit>
    {
        const FAssetId BasedOn = static_cast<const FMaterial*>(Values.Values.Get())->BasedOn;
        ENGINE_RETURN_IF_ERROR(LMaterialsLibrary::CheckBase(Editor.GetApplication().GetSubsystem<MAssetRegistry>(), Entry.Id, BasedOn));
        return EditData(Entry, [&Values](const FString&)
        {
            return LMaterialsLibrary::Write(*static_cast<const FMaterial*>(Values.Values.Get()), *static_cast<const FMaterial*>(Values.Base.Get()));
        });
    };
    Material.Show = [](IEditorContext& Editor, FAssetId Asset, const FAssetValues& Values)
    {
        Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().ShowMaterial(Asset, *static_cast<const FMaterial*>(Values.Values.Get()));
    };
    Types.Register(MoveTemp(Material));

    FAssetValuesDesc Data;
    Data.Type = FAssetsAssetTypes::Data;
    Data.Read = &ReadData;
    Data.MakeEdit = [](IEditorContext&, const FAssetEntry& Entry, const FAssetValues& Values)
    {
        return EditData(Entry, [&Values](const FString& Before)
        {
            return LDataFilesLibrary::Write(*Values.Values.GetStruct(), Values.Values.Get(), Before);
        });
    };
    Types.Register(MoveTemp(Data));
}

TResult<FAssetValues> LAssetValueTypesLibrary::ReadImport(IEditorContext& Editor, const FAssetEntry& Entry)
{
    TResult<FAssetMeta> Meta = LAssetFileLibrary::LoadMeta(Entry.File);
    ENGINE_RETURN_IF_ERROR(Meta);
    const FImportSettings Import = LAssetFileLibrary::FindImport(*Meta);
    FAssetValues Values;
    Values.Name = FString::Format("{} {}", Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetLabel(Entry.Type), Import.Struct->DisplayName);
    Values.Values = MStructObject(*Import.Struct);
    for (const FPropertyInfo& Property : Import.Struct->Properties)
    {
        LReflectionLibrary::Copy(Property, Values.Values.Get(), Import.Values);
    }
    return Values;
}

TResult<FFileEdit> LAssetValueTypesLibrary::EditImport(const FAssetEntry& Entry, const FAssetValues& Values)
{
    // The head is read again, so only the import settings change
    const TResult<FString> Before = LAssetFileLibrary::LoadHead(Entry.File);
    ENGINE_RETURN_IF_ERROR(Before);
    TResult<FAssetMeta> Meta = LAssetFileLibrary::ParseMeta(*Before, Entry.File);
    ENGINE_RETURN_IF_ERROR(Meta);
    const FImportSettings Import = LAssetFileLibrary::FindImport(*Meta);
    for (const FPropertyInfo& Property : Import.Struct->Properties)
    {
        LReflectionLibrary::Copy(Property, Import.Values, Values.Values.Get());
    }
    FFileEdit Edit;
    Edit.Path = Entry.File;
    Edit.bHead = true;
    Edit.Before = *Before;
    Edit.After = LAssetFileLibrary::WriteMeta(*Meta);
    return Edit;
}

TResult<FAssetValues> LAssetValueTypesLibrary::ReadMaterial(IEditorContext& Editor, const FAssetEntry& Entry)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FMaterial> Whole = LMaterialsLibrary::Load(Registry, Entry.Id);
    ENGINE_RETURN_IF_ERROR(Whole);
    TResult<FMaterial> Base = Whole->BasedOn.IsValid() ? LMaterialsLibrary::Load(Registry, Whole->BasedOn) : TResult<FMaterial>(FMaterial());
    ENGINE_RETURN_IF_ERROR(Base);
    Base->BasedOn = {};
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FMaterial>();
    FAssetValues Values;
    Values.Name = Struct.DisplayName;
    Values.Values = MStructObject(Struct);
    Values.Base = MStructObject(Struct);
    *static_cast<FMaterial*>(Values.Values.Get()) = *Whole;
    *static_cast<FMaterial*>(Values.Base.Get()) = *Base;
    return Values;
}

TResult<FAssetValues> LAssetValueTypesLibrary::ReadData(IEditorContext& Editor, const FAssetEntry& Entry)
{
    MApplication& Application = Editor.GetApplication();
    const FString Name = MAssetRegistry::GetDisplayName(Entry);
    const TResult<FString> Text = Application.GetSubsystem<MAssetRegistry>().LoadText(Entry.Id, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(Text);
    const TResult<const FStructInfo*> Struct = LDataFilesLibrary::FindStruct(Application.GetComponentTypes(), *Text, Name);
    ENGINE_RETURN_IF_ERROR(Struct);
    FAssetValues Values;
    Values.Name = (*Struct)->DisplayName;
    Values.Values = MStructObject(**Struct);
    ENGINE_RETURN_IF_ERROR(LDataFilesLibrary::Read(**Struct, Values.Values.Get(), *Text, Name));
    return Values;
}

TResult<FFileEdit> LAssetValueTypesLibrary::EditData(const FAssetEntry& Entry, const TFunction<FString(const FString& Before)>& MakeText)
{
    const TResult<FString> Before = LAssetFileLibrary::LoadText(Entry.File);
    ENGINE_RETURN_IF_ERROR(Before);
    FFileEdit Edit;
    Edit.Path = Entry.File;
    Edit.Before = *Before;
    Edit.After = MakeText(*Before);
    return Edit;
}
