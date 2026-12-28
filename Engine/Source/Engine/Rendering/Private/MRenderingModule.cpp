#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Rendering/Libraries/LDetailRulesLibrary.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/MaterialGraphs/Libraries/LMaterialCookLibrary.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/Registries/MDetailRulesRegistry.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Types/FRenderSettings.h"
#include "World/Graphs/Libraries/LGraphKindsLibrary.h"

// The renderer, GPU assets and scene drawing, with its views, overlays and settings
class MRenderingModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.AddRegistry<MRenderViewRegistry>();
        Registries.AddRegistry<MPostProcessRegistry>();
        Registries.AddRegistry<MDetailRulesRegistry>();
        LDetailRulesLibrary::RegisterRules(Registries.GetRegistry<MDetailRulesRegistry>());
        LRenderViewsLibrary::RegisterViews(Registries);
        FAssetTypeDesc Graph;
        Graph.Icon = EUIIcon::Palette;
        Graph.Hue = EUIHue::Teal;
        Graph.Tone = EUITone::Accent;
        Graph.GetCookedFile = &LMaterialCookLibrary::GetFile;
        Graph.Cook = &LMaterialCookLibrary::Cook;
        LGraphKindsLibrary::Register<FMaterialGraph>(Registries, MoveTemp(Graph));
        static_cast<void>(Registries.GetRegistry<MSettingRegistry>().Register<FRenderSettings>());
    }
};

IMPLEMENT_MODULE(MRenderingModule)
