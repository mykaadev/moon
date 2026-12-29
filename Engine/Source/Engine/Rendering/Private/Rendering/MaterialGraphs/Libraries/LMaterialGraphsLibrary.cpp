#include "Rendering/MaterialGraphs/Libraries/LMaterialGraphsLibrary.h"

#include "Assets/Materials/Types/FMaterial.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LStaticMeshesLibrary.h"
#include "Rendering/MaterialGraphs/Objects/MSceneValuePlaces.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/MaterialGraphs/Types/MaterialNodes.h"

const FMaterialValue* LMaterialGraphsLibrary::FindValue(const FMaterialSlot& Slot, TArrayView<const FMaterialValue> Values)
{
    if (Slot.Value.Name.IsEmpty())
    {
        return nullptr;
    }
    for (const FMaterialValue& Value : Values)
    {
        if (Value.Name == Slot.Value.Name && Value.Kind == Slot.Value.Kind)
        {
            return &Value;
        }
    }
    return nullptr;
}

FAssetId LMaterialGraphsLibrary::GetImage(const FMaterialSlot& Slot, TArrayView<const FMaterialValue> Values)
{
    const FMaterialValue* const Own = FindValue(Slot, Values);
    return Own != nullptr ? Own->Image : Slot.Value.Image;
}

TArray<float> LMaterialGraphsLibrary::MakeNumbers(const FMaterialCode& Code, TArrayView<const FMaterialValue> Values,
    MSceneValuePlaces& ScenePlaces, const FFindAssetTexture& FindAssetTexture, TArray<TSharedPtr<ATextureAsset>>& OutTextures)
{
    TArray<float> Numbers = Code.Numbers;
    for (const FMaterialSlot& Slot : Code.Slots)
    {
        if (!Slot.SceneValue.IsEmpty())
        {
            Numbers[Slot.Place] = static_cast<float>(ScenePlaces.FindOrAdd(Slot.SceneValue));
            continue;
        }
        if (Slot.Value.Kind == EMaterialValueKind::Image)
        {
            Numbers[Slot.Place] = static_cast<float>(
                LStaticMeshesLibrary::GetAssetTexture(GetImage(Slot, Values), Slot.Read, FindAssetTexture, OutTextures));
            continue;
        }
        const FMaterialValue* const Own = FindValue(Slot, Values);
        if (Own != nullptr && Slot.Value.Kind == EMaterialValueKind::Number)
        {
            Numbers[Slot.Place] = Own->Number;
        }
        else if (Own != nullptr)
        {
            const FLinearColor Color = FLinearColor::FromColor(Own->Color);
            Numbers[Slot.Place] = Color.R;
            Numbers[Slot.Place + 1] = Color.G;
            Numbers[Slot.Place + 2] = Color.B;
        }
    }
    return Numbers;
}

TArray<FMaterialValue> LMaterialGraphsLibrary::GetValues(const FMaterialCode& Code, TArrayView<const FMaterialValue> Values)
{
    TArray<FMaterialValue> Named;
    for (const FMaterialSlot& Slot : Code.Slots)
    {
        const bool bKnown = Named.ContainsByPredicate([&Slot](const FMaterialValue& Each) { return Each.Name == Slot.Value.Name; });
        if (!Slot.Value.Name.IsEmpty() && !bKnown)
        {
            const FMaterialValue* const Own = FindValue(Slot, Values);
            Named.Add(Own != nullptr ? *Own : Slot.Value);
        }
    }
    return Named;
}

FMaterialGraph LMaterialGraphsLibrary::MakeGraph(const FMaterial& Material)
{
    // The images at the left, the values under each, and what joins them in the middle
    static constexpr float Middle = 260.0f;
    static constexpr float Right = 480.0f;
    static constexpr float Row = 180.0f;
    static constexpr FStringView Surface = "Surface";
    FMaterialGraph Graph;
    float Down = 0.0f;
    const auto AddNode = [&Graph](FStringView Id, FVector2 Place, const auto& Value)
    {
        FMaterialGraphNode& Node = Graph.Nodes.Emplace();
        Node.Id = FString(Id);
        Node.Place = Place;
        Node.Value = Value;
    };
    const auto AddLink = [&Graph](FStringView From, FStringView Out, FStringView To, FStringView In)
    {
        FGraphLink& Link = Graph.Links.Emplace();
        Link.Id = FString::Format("{}{}To{}{}", From, Out, To, In);
        Link.From = FString(From);
        Link.Out = FString(Out);
        Link.To = FString(To);
        Link.In = FString(In);
    };
    const auto AddColor = [&](FStringView Name, FColor Color)
    {
        FMaterialColorNode Node;
        Node.Name = FString(Name);
        Node.Value = Color;
        AddNode(Name, FVector2(0.0f, Down), Node);
        Down += Row;
    };
    const auto AddNumber = [&](FStringView Name, float Number)
    {
        FMaterialNumberNode Node;
        Node.Name = FString(Name);
        Node.Value = Number;
        AddNode(Name, FVector2(0.0f, Down), Node);
        Down += Row;
    };
    const auto AddImage = [&](FStringView Name, FAssetId Image, bool bNumbers)
    {
        FMaterialImageNode Node;
        Node.Name = FString(Name);
        Node.Image = Image;
        Node.bNumbers = bNumbers;
        Node.Tiling = Material.Tiling;
        AddNode(Name, FVector2(0.0f, Down), Node);
        Down += Row * 1.5f;
    };

    // Value fills In of the surface, times Channel of Image when there is one
    const auto Join = [&](FStringView Value, FStringView Out, FStringView Image, FStringView Channel, FStringView In)
    {
        if (Image.IsEmpty())
        {
            AddLink(Value, Out, Surface, In);
            return;
        }
        const FString Times = FString::Format("{}Times", In);
        AddNode(Times, FVector2(Middle, Graph.Nodes.Last().Place.Y), FMaterialMultiplyNode());
        AddLink(Image, Channel, Times, "First");
        AddLink(Value, Out, Times, "Second");
        AddLink(Times, "Result", Surface, In);
    };
    const FStringView ColorMap = Material.ColorMap.IsValid() ? FStringView("Color Map") : FStringView();
    const FStringView OrmMap = Material.OrmMap.IsValid() ? FStringView("ORM Map") : FStringView();
    FMaterialSurfaceNode Look;
    Look.bGlass = Material.Kind == EMaterialKind::Glass;
    AddNode(Surface, FVector2(Right, 0.0f), Look);
    if (!ColorMap.IsEmpty())
    {
        AddImage(ColorMap, Material.ColorMap, false);
    }
    AddColor("Color", Material.Color);
    Join("Color", "Color", ColorMap, "Color", "Color");
    if (!OrmMap.IsEmpty())
    {
        AddImage(OrmMap, Material.OrmMap, true);
        AddLink(OrmMap, "Red", Surface, "Occlusion");
    }
    AddNumber("Metallic", Material.Metallic);
    Join("Metallic", "Number", OrmMap, "Blue", "Metallic");
    AddNumber("Roughness", Material.Roughness);
    Join("Roughness", "Number", OrmMap, "Green", "Roughness");
    if (Material.NormalMap.IsValid())
    {
        FMaterialNormalImageNode Bumps;
        Bumps.Name = "Normal Map";
        Bumps.Image = Material.NormalMap;
        Bumps.Strength = Material.NormalStrength;
        Bumps.Tiling = Material.Tiling;
        AddNode(Bumps.Name, FVector2(0.0f, Down), Bumps);
        AddLink(Bumps.Name, "Normal", Surface, "Normal");
        Down += Row * 1.5f;
    }
    if (Look.bGlass)
    {
        AddNumber("Opacity", Material.Opacity);
        Join("Opacity", "Number", ColorMap, "Alpha", "Opacity");
    }
    else if (Material.bCutOut && !ColorMap.IsEmpty())
    {
        AddLink(ColorMap, "Alpha", Surface, "Opacity");
    }
    if (Material.EmissiveStrength > 0.0f)
    {
        AddColor("Glow", Material.Emissive);
        AddLink("Glow", "Color", Surface, "Glow");
        AddNumber("Glow Strength", Material.EmissiveStrength);
        AddLink("Glow Strength", "Number", Surface, "GlowStrength");
    }
    return Graph;
}
