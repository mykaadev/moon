#include "TilesEditor/SetEditor/Objects/MTileSetEditor.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "TilesEditor/SetEditor/Libraries/LTileSetEditsLibrary.h"
#include "TilesEditor/SetEditor/Widgets/WTileSolidWidget.h"
#include "TilesEditor/TilesPanel/Libraries/LTilePaintingLibrary.h"
#include "TilesEditor/TilesPanel/Widgets/WTilePaletteWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"

MTileSetEditor::MTileSetEditor(IEditorContext& InEditor, FAssetId Asset) : MFileAssetEditor(InEditor, Data, Asset, "TileSet"), Editor(InEditor)
{
    Read();
}

TResult<void> MTileSetEditor::ReadText(const FString& Text)
{
    FTileSet Set;
    ENGINE_RETURN_IF_ERROR(LDataFilesLibrary::Read(LReflectionLibrary::GetStruct<FTileSet>(), &Set, Text, "The file"));
    Data.Set = MoveTemp(Set);
    return {};
}

TResult<FString> MTileSetEditor::WriteText(const FString& Before)
{
    return LDataFilesLibrary::Write(LReflectionLibrary::GetStruct<FTileSet>(), &Data.Set, Before);
}

void MTileSetEditor::DrawFile(FVector2 Size)
{
    const TSharedPtr<ATextureAsset> Texture = LTilePaintingLibrary::FindTexture(Editor, Data.Set);
    if (!Texture.IsValid())
    {
        Data.Columns = 0;
        LUILibrary::TextWrapped(Data.Set.Texture.IsValid() ? "The texture loads." : "Choose the Texture that has the tiles.", EUITone::Muted);
        return;
    }
    Data.Columns = static_cast<int32>(Data.Set.GetTileCount(Texture->GetSize()).X);

    // The fields stay at the side, also beside a picture that is less wide than there is room
    LUILibrary::BeginRegion("TileSet.Picture", Size);
    (void)WTilePaletteWidget::Draw("TileSet.Tiles", *Texture, Data.Set, Size, Data.Palette, true);
    LUILibrary::EndRegion();
}

void MTileSetEditor::DrawFileFields(WAssetFieldsWidget& Fields)
{
    FPropertyGridContext Context = Editor.MakeGridContext();
    Context.WholeStruct = &LReflectionLibrary::GetStruct<FTileSet>();
    Context.Whole = &Data.Set;
    const TArray<int32> Chosen = LTileSetEditsLibrary::GetChosen(Data);
    if (!Chosen.IsEmpty())
    {
        WTileSolidWidget::Draw(Data, Chosen);
        FTileInfo* const Tile = Chosen.Num() == 1 ? LTileSetEditsLibrary::FindTile(Data.Set, Chosen[0]) : nullptr;
        if (Tile != nullptr && Tile->Solid == ETileSolid::Outline)
        {
            // The corners by number, for a shape that no button has
            FPropertyGridContext OfTile = Context;
            OfTile.HiddenProperties = {"Tile", "Solid", "OneWay"};
            Data.bChanged |= Fields.Draw("Corners", LReflectionLibrary::GetStruct<FTileInfo>(), Tile, OfTile);
        }
    }
    Context.HiddenProperties.Add("Tiles");
    Data.bChanged |= Fields.Draw("Tile Set", LReflectionLibrary::GetStruct<FTileSet>(), &Data.Set, Context);
}
