#include "Assets/Materials/Libraries/LMaterialsLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Meshes/Types/MeshesTypes.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"

/** The table of a .material file that holds its values */
static constexpr FStringView Table = "Material";

FMaterialKindRules LMaterialsLibrary::GetRules(EMaterialKind Kind)
{
    FMaterialKindRules Rules;
    switch (Kind)
    {
    case EMaterialKind::Solid:
        Rules.bGraphs = true;
        break;
    case EMaterialKind::Glass:
        Rules.bSeeThrough = true;
        Rules.bSorted = true;
        Rules.bGraphs = true;
        break;
    case EMaterialKind::Water:
        Rules.bSeeThrough = true;
        break;
    }
    return Rules;
}

TResult<FMaterial> LMaterialsLibrary::Load(const MAssetRegistry& Registry, FAssetId Id)
{
    // The files from the material up to the one that is based on none
    TArray<FAssetId> Ids;
    TArray<FString> Names;
    TArray<FString> Texts;
    FAssetId BasedOn;
    for (FAssetId Next = Id; Next.IsValid();)
    {
        if (Ids.Contains(Next))
        {
            return MakeError("The material '{}' is based on itself, through {}. Base one of them on another material.",
                Names[0], FString::Join(Names, ", "));
        }
        const TResult<FString> Text = Registry.LoadText(Next, FAssetsAssetTypes::Material);
        if (Text.IsError())
        {
            return Names.IsEmpty() ? Text.GetError()
                                   : MakeError("The material that '{}' is based on cannot be read: {}", Names.Last(), Text.GetError().Message);
        }
        Ids.Add(Next);
        Names.Add(MAssetRegistry::GetDisplayName(*Registry.FindAsset(Next)));
        Texts.Add(Text.GetValue());
        FMaterial Own;
        ENGINE_RETURN_IF_ERROR(Read(Own, Texts.Last(), Names.Last()));
        if (Ids.Num() == 1)
        {
            BasedOn = Own.BasedOn;
        }
        Next = Own.BasedOn;
    }
    if (Texts.IsEmpty())
    {
        return MakeError("No material is named.");
    }

    FMaterial Material;
    for (int32 Index = Texts.Num() - 1; Index >= 0; --Index)
    {
        // Each file lists only the values that it changes; the others stay as in the material below it
        TArray<FMaterialValue> Below = MoveTemp(Material.Values);
        Material.Values = {};
        ENGINE_RETURN_IF_ERROR(Read(Material, Texts[Index], Names[Index]));
        for (FMaterialValue& Value : Below)
        {
            const bool bChanged = Material.Values.ContainsByPredicate([&Value](const FMaterialValue& Own)
            {
                return Own.Name == Value.Name;
            });
            if (!bChanged)
            {
                Material.Values.Add(MoveTemp(Value));
            }
        }
    }
    Material.BasedOn = BasedOn;
    return Material;
}

TResult<void> LMaterialsLibrary::CheckBase(const MAssetRegistry& Registry, FAssetId Id, FAssetId BasedOn)
{
    TArray<FAssetId> Ids;
    for (FAssetId Next = BasedOn; Next.IsValid() && !Ids.Contains(Next);)
    {
        if (Next == Id)
        {
            const FAssetEntry* const Entry = Registry.FindAsset(Id);
            return MakeError("The material '{}' would be based on itself. Base it on another material.",
                Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : Id.ToString());
        }
        Ids.Add(Next);
        const TResult<FString> Text = Registry.LoadText(Next, FAssetsAssetTypes::Material);
        ENGINE_RETURN_IF_ERROR(Text);
        FMaterial Base;
        ENGINE_RETURN_IF_ERROR(Read(Base, *Text, MAssetRegistry::GetDisplayName(*Registry.FindAsset(Next))));
        Next = Base.BasedOn;
    }
    return {};
}

TResult<void> LMaterialsLibrary::Read(FMaterial& Material, FStringView Text, FStringView FileName)
{
    if (const TResult<void> Read = LPropertyTextLibrary::Read(LReflectionLibrary::GetStruct<FMaterial>(), &Material, Text, Table); Read.IsError())
    {
        return MakeError("The material '{}': {}", FileName, Read.GetError().Message);
    }
    return {};
}

FString LMaterialsLibrary::Write(const FMaterial& Material, const FMaterial& Base)
{
    // What the other one is based on is no value of this one
    FMaterial Compared = Base;
    Compared.BasedOn = {};
    Compared.Values = {};
    FMaterial Own = Material;
    Own.Values.RemoveAll([&Base](const FMaterialValue& Value) { return Base.Values.Contains(Value); });
    return FString::Format("[{}]\n{}", Table,
        LPropertyTextLibrary::WriteDifferences(LReflectionLibrary::GetStruct<FMaterial>(), &Own, &Compared, Table));
}

TResult<FMaterial> LMaterialsLibrary::Save(
    const MAssetRegistry& Registry, FAssetId Id, const FMaterial& Material, const FMaterial& Base)
{
    const TResult<FString> Before = Registry.LoadText(Id, FAssetsAssetTypes::Material);
    ENGINE_RETURN_IF_ERROR(Before);
    const FAssetEntry& Entry = *Registry.FindAsset(Id);
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(Entry));
    ENGINE_RETURN_IF_ERROR(LAssetFileLibrary::SaveData(Entry.File, Write(Material, Base)));
    TResult<FMaterial> Saved = Load(Registry, Id);
    if (Saved.IsError())
    {
        ENGINE_RETURN_IF_ERROR(LAssetFileLibrary::SaveData(Entry.File, Before.GetValue()));
    }
    return Saved;
}

FMeshMaterial LMaterialsLibrary::MakeMeshMaterial(const FMaterial& Material)
{
    const FLinearColor Light = FLinearColor::FromColor(Material.Emissive);
    const float Strength = Material.EmissiveStrength;
    FMeshMaterial Surface;
    Surface.BaseColor = FLinearColor::FromColor(Material.Color);
    Surface.BaseColor.A = Material.Kind == EMaterialKind::Glass ? Material.Opacity : 1.0f;
    Surface.Kind = Material.Kind;
    Surface.Water = Material.Water;
    Surface.Metallic = Material.Metallic;
    Surface.Roughness = Material.Roughness;
    Surface.Emissive = FLinearColor(Light.R * Strength, Light.G * Strength, Light.B * Strength, 0.0f);
    Surface.Sides = Material.Sides;
    Surface.AlphaCutoff = Material.bCutOut && !GetRules(Material.Kind).bSeeThrough ? 0.5f : 0.0f;
    Surface.ColorMap = Material.ColorMap;
    Surface.NormalMap = Material.NormalMap;
    Surface.NormalScale = Material.NormalStrength;
    Surface.OrmMap = Material.OrmMap;
    Surface.Tiling = LMathLibrary::Max(Material.Tiling, 0.001f);
    Surface.LineColor = Material.LineColor;
    Surface.Square = LMathLibrary::Max(Material.Square, 0.0f);
    return Surface;
}
