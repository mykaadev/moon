#include "LocalizationEditor/LocalizationPanel/Libraries/LTextPlacesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "Platform/Libraries/LCodeEditorLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "World/Objects/MWorld.h"

FTextPlaceView LTextPlacesLibrary::Describe(const FTextPlace& Place, const MAssetRegistry& Assets)
{
    FTextPlaceView View;
    View.Title = Place.Owner;
    if (!Place.Asset.IsValid())
    {
        // The code of the project, or a default that a type has there
        View.Detail = Place.Line > 0 ? FString::Format("line {}", Place.Line) : Place.Property;
        View.Button = Place.Line > 0 ? FString("Open Code") : FString();
        return View;
    }
    if (Place.Entity.IsValid())
    {
        View.Detail = FString::Format("{}, {}", Place.Name, Place.Property);
        View.Button = FString("Show Entity");
        return View;
    }
    if (Place.Property.IsEmpty())
    {
        View.Detail = FString::Format("widget, {}", Place.Name);
        View.Button = FString("Open Widget");
        return View;
    }
    const FAssetEntry* const Entry = Assets.FindAsset(Place.Asset);
    View.Detail = Place.Property;
    View.Button = Entry != nullptr ? FString("Open Asset") : FString();
    return View;
}

TResult<void> LTextPlacesLibrary::Open(FLocalizationPanelData& Data, IEditorContext& Editor, const FTextPlace& Place)
{
    Data.WantedScene = FAssetId();
    const MApplication& Application = Editor.GetApplication();
    if (!Place.Asset.IsValid())
    {
        if (Place.Line == 0)
        {
            return MakeError("{} is a default in the code of a type, which has no place to open.", Place.Property);
        }
        ENGINE_RETURN_IF_ERROR(LCodeEditorLibrary::OpenLine(Application.GetSubsystem<MSettingRegistry>(), Place.File, Place.Line));
        return {};
    }
    if (Place.Entity.IsValid())
    {
        const TResult<bool> Selected = Select(Editor, Place.Asset, Place.Entity);
        ENGINE_RETURN_IF_ERROR(Selected);
        if (*Selected)
        {
            return {};
        }
        Data.WantedScene = Place.Asset;
        Data.WantedEntity = Place.Entity;
        Data.bWantedAsked = false;
    }
    const TResult<FCommandResult> Opened =
        Editor.GetCommands().Run("asset.open", FCommandArguments().SetArgument("asset", Place.Asset.ToString()), EChangeSource::Editor);
    if (Opened.IsError())
    {
        Data.WantedScene = FAssetId();
        return Opened.GetError();
    }
    if (!Place.Entity.IsValid() && Place.Property.IsEmpty())
    {
        // The widget in the screen that opened
        ENGINE_RETURN_IF_ERROR(Editor.GetCommands().Run("asset.view",
            FCommandArguments().SetArgument("asset", Place.Asset.ToString()).SetArgument("part", Place.Name), EChangeSource::Editor));
    }
    Update(Data, Editor);
    return {};
}

void LTextPlacesLibrary::Update(FLocalizationPanelData& Data, IEditorContext& Editor)
{
    if (!Data.WantedScene.IsValid())
    {
        return;
    }
    const TResult<bool> Selected = Select(Editor, Data.WantedScene, Data.WantedEntity);
    if (Selected.IsError())
    {
        LUILibrary::Notify(EUINotify::Warning, Selected.GetError().Message);
    }
    if (Selected.IsError() || *Selected)
    {
        Data.WantedScene = FAssetId();
    }
}

TResult<bool> LTextPlacesLibrary::Select(IEditorContext& Editor, FAssetId Scene, FEntityId Entity)
{
    const TArray<MEditorDocument*> Documents = Editor.GetDocuments();
    const int32 Index = Documents.IndexOfByPredicate([Scene](const MEditorDocument* Document)
    {
        return Document->GetFile().GetAssetId() == Scene;
    });
    if (Index == IndexNone)
    {
        return false;
    }
    if (Index != Editor.GetActiveDocument())
    {
        if (Editor.IsPlaying())
        {
            return MakeError("Stop playing to open {}.", Documents[Index]->GetFile().GetName());
        }
        Editor.ActivateDocument(Index);
    }
    const FEntity Found = Editor.GetShownWorld().FindById(Entity);
    if (!Found.IsValid())
    {
        return MakeError("The entity is not in {} any more.", Documents[Index]->GetFile().GetName());
    }
    Editor.Select(Found);
    Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::Viewport);
    (void)Editor.RunCommand("view.focus");
    return true;
}
