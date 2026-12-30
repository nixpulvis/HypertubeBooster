#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildablePipeHyperBooster.h"
#include "FGFactoryClipboard.h"
#include "HypertubeRegulatorSettings.h"
#include "HypertubeRegulator.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogHypertubeRegulator, Log, All);

class UAkAudioEvent;
class UBoxComponent;
class UFGColoredInstanceMeshProxy;
class UFGPowerConnectionComponent;
class UStaticMeshComponent;

UCLASS()
class HYPERTUBEREGULATOR_API UHypertubeRegulatorClipboard : public UFGFactoryClipboardSettings
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FHypertubeRegulatorSettings Settings;
};

/**
 * The Hypertube Regulator, a building that changes the speed of players riding through it.
 *
 * Don't rename this class, because save games contain its name.
 *
 * The parent class is in the game but unused. It provides the ride from one end to the other, and the power use.
 *
 * Without power, a regulator is just a piece of tube. On an entrance, or in a row that starts at one, it is powered through the entrance
 * and needs no power line.
 *
 * The server replicates the settings, and every machine simulates the ride.
 */
UCLASS()
class HYPERTUBEREGULATOR_API AHypertubeRegulator : public AFGBuildablePipeHyperBooster
{
	GENERATED_BODY()

public:
	/** Also the length of the model, in centimeters, so regulators in a row have no gaps. */
	static constexpr float Length = 152.0f;

	AHypertubeRegulator();

	/** Loads the meshes. Call once, before a world loads. */
	static void LoadContent();

	/**
	 * Returns the speed after this regulator in cm/s, which is unchanged without power. EnteredThrough is the connection where the player
	 * comes in.
	 *
	 * Other mods find this function by name, so don't rename it.
	 */
	UFUNCTION(BlueprintPure, Category = "Hypertube Regulator")
	float GetExitSpeed(float EntrySpeed, const UFGPipeConnectionComponentBase* EnteredThrough) const;

	const FHypertubeRegulatorSettings& GetSettings() const { return Settings; }

	/** Server only. Out of range values are clamped. */
	void SetSettings(const FHypertubeRegulatorSettings& NewSettings);

	/** Returns the direction that leads away from the entrance. Unset if there is no entrance, or one at each end. */
	TOptional<EHypertubeRegulatorDirection> GetEnteringDirection() const;

	/**
	 * Sets the defaults, which are different on an entrance. Does nothing if the player changed the settings. The build gun calls this on
	 * the server.
	 */
	void SelectDefaultSettings();

	/** Does the same for a whole row of touching regulators, after an entrance is built at this end of it. */
	static void SelectDefaultSettingsInRow(UFGPipeConnectionComponentBase* End);

	/** Changes the settings from any machine, through the server if necessary. */
	void RequestSettings(AFGPlayerController* Player, const FHypertubeRegulatorSettings& NewSettings);

	bool IsPoweredByEntrance() const { return EntrancePower.IsValid(); }

	/**
	 * Updates the length, power source and model to match the neighbors. Called on a timer, because the game doesn't tell buildings when
	 * their tube connections change.
	 */
	void AdaptToNeighbors();

	/**
	 * Returns how far a building's model extends past its connection, in centimeters.
	 *
	 * The connections of entrances, junctions and branches are inside their models. A tube hides that, but a regulator is solid up to its
	 * ends and must leave space. End can also be on a preview.
	 */
	static float GetModelDepth(const UClass* BuildingClass, const UFGPipeConnectionComponentBase* End);

	/** Returns the distance from a neighbor's connection to the far end of a regulator built there, in centimeters. */
	static float GetBuildLength(const UFGPipeConnectionComponentBase* Neighbor);

	/** Follows a row of touching regulators from this end. Returns the last end of the row, or End itself if there is none. */
	static UFGPipeConnectionComponentBase* GetEndOfRow(UFGPipeConnectionComponentBase* End);

	/**
	 * Returns the power connection of the entrance that a building touching Neighbor would use, or null. Neighbor can be on the entrance
	 * itself, or on a regulator in a row that starts there.
	 */
	static UFGPowerConnectionComponent* FindEntrancePower(const UFGPipeConnectionComponentBase* Neighbor);

	/** Shows the preview with or without an insulator. */
	static void SetPreviewHousing(const AActor* Preview, bool bPowerLine);

	/** Called by the window. Local only. */
	void OnWindowClosed();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual float GetProducingPowerConsumptionBase() const override;
	virtual void OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual void Dismantle_Implementation() override;
	virtual void GetDismantleRefund_Implementation(TArray<FInventoryStack>& out_refund, bool noBuildCostEnabled) const override;

	virtual bool CanUseFactoryClipboard_Implementation() override;
	virtual TSubclassOf<UObject> GetClipboardMappingClass_Implementation() override;
	virtual UFGFactoryClipboardSettings* CopySettings_Implementation() override;
	virtual bool PasteSettings_Implementation(UFGFactoryClipboardSettings* factoryClipboard, AFGPlayerController* player) override;

	virtual EPipeHyperEnterResult OnPipeEnterReal(AFGCharacterPlayer* charPlayer, UFGPipeConnectionComponentBase* connectionEnteredThrough,
		FFGDynamicStruct& outPipeData, const FFGDynamicStruct& predictionPipeData) override;
	virtual void OnPipeMoveStep(AFGCharacterPlayer* charPlayer, const FFGDynamicStruct& pipeData, float stepLength,
		const FPlayerPipeHyperData& pipeTravelData, float& pipeVelocityReal, float& pipeTempMinSpeed) override;
	virtual void OnPipeExitReal(AFGCharacterPlayer* charPlayer, FFGDynamicStruct& pipeData) override;

private:
	/** Returns the distance from the center to where this end meets its neighbor. */
	float FindReach(const UFGPipeConnectionComponentBase* End) const;

	/** Moves the ends to these distances from the center. */
	void SetReach(float NewReach0, float NewReach1);

	/** Finds the entrance that powers this regulator, if any, and updates the connection and model. */
	void UpdatePowerSource();

	/**
	 * Connects to the circuit of EntrancePower, or disconnects from the last one if it is null. A hidden connection is one without a
	 * visible power line. The game saves it.
	 */
	void UpdateHiddenConnection();

	/** Uses the entrance mesh, which has an insulator, or a clamp without one. */
	static void SetHousing(UStaticMeshComponent* Housing, bool bPowerLine);

	/** Changes a player's velocity once per trip. It is in cm/s, and negative in the blue direction. */
	void Regulate(AFGCharacterPlayer* Player, float& Velocity);

	float GetExitSpeedInDirection(float EntrySpeed, EHypertubeRegulatorDirection Direction) const;

	void LoadWhoosh();

	void PlayWhoosh(AFGCharacterPlayer* Player) const;

	/**
	 * Connects open ends to whatever touches them, so players don't fall out. The build gun usually does this, but it misses some cases.
	 */
	void ConnectOpenEnds();

	/** Does nothing before LoadContent. */
	void SetMeshes();

	UPROPERTY(SaveGame, Replicated)
	FHypertubeRegulatorSettings Settings;

	UPROPERTY(VisibleAnywhere, Category = "Hypertube Regulator")
	TObjectPtr<UFGPowerConnectionComponent> PowerInput;

	UPROPERTY(VisibleAnywhere, Category = "Hypertube Regulator")
	TObjectPtr<UBoxComponent> HousingCollisionBox;

	UPROPERTY(VisibleAnywhere, Category = "Hypertube Regulator")
	TObjectPtr<UBoxComponent> TubeCollisionBox;

	/** The solid part in the middle. */
	UPROPERTY(VisibleAnywhere, Category = "Hypertube Regulator")
	TObjectPtr<UFGColoredInstanceMeshProxy> HousingMesh;

	/** One at each end. */
	UPROPERTY(VisibleAnywhere, Category = "Hypertube Regulator")
	TArray<TObjectPtr<UFGColoredInstanceMeshProxy>> TubeSections;

	/** Distance from the center to each end, in centimeters. */
	float Reach0 = 0.0f;
	float Reach1 = 0.0f;

	/** The entrance that powers this regulator, or null. */
	TWeakObjectPtr<UFGPowerConnectionComponent> EntrancePower;

	/** Null on a dedicated server. */
	UPROPERTY(Transient)
	TObjectPtr<UAkAudioEvent> WhooshSound;

	/** Players who entered but haven't had their speed changed yet. */
	TArray<TWeakObjectPtr<AFGCharacterPlayer>> PlayersToRegulate;

	double WindowCloseTime = -1.0;
};
