#include "HypertubeRegulatorContent.h"

#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FGCategory.h"
#include "FGRecipeManager.h"
#include "FGSchematicManager.h"
#include "HypertubeRegulator.h"
#include "HypertubeRegulatorAssets.h"
#include "HypertubeRegulatorRCO.h"
#include "HypertubeJoin.h"
#include "HypertubeOtherPreviews.h"
#include "Modules/ModuleManager.h"

namespace
{
/** The Tier 4 milestone that unlocks hypertubes. */
TSubclassOf<UFGSchematic> LoadHypertubeMilestone()
{
	return HypertubeRegulatorAssets::LoadBlueprint<UFGSchematic>(
		TEXT("/Game/FactoryGame/Schematics/Progression/Schematic_4-4.Schematic_4-4_C"));
}

void AddIngredient(TArray<FItemAmount>& Ingredients, const TCHAR* ItemPath, int32 Amount)
{
	if (const TSubclassOf<UFGItemDescriptor> Item = HypertubeRegulatorAssets::LoadBlueprint<UFGItemDescriptor>(ItemPath))
	{
		Ingredients.Add(FItemAmount(Item, Amount));
	}
}
}

UHypertubeRegulatorDescriptor::UHypertubeRegulatorDescriptor()
{
	mBuildableClass = AHypertubeRegulator::StaticClass();
	// Sort after the game's own parts.
	mMenuPriority = 100.0f;
}

void UHypertubeRegulatorDescriptor::LoadContent()
{
	using namespace HypertubeRegulatorAssets;

	UHypertubeRegulatorDescriptor* Self = GetMutableDefault<UHypertubeRegulatorDescriptor>();
	Self->mCategory =
		LoadBlueprint<UFGCategory>(TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/BC_Vehicles.BC_Vehicles_C"));
	if (const TSubclassOf<UFGCategory> SubCategory = LoadBlueprint<UFGCategory>(
			TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/Sub_Transport/SC_HyperTubes.SC_HyperTubes_C")))
	{
		Self->mSubCategories = {SubCategory};
	}
	// Uses the entrance's icon for now.
	Self->mSmallIcon =
		LoadAsset<UTexture2D>(TEXT("/Game/FactoryGame/Buildable/Factory/PipeHyperStart/UI/HyperTubeStart_256.HyperTubeStart_256"));
	Self->mPersistentBigIcon =
		LoadAsset<UTexture2D>(TEXT("/Game/FactoryGame/Buildable/Factory/PipeHyperStart/UI/HyperTubeStart_512.HyperTubeStart_512"));
}

UHypertubeRegulatorRecipe::UHypertubeRegulatorRecipe()
{
	mProduct.Add(FItemAmount(UHypertubeRegulatorDescriptor::StaticClass(), 1));
	mProducedIn.Add(TSoftClassPtr<UObject>(FSoftObjectPath(TEXT("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C"))));
}

void UHypertubeRegulatorRecipe::LoadContent()
{
	UHypertubeRegulatorRecipe* Self = GetMutableDefault<UHypertubeRegulatorRecipe>();
	Self->mIngredients.Empty();
	AddIngredient(Self->mIngredients, TEXT("/Game/FactoryGame/Resource/Parts/CopperSheet/Desc_CopperSheet.Desc_CopperSheet_C"), 10);
	AddIngredient(Self->mIngredients, TEXT("/Game/FactoryGame/Resource/Parts/SteelPipe/Desc_SteelPipe.Desc_SteelPipe_C"), 10);
	AddIngredient(Self->mIngredients, TEXT("/Game/FactoryGame/Resource/Parts/Rotor/Desc_Rotor.Desc_Rotor_C"), 4);
}

UHypertubeRegulatorUnlock::UHypertubeRegulatorUnlock()
{
	mRecipes.Add(UHypertubeRegulatorRecipe::StaticClass());
}

UHypertubeRegulatorGameInstanceModule::UHypertubeRegulatorGameInstanceModule()
{
	bRootModule = true;
	RemoteCallObjects.Add(UHypertubeRegulatorRCO::StaticClass());
}

void UHypertubeRegulatorGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	// No world exists yet, so this runs before a save can create a regulator.
	if (Phase == ELifecyclePhase::CONSTRUCTION)
	{
		AHypertubeRegulator::LoadContent();
		HypertubeJoin::LoadContent();
		UHypertubeRegulatorDescriptor::LoadContent();
		UHypertubeRegulatorRecipe::LoadContent();
		AddToHypertubeMilestone();
		FHypertubeOtherPreviews::InstallHooks();
	}
	Super::DispatchLifecycleEvent(Phase);
}

void UHypertubeRegulatorGameInstanceModule::AddToHypertubeMilestone()
{
	if (const TSubclassOf<UFGSchematic> MilestoneClass = LoadHypertubeMilestone())
	{
		UFGSchematic* Milestone = MilestoneClass->GetDefaultObject<UFGSchematic>();
		Milestone->mUnlocks.Add(NewObject<UHypertubeRegulatorUnlock>(Milestone));
	}
}

UHypertubeRegulatorGameWorldModule::UHypertubeRegulatorGameWorldModule()
{
	bRootModule = true;
}

void UHypertubeRegulatorGameWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	Super::DispatchLifecycleEvent(Phase);
	if (Phase == ELifecyclePhase::POST_INITIALIZATION && GetWorld()->GetNetMode() != NM_Client)
	{
		UnlockIfMilestoneIsComplete();
	}
}

void UHypertubeRegulatorGameWorldModule::UnlockIfMilestoneIsComplete()
{
	// Milestones only give rewards when they are completed, so older saves need this.
	const TSubclassOf<UFGRecipe> Recipe = UHypertubeRegulatorRecipe::StaticClass();
	const TSubclassOf<UFGSchematic> Milestone = LoadHypertubeMilestone();
	AFGSchematicManager* SchematicManager = AFGSchematicManager::Get(GetWorld());
	AFGRecipeManager* RecipeManager = AFGRecipeManager::Get(GetWorld());
	if (Milestone != nullptr && SchematicManager != nullptr && RecipeManager != nullptr && SchematicManager->IsSchematicPurchased(Milestone)
		&& !RecipeManager->IsRecipeAvailable(Recipe))
	{
		RecipeManager->AddAvailableRecipe(Recipe);
	}
}

IMPLEMENT_MODULE(FDefaultModuleImpl, HypertubeRegulator)
