#pragma once

// The types most engine and game code uses. Include this instead of listing each header

#include "Core/Types/CoreTypes.h"

#include "Core/Containers/Types/TArray.h"
#include "Core/Containers/Types/TArrayView.h"
#include "Core/Containers/Types/TMap.h"
#include "Core/Containers/Types/TSet.h"
#include "Core/Containers/Types/TStaticArray.h"

#include "Core/Strings/Libraries/LCharLibrary.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"
#include "Core/Strings/Types/FText.h"

#include "Core/Templates/Types/TFunction.h"
#include "Core/Templates/Types/TOptional.h"
#include "Core/Templates/Types/TSharedPtr.h"
#include "Core/Templates/Types/TUniquePtr.h"
#include "Core/Templates/Types/Utility.h"

#include "Core/Misc/Libraries/LCheckLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "Core/Misc/Types/TResult.h"

#include "Core/Logging/Libraries/LLogLibrary.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Core/Profiling/Objects/MTraceScope.h"

#include "Core/Reflection/Types/PropertyMarkers.h"

#include "Core/Threading/Objects/MMutex.h"
#include "Core/Threading/Types/TAtomic.h"

#include "Core/Math/Libraries/LMathLibrary.h"
#include "Core/Math/Types/FColor.h"
#include "Core/Math/Types/FDoubleVector.h"
#include "Core/Math/Types/FPlane.h"
#include "Core/Math/Types/FQuat.h"
#include "Core/Math/Types/FRandomStream.h"
#include "Core/Math/Types/FRotator.h"
#include "Core/Math/Types/FTransform.h"
#include "Core/Math/Types/FVector.h"
#include "Core/Math/Types/FVector2.h"
