#pragma once

#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "HypertubeRegulatorSettings.h"
#include "HypertubeRegulatorRCO.generated.h"

class AHypertubeRegulator;

/**
 * Lets clients change a regulator's settings. Clients can only call the server through an object they own, and they don't own buildings.
 */
UCLASS()
class UHypertubeRegulatorRCO : public UFGRemoteCallObject
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(Server, Reliable)
	void Server_SetRegulatorSettings(AHypertubeRegulator* Regulator, const FHypertubeRegulatorSettings& NewSettings);

private:
	/** Unused, but the game only replicates objects with a replicated property. */
	UPROPERTY(Replicated)
	bool bForceNetField = false;
};
