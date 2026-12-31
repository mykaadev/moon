#include "World/DataFiles/Libraries/LDataAssetTypesLibrary.h"

#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetTable.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/Registries/MComponentRegistry.h"

LDataAssetTypesLibrary::FFileForm::FFileForm(const FStructInfo& InStruct, const void* New)
    : Struct(InStruct)
    , Key(MComponentRegistry::GetKey(InStruct))
    , Noun(InStruct.DisplayName.ToLower())
    , NewText(LDataFilesLibrary::Write(InStruct, New))
{
}

FName LDataAssetTypesLibrary::Register(MAssetTypeRegistry& AssetTypes, const FFileForm& Form, FAssetTypeDesc Look)
{
    Look.Name = FName::FromRuntime(Form.Key);
    Look.Struct = &Form.Struct;
    Look.bTextReferences = true;
    Look.bInTables = true;
    if (Look.Label.IsEmpty())
    {
        Look.Label = Form.Struct.DisplayName;
    }
    if (Look.Noun.IsEmpty())
    {
        Look.Noun = Form.Noun;
    }
    if (Look.Summary.IsEmpty())
    {
        Look.Summary = Form.Struct.Tooltip;
    }
    if (!Look.NewText.IsSet())
    {
        Look.NewText = Form.NewText.View();
    }
    Look.GetTables = [&Form](const FTomlNode& Root, FStringView) -> TResult<TArray<FAssetTable>>
    {
        FAssetTable Table;
        Table.Table = Root[Form.Key];
        Table.Struct = &Form.Struct;
        return TArray<FAssetTable>{MoveTemp(Table)};
    };
    Look.GetTableTypes = [&Form]()
    {
        return TArray<const FStructInfo*>{&Form.Struct};
    };
    const FName Name = Look.Name;
    AssetTypes.Register(MoveTemp(Look));
    return Name;
}
