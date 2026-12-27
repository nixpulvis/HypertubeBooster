#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGPipeHyperAttachmentHologram.h"
#include "HypertubeRegulatorHologram.generated.h"

class UFGPipeConnectionComponentBase;

/**
 * The build gun preview of a regulator.
 *
 * The parent class only places it along a tube. This also lets it snap directly to an entrance, a junction or another regulator,
 * shortening any tube that is there. Pointing at a building that already has a row of regulators snaps to the end of the row.
 *
 * A "snap end" is the connection of the existing building.
 */
UCLASS()
class AHypertubeRegulatorHologram : public AFGPipeHyperAttachmentHologram
{
	GENERATED_BODY()

public:
	AHypertubeRegulatorHologram();

	virtual bool IsValidHitActor(AActor* hitActor) const override;
	virtual bool TrySnapToActor(const FHitResult& hitResult) override;
	virtual bool DoMultiStepPlacement(bool isInputFromARelease) override;
	virtual void GetIgnoredClearanceActors(TSet<AActor*>& ignoredActors) const override;
	virtual void ConfigureComponents(AFGBuildable* inBuildable) const override;

protected:
	virtual void CheckValidPlacement() override;

private:
	/** Returns null if the parent class placed the preview. */
	UFGPipeConnectionComponentBase* GetSnapEnd() const;

	/** Shows the insulator only if the regulator needs a power line. */
	void UpdateHousing();
};
