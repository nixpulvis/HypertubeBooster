#pragma once

#include "CoreMinimal.h"
#include "HypertubeRegulator.h"

/**
 * Loads game assets by path. If an update moved the asset, these log an error and return null.
 *
 * The assets are rooted because mostly default objects refer to them, and the garbage collector doesn't look at those.
 */
namespace HypertubeRegulatorAssets
{
template <typename T>
T* LoadAsset(const TCHAR* Path)
{
	T* Asset = LoadObject<T>(nullptr, Path);
	if (Asset == nullptr)
	{
		UE_LOG(LogHypertubeRegulator, Error, TEXT("Cannot load the game asset %s"), Path);
		return nullptr;
	}
	Asset->AddToRoot();
	return Asset;
}

/** T is the native parent class. The path must end in "_C". */
template <typename T>
UClass* LoadBlueprint(const TCHAR* Path)
{
	UClass* Class = LoadClass<T>(nullptr, Path);
	if (Class == nullptr)
	{
		UE_LOG(LogHypertubeRegulator, Error, TEXT("Cannot load the game class %s"), Path);
		return nullptr;
	}
	Class->AddToRoot();
	return Class;
}
}
