#include "Rendering/Registries/MDetailRulesRegistry.h"

void MDetailRulesRegistry::Change(FName Name, const TFunction<void(FDetailRules& Rules)>& Edit)
{
    const int32 Number = FindIndex(Name.GetTypeHash());
    ENGINE_CHECKF(Number != IndexNone, "There are no detail rules '{}' to change.", Name.GetText());
    Edit(EditDesc(Number));
}

int32 MDetailRulesRegistry::Pick(const FDetailSubject& Subject) const
{
    for (int32 Number = GetAll().Num() - 1; Number > 0; --Number)
    {
        if (const FDetailRules& Rules = GetAll()[Number]; Rules.Fits && Rules.Fits(Subject))
        {
            return Number;
        }
    }
    return 0;
}
