#include "Conditions/Types/FConditionRun.h"

const FNamedValue* FConditionRun::FindValue(FStringView Name) const
{
    for (const FNamedValue& Value : Values)
    {
        if (Value.Name == Name)
        {
            return &Value;
        }
    }
    return nullptr;
}
