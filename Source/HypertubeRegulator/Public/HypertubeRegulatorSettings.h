#pragma once

#include "CoreMinimal.h"
#include "HypertubeRegulatorSettings.generated.h"

UENUM(BlueprintType)
enum class EHypertubeRegulatorMode : uint8
{
	/** Boosts slower players to the set speed. */
	AtLeast,
	/** Slows faster players to the set speed. */
	AtMost,
	/** Everyone leaves at the set speed. */
	Exactly,
	/** Multiplies the speed. */
	Multiplier,
};

/** The two directions through a regulator. Only the code uses these names. The window describes directions as the player sees them. */
enum class EHypertubeRegulatorDirection : uint8
{
	/** From connection 0 to connection 1. */
	Orange,
	/** From connection 1 to connection 0. */
	Blue,
};

/**
 * What happens to players going in one direction.
 *
 * A higher entry speed never gives a lower exit speed, so route planners can rely on that.
 */
USTRUCT(BlueprintType)
struct HYPERTUBEREGULATOR_API FHypertubeRegulatorRule
{
	GENERATED_BODY()

	/** A limit, so that a row of brakes can't bring players to a stop. */
	static constexpr float MinSpeedKmh = 20.0f;
	static constexpr float MaxSpeedKmh = 600.0f;
	static constexpr float MinMultiplier = 0.1f;
	static constexpr float MaxMultiplier = 10.0f;

	/** Converts km/h, which players see, to cm/s, which the game uses. */
	static constexpr float CmsPerKmh = 100000.0f / 3600.0f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Hypertube Regulator")
	EHypertubeRegulatorMode Mode = EHypertubeRegulatorMode::Multiplier;

	/** Used by every mode except Multiplier. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Hypertube Regulator")
	float SpeedKmh = 150.0f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Hypertube Regulator")
	float Multiplier = 2.0f;

	bool operator==(const FHypertubeRegulatorRule& Other) const
	{
		return Mode == Other.Mode && SpeedKmh == Other.SpeedKmh && Multiplier == Other.Multiplier;
	}

	/** Returns a copy with all values in range. */
	FHypertubeRegulatorRule GetSanitized() const;

	/** Takes and returns cm/s. */
	float GetExitSpeed(float EntrySpeed) const;
};

USTRUCT(BlueprintType)
struct HYPERTUBEREGULATOR_API FHypertubeRegulatorSettings
{
	GENERATED_BODY()

	/** If true, Orange applies to both directions. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Hypertube Regulator")
	bool bSameInBothDirections = true;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Hypertube Regulator")
	FHypertubeRegulatorRule Orange;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Hypertube Regulator")
	FHypertubeRegulatorRule Blue;

	bool operator==(const FHypertubeRegulatorSettings& Other) const
	{
		return bSameInBothDirections == Other.bSameInBothDirections && Orange == Other.Orange && Blue == Other.Blue;
	}

	const FHypertubeRegulatorRule& GetRule(EHypertubeRegulatorDirection Direction) const
	{
		return bSameInBothDirections || Direction == EHypertubeRegulatorDirection::Orange ? Orange : Blue;
	}

	/**
	 * The defaults on an entrance: a boost on the way in and a brake on the way out. Entering is the direction that leads away from the
	 * entrance.
	 */
	static FHypertubeRegulatorSettings MakeEntranceDefault(EHypertubeRegulatorDirection Entering);

	/**
	 * Returns a copy with all values in range. Use this on data from clients and saves.
	 *
	 * If both directions are the same, Blue becomes a copy of Orange, so splitting them doesn't change any speed.
	 */
	FHypertubeRegulatorSettings GetSanitized() const;
};
