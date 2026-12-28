#include "Rendering/Libraries/LDetailRulesLibrary.h"
#include "Rendering/Registries/MDetailRulesRegistry.h"
#include "Rendering/Types/RenderingTypes.h"

#include <doctest/doctest.h>

TEST_CASE("A game takes over the detail of a kind of thing, and changes that of another")
{
    MDetailRulesRegistry Rules;
    LDetailRulesLibrary::RegisterRules(Rules);
    FDetailSubject Plant;
    Plant.bSways = true;
    CHECK(Rules.Pick(FDetailSubject()) == Rules.FindIndex(LDetailRulesLibrary::Default.GetTypeHash()));
    CHECK(Rules.Pick(Plant) == Rules.FindIndex(LDetailRulesLibrary::Foliage.GetTypeHash()));

    // Rules that come later win where they fit
    FDetailRules Cloth;
    Cloth.Name = "Cloth";
    Cloth.Fits = [](const FDetailSubject& Subject) { return Subject.bPosed; };
    Rules.Register(MoveTemp(Cloth));
    Plant.bPosed = true;
    CHECK(Rules.Pick(Plant) == 2);

    // What a view gets follows both the change and the rules' own answer to the view
    Rules.Change(LDetailRulesLibrary::Foliage, [](FDetailRules& Foliage) { Foliage.Values.Shadows.Error = 3.0f; });
    FSceneView View;
    CHECK(LDetailRulesLibrary::GetValues(Rules, View)[1].Shadows.Error == 1.0f);
    View.Wind = FRenderWind();
    CHECK(LDetailRulesLibrary::GetValues(Rules, View)[1].Shadows.Error == 3.0f);
}
