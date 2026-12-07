#pragma once

#include "Strings/FStringView.h"

// Facts about the build this code was compiled in
//
//     FLog::Info(LogGame, "Running the {} build.", FBuild::GetConfigurationName());
class FBuild final
{
public: // Functions
    FBuild() = delete;

    /** The build configuration's name: Debug, Development or Shipping */
    [[nodiscard]] static constexpr FStringView GetConfigurationName()
    {
#if ENGINE_BUILD_DEBUG
        return "Debug";
#elif ENGINE_BUILD_DEVELOPMENT
        return "Development";
#else
        return "Shipping";
#endif
    }
};
