#include "Rendering/Libraries/LDetailRulesLibrary.h"

#include "Rendering/Registries/MDetailRulesRegistry.h"
#include "Rendering/Types/RenderingTypes.h"

// A shadow that sways hides that its shape is simpler, so it may stray this many times as far
static constexpr float SwayingShadowError = 2.0f;

void LDetailRulesLibrary::RegisterRules(MDetailRulesRegistry& Rules)
{
    FDetailRules Usual;
    Usual.Name = Default;
    Rules.Register(MoveTemp(Usual));

    FDetailRules Plants;
    Plants.Name = Foliage;
    Plants.Fits = [](const FDetailSubject& Subject) { return Subject.bSways; };
    Plants.Values.Shadows.Error = SwayingShadowError;
    Plants.Adjust = [](const FSceneView& View, FDetailValues& Values)
    {
        // Without a wind it stands still like everything else
        if (!View.Wind.IsSet())
        {
            Values.Shadows.Error = 1.0f;
        }
    };
    Rules.Register(MoveTemp(Plants));
}

TArray<FDetailValues> LDetailRulesLibrary::GetValues(const MDetailRulesRegistry& Rules, const FSceneView& View)
{
    TArray<FDetailValues> All;
    All.Reserve(Rules.GetAll().Num());
    for (const FDetailRules& Each : Rules.GetAll())
    {
        FDetailValues Values = Each.Values;
        if (Each.Adjust)
        {
            Each.Adjust(View, Values);
        }
        All.Add(Values);
    }
    return All;
}
