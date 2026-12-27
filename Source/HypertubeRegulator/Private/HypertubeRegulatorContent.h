#pragma once

#include "CoreMinimal.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "Resources/FGBuildingDescriptor.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "HypertubeRegulatorContent.generated.h"

// The build menu entry, recipe and unlock, as C++ classes instead of Blueprint assets.
// The constructors run before game assets are available, so LoadContent fills in the rest on the default objects.

UCLASS()
class UHypertubeRegulatorDescriptor : public UFGBuildingDescriptor
{
	GENERATED_BODY()

public:
	UHypertubeRegulatorDescriptor();
	static void LoadContent();
};

UCLASS()
class UHypertubeRegulatorRecipe : public UFGRecipe
{
	GENERATED_BODY()

public:
	UHypertubeRegulatorRecipe();
	static void LoadContent();
};

UCLASS()
class UHypertubeRegulatorUnlock : public UFGUnlockRecipe
{
	GENERATED_BODY()

public:
	UHypertubeRegulatorUnlock();
};

UCLASS()
class UHypertubeRegulatorGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()

public:
	UHypertubeRegulatorGameInstanceModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

private:
	void AddToHypertubeMilestone();
};

/** Unlocks the regulator in saves that already completed the hypertube milestone. */
UCLASS()
class UHypertubeRegulatorGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()

public:
	UHypertubeRegulatorGameWorldModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

private:
	void UnlockIfMilestoneIsComplete();
};
