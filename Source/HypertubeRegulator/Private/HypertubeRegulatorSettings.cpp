#include "HypertubeRegulatorSettings.h"

FHypertubeRegulatorRule FHypertubeRegulatorRule::GetSanitized() const
{
	const FHypertubeRegulatorRule Defaults;
	FHypertubeRegulatorRule Result = *this;
	if (Mode > EHypertubeRegulatorMode::Multiplier)
	{
		Result.Mode = Defaults.Mode;
	}
	// Clamp lets NaN through.
	Result.SpeedKmh = FMath::IsFinite(SpeedKmh) ? FMath::Clamp(SpeedKmh, MinSpeedKmh, MaxSpeedKmh) : Defaults.SpeedKmh;
	Result.Multiplier = FMath::IsFinite(Multiplier) ? FMath::Clamp(Multiplier, MinMultiplier, MaxMultiplier) : Defaults.Multiplier;
	return Result;
}

float FHypertubeRegulatorRule::GetExitSpeed(float EntrySpeed) const
{
	const float SetSpeed = SpeedKmh * CmsPerKmh;
	switch (Mode)
	{
	case EHypertubeRegulatorMode::AtLeast:
		return FMath::Max(EntrySpeed, SetSpeed);
	case EHypertubeRegulatorMode::AtMost:
		return FMath::Min(EntrySpeed, SetSpeed);
	case EHypertubeRegulatorMode::Exactly:
		return SetSpeed;
	default:
		break;
	}

	// Players already past a limit keep their speed.
	const float MultipliedSpeed = EntrySpeed * Multiplier;
	if (Multiplier < 1.0f)
	{
		return FMath::Min(EntrySpeed, FMath::Max(MultipliedSpeed, MinSpeedKmh * CmsPerKmh));
	}
	return FMath::Max(EntrySpeed, FMath::Min(MultipliedSpeed, MaxSpeedKmh * CmsPerKmh));
}

FHypertubeRegulatorSettings FHypertubeRegulatorSettings::MakeEntranceDefault(EHypertubeRegulatorDirection Entering)
{
	const FHypertubeRegulatorRule Boost;
	FHypertubeRegulatorRule Brake;
	Brake.Mode = EHypertubeRegulatorMode::AtMost;
	Brake.SpeedKmh = FHypertubeRegulatorRule::MinSpeedKmh;

	FHypertubeRegulatorSettings Result;
	Result.bSameInBothDirections = false;
	Result.Orange = Entering == EHypertubeRegulatorDirection::Orange ? Boost : Brake;
	Result.Blue = Entering == EHypertubeRegulatorDirection::Orange ? Brake : Boost;
	return Result;
}

FHypertubeRegulatorSettings FHypertubeRegulatorSettings::GetSanitized() const
{
	FHypertubeRegulatorSettings Result;
	Result.bSameInBothDirections = bSameInBothDirections;
	Result.Orange = Orange.GetSanitized();
	Result.Blue = bSameInBothDirections ? Result.Orange : Blue.GetSanitized();
	return Result;
}
