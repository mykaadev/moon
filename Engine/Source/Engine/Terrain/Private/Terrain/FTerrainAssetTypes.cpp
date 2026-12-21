#include "Terrain/FTerrainAssetTypes.h"

#include "Assets/MAssetTypes.h"

void FTerrainAssetTypes::Register(MAssetTypes& AssetTypes)
{
    FAssetTypeDesc SculptDesc;
    SculptDesc.Name = Sculpt;
    SculptDesc.Label = "Terrain Sculpt";
    SculptDesc.Noun = "terrain sculpt";
    SculptDesc.Icon = EUIIcon::Map;
    SculptDesc.Hue = EUIHue::Green;
    SculptDesc.Tone = EUITone::Ok;
    SculptDesc.Summary = "what brushes changed on a terrain";
    SculptDesc.Order = 12;

    // An empty file is a sculpt that changes nothing yet
    SculptDesc.NewText = FStringView("");
    AssetTypes.Register(MoveTemp(SculptDesc));
}
