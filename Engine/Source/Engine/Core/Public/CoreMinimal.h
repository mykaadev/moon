#pragma once

// The types most engine and game code uses. Include this instead of listing each header

#include "CoreTypes.h"

#include "Containers/TArray.h"
#include "Containers/TArrayView.h"
#include "Containers/TMap.h"
#include "Containers/TSet.h"
#include "Containers/TStaticArray.h"

#include "Strings/FString.h"
#include "Strings/FStringView.h"
#include "Strings/FText.h"
#include "Strings/Library/FChar.h"

#include "Templates/TFunction.h"
#include "Templates/TOptional.h"
#include "Templates/TSharedPtr.h"
#include "Templates/TUniquePtr.h"
#include "Templates/Utility.h"

#include "Misc/FGuid.h"
#include "Misc/Library/FCheck.h"
#include "Misc/TResult.h"

#include "Logging/Library/FLog.h"
#include "Profiling/Library/FTrace.h"
#include "Profiling/MTraceScope.h"

#include "Reflection/PropertyMarkers.h"

#include "Threading/MMutex.h"
#include "Threading/TAtomic.h"

#include "Math/FColor.h"
#include "Math/FDoubleVector.h"
#include "Math/FPlane.h"
#include "Math/FQuat.h"
#include "Math/FRotator.h"
#include "Math/FTransform.h"
#include "Math/FVector.h"
#include "Math/FVector2.h"
#include "Math/Library/FMath.h"
#include "Math/MRandomStream.h"
