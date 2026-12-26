#include "Assets/Meshes/Libraries/LGltfFileLibrary.h"

#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "Assets/Meshes/Types/FGltfImport.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Strings/Libraries/LCharLibrary.h"

#include <cgltf.h>

// glTF gives emission in watts per square meter per steradian; lumens per watt at the eye's peak
static constexpr float LumensPerWatt = 683.0f;

void LGltfReaderLibrary::AddMaterials(FGltfImport& Import)
{
    const cgltf_data& Data = *Import.Data;
    for (cgltf_size Index = 0; Index < Data.materials_count; ++Index)
    {
        const cgltf_material& Source = Data.materials[Index];
        const FString Name = Source.name != nullptr ? FString(Source.name) : FString::Format("{}", Index);
        Import.Mesh.Materials.Add(ReadMaterial(Import, Source, Name));
    }
    Import.Mesh.Materials.Add(FMeshMaterial());
}

FMeshMaterial LGltfReaderLibrary::ReadMaterial(FGltfImport& Import, const cgltf_material& Source, FStringView Name)
{
    FMeshMaterial Material;
    if (Source.alpha_mode == cgltf_alpha_mode_mask)
    {
        Material.AlphaCutoff = Source.alpha_cutoff;
    }
    else if (Source.alpha_mode == cgltf_alpha_mode_blend)
    {
        // An even alpha is glass. One from an image is mostly leaves or hair, which cut out look better than see-through
        const float Opacity = Source.has_pbr_metallic_roughness ? Source.pbr_metallic_roughness.base_color_factor[3] : 1.0f;
        if (Opacity < 1.0f)
        {
            Material.Kind = EMaterialKind::Glass;
        }
        else
        {
            Material.AlphaCutoff = 0.5f;
            Import.Mesh.Warnings.AddUnique(FString::Format(
                "The material '{}' takes its alpha from an image, so it draws as cut out where that is below half.", Name));
        }
    }
    if (Source.has_pbr_metallic_roughness)
    {
        const cgltf_pbr_metallic_roughness& Pbr = Source.pbr_metallic_roughness;
        Material.BaseColor = FLinearColor(
            Pbr.base_color_factor[0], Pbr.base_color_factor[1], Pbr.base_color_factor[2], Pbr.base_color_factor[3]);
        Material.Metallic = Pbr.metallic_factor;
        Material.Roughness = Pbr.roughness_factor;

        // The image's own cutoff, as the base color's alpha scales the image's
        const bool bCutOut = Material.AlphaCutoff > 0.0f && Material.BaseColor.A > 0.0f;
        const float ImageCutoff = bCutOut ? LMathLibrary::Min(Material.AlphaCutoff / Material.BaseColor.A, 1.0f) : 0.0f;
        Material.BaseColorImage = AddImage(Import, Pbr.base_color_texture, true, ImageCutoff, Name);
        Material.MetalRoughImage = AddImage(Import, Pbr.metallic_roughness_texture, false, 0.0f, Name);
    }
    Material.NormalImage = AddImage(Import, Source.normal_texture, false, 0.0f, Name);
    Material.NormalScale = Source.normal_texture.scale;
    Material.OcclusionImage = AddImage(Import, Source.occlusion_texture, false, 0.0f, Name);
    Material.OcclusionStrength = Source.occlusion_texture.scale;
    Material.EmissiveImage = AddImage(Import, Source.emissive_texture, true, 0.0f, Name);
    Import.bTangents = Import.bTangents || Material.NormalImage >= 0;
    const float Strength =
        (Source.has_emissive_strength ? Source.emissive_strength.emissive_strength : 1.0f) * LumensPerWatt;
    Material.Emissive = FLinearColor(Source.emissive_factor[0] * Strength, Source.emissive_factor[1] * Strength,
        Source.emissive_factor[2] * Strength, 0.0f);
    Material.Sides = Source.double_sided != 0 ? EMaterialSides::Both : EMaterialSides::Front;
    if (Source.extras.data != nullptr && !ReadCells(Source.extras.data, Material))
    {
        Import.Mesh.Warnings.AddUnique(FString::Format(
            "The material '{}' has Cells that are not two whole numbers from 1 to 256, so they are ignored.", Name));
    }
    if (Source.extras.data != nullptr && !ReadWind(Source.extras.data, Material.Wind))
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The material '{}' has a WindBend, WindSwings or WindFlutter that is not a "
                                                       "number from 0 on, or a WindHeldAt that is not Ground or Top, so the "
                                                       "wind does not move it.", Name));
    }
    Material.bClothHeld = Source.extras.data != nullptr && GetTopText(Source.extras.data, "ClothHeld").ToBool().Get(false);
    if (Source.extras.data != nullptr && GetTopText(Source.extras.data, "BackAlike").ToBool().Get(false))
    {
        Material.Sides = EMaterialSides::Alike;
    }
    WarnIgnoredFeatures(Import, Source);
    return Material;
}

void LGltfReaderLibrary::WarnIgnoredFeatures(FGltfImport& Import, const cgltf_material& Source)
{
    // A feature the engine does not draw
    struct FFeature final
    {
        /** True when the material uses it */
        bool bUsed = false;

        /** Its name in warnings */
        FStringView Name;
    };
    const FFeature Features[] = {
        {Source.has_pbr_specular_glossiness != 0, "specular-glossiness"},
        {Source.has_clearcoat != 0, "clearcoat"},
        {Source.has_transmission != 0, "transmission"},
        {Source.has_volume != 0, "volume"},
        {Source.has_specular != 0, "specular"},
        {Source.has_sheen != 0, "sheen"},
        {Source.has_iridescence != 0, "iridescence"},
        {Source.has_diffuse_transmission != 0, "diffuse transmission"},
        {Source.has_anisotropy != 0, "anisotropy"},
        {Source.has_dispersion != 0, "dispersion"},
        {Source.unlit != 0, "unlit"},
    };
    for (const FFeature& Feature : Features)
    {
        if (Feature.bUsed)
        {
            Import.Mesh.Warnings.AddUnique(FString::Format("Material feature ignored: {}.", Feature.Name));
        }
    }
}

int32 LGltfReaderLibrary::AddImage(
    FGltfImport& Import, const cgltf_texture_view& View, bool bSrgb, float Cutoff, FStringView Name)
{
    if (View.texture == nullptr)
    {
        return -1;
    }
    if (View.texture->image == nullptr)
    {
        Import.Mesh.Warnings.AddUnique(
            FString::Format("The material '{}' has an image that is neither PNG nor JPEG, which is left out.", Name));
        return -1;
    }
    if (View.texcoord != 0)
    {
        Import.Mesh.Warnings.AddUnique("Material feature ignored: second texture coordinates.");
    }
    if (View.has_transform != 0)
    {
        Import.Mesh.Warnings.AddUnique("Material feature ignored: texture transforms.");
    }
    const int32 FileImage = static_cast<int32>(cgltf_image_index(Import.Data, View.texture->image));
    FMeshImage Image;
    Image.FileImage = FileImage;
    Image.bSrgb = bSrgb;
    Image.Cutoff = Cutoff;
    return Import.Mesh.Images.AddUnique(Image);
}

bool LGltfReaderLibrary::ReadCells(FStringView Extras, FMeshMaterial& Material)
{
    const int32 Value = FindTopKey(Extras, "Cells");
    if (Value < 0)
    {
        return true;
    }

    // Its value is [Columns, Rows]
    FStringView Rest = Extras.RightChop(Value);
    int32 Counts[2] = {};
    for (int32 Index = 0; Index < 2; ++Index)
    {
        Rest = Rest.TrimStart();
        if (Rest.IsEmpty() || Rest[0] != (Index == 0 ? '[' : ','))
        {
            return false;
        }
        Rest = Rest.RightChop(1).TrimStart();
        int32 Digits = 0;
        while (Digits < Rest.Len() && LCharLibrary::IsDigit(Rest[Digits]))
        {
            ++Digits;
        }
        const TOptional<int64> Count = Rest.Left(Digits).ToInt64();
        if (!Count.IsSet() || Count.GetValue() < 1 || Count.GetValue() > 256)
        {
            return false;
        }
        Counts[Index] = static_cast<int32>(Count.GetValue());
        Rest = Rest.RightChop(Digits);
    }
    Rest = Rest.TrimStart();
    if (Rest.IsEmpty() || Rest[0] != ']')
    {
        return false;
    }
    Material.CellColumns = Counts[0];
    Material.CellRows = Counts[1];
    return true;
}

bool LGltfReaderLibrary::ReadWind(FStringView Extras, FWindSway& Wind)
{
    // A key, and the value that it sets
    struct FNumber final
    {
        /** Its name */
        FStringView Key;

        /** What it sets */
        float* Value = nullptr;
    };
    FWindSway Read;
    const FNumber Numbers[] = {{"WindBend", &Read.Bend}, {"WindSwings", &Read.Swings}, {"WindFlutter", &Read.Flutter}};
    for (const FNumber& Number : Numbers)
    {
        if (const FStringView Text = GetTopText(Extras, Number.Key); !Text.IsEmpty())
        {
            *Number.Value = Text.ToFloat().Get(-1.0f);
            if (!(*Number.Value >= 0.0f))
            {
                return false;
            }
        }
    }
    if (const FStringView Text = GetTopText(Extras, "WindHeldAt"); !Text.IsEmpty())
    {
        if (Text != "Ground" && Text != "Top")
        {
            return false;
        }
        Read.HeldAt = Text == "Top" ? EWindHold::Top : EWindHold::Ground;
    }
    Wind = Read;
    return true;
}

FStringView LGltfReaderLibrary::GetTopText(FStringView Json, FStringView Key)
{
    const int32 Start = FindTopKey(Json, Key);
    if (Start < 0)
    {
        return {};
    }
    const FStringView Rest = Json.RightChop(Start).TrimStart();
    const bool bQuoted = !Rest.IsEmpty() && Rest[0] == '"';
    const int32 First = bQuoted ? 1 : 0;
    int32 End = First;
    while (End < Rest.Len() && (bQuoted ? Rest[End] != '"' : Rest[End] != ',' && Rest[End] != '}'))
    {
        ++End;
    }
    return Rest.Mid(First, End - First).TrimStartAndEnd();
}

int32 LGltfReaderLibrary::FindTopKey(FStringView Json, FStringView Key)
{
    // Only the object's own key counts, not the same text in a string value or a nested object
    int32 Depth = 0;
    for (int32 At = 0; At < Json.Len(); ++At)
    {
        const char Character = Json[At];
        if (Character == '{' || Character == '[')
        {
            ++Depth;
        }
        else if (Character == '}' || Character == ']')
        {
            --Depth;
        }
        else if (Character == '"')
        {
            const int32 Start = At + 1;
            for (At = Start; At < Json.Len() && Json[At] != '"'; ++At)
            {
                At += Json[At] == '\\' ? 1 : 0;
            }
            if (At >= Json.Len())
            {
                return -1;
            }
            const FStringView After = Json.RightChop(At + 1).TrimStart();
            if (Depth == 1 && Json.Mid(Start, At - Start) == Key && !After.IsEmpty() && After[0] == ':')
            {
                return Json.Len() - After.Len() + 1;
            }
        }
    }
    return -1;
}

TResult<FImage> LGltfReaderLibrary::ReadImage(const cgltf_image& Image, FStringView Directory)
{
    if (Image.buffer_view != nullptr)
    {
        const uint8* const Bytes = static_cast<const uint8*>(cgltf_buffer_view_data(Image.buffer_view));
        if (Bytes == nullptr)
        {
            return MakeError("its data is missing.");
        }
        const FStringView Name = Image.name != nullptr ? FStringView(Image.name) : FStringView("image");
        return LImageFileLibrary::Decode(TArrayView<const uint8>(Bytes, static_cast<int32>(Image.buffer_view->size)), Name);
    }
    if (Image.uri == nullptr || FStringView(Image.uri).StartsWith("data:"))
    {
        return MakeError("it is stored as text inside the model, which is not read. Export images as separate files or "
                         "into a .glb.");
    }

    // The file name may have escaped characters, such as %20 for a space
    TArray<char> FileName;
    for (const char Character : FStringView(Image.uri))
    {
        FileName.Add(Character);
    }
    FileName.Add('\0');
    cgltf_decode_uri(FileName.GetData());
    return LImageFileLibrary::Load(LPathLibrary::Combine(Directory, FStringView(FileName.GetData())));
}
