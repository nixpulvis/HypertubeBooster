#include "HypertubeRegulatorHologram.h"

#include "Buildables/FGBuildablePipeHyper.h"
#include "Buildables/FGPipeHyperStart.h"
#include "Engine/HitResult.h"
#include "FGPipeConnectionComponent.h"
#include "HypertubeRegulator.h"
#include "HypertubeJoin.h"

namespace
{
/** Shortest piece of tube the parent class leaves next to a regulator, in centimeters. */
constexpr float KeptTubeLength = 100.0f;

/** Snap ends are free or have a tube, and belong to an entrance, a junction or a regulator. */
bool IsSnapEnd(const UFGPipeConnectionComponentBase* End)
{
	if (!IsValid(End))
	{
		return false;
	}
	const bool bEntrance = Cast<AFGPipeHyperStart>(End->GetOwner()) != nullptr;
	const bool bAttachment = Cast<AFGBuildablePipeHyperAttachment>(End->GetOwner()) != nullptr;
	return (bEntrance || bAttachment) && (End->GetConnection() == nullptr || HypertubeJoin::GetTubeAt(End) != nullptr);
}

/** Returns true if pointing at this location on a tube should snap to the building at the start of the tube. */
bool IsPointingAtTubeStart(const UFGPipeConnectionComponentBase* End, const FVector& Location)
{
	// The parent class can't place a regulator closer to the end of the tube than this.
	const float SnapDistance = AHypertubeRegulator::GetBuildLength(End) - AHypertubeRegulator::Length / 2.0f + KeptTubeLength;
	// The second check is for tubes that curve back past their own start.
	const FVector FromEnd = Location - End->GetConnectorLocation();
	const bool bNear = (FromEnd | End->GetConnectorNormal()) < SnapDistance && FromEnd.Size() < 2.0f * SnapDistance;
	// If the tube is too curved here, let the parent class place it somewhere else on the tube.
	return bNear && IsSnapEnd(End)
		&& HypertubeJoin::CanCut(End, AHypertubeRegulator::GetBuildLength(End)) == HypertubeJoin::ECutResult::Possible;
}

/** Returns the snap end the player points at, or null to leave placement to the parent class. */
UFGPipeConnectionComponentBase* FindSnapEnd(const FHitResult& Hit)
{
	if (Hit.GetActor() == nullptr)
	{
		return nullptr;
	}

	const bool bHitTube = Cast<AFGBuildablePipeHyper>(Hit.GetActor()) != nullptr;
	UFGPipeConnectionComponentBase* Nearest = nullptr;
	float NearestDistance = 0.0f;
	TInlineComponentArray<UFGPipeConnectionComponentBase*> HitEnds(Hit.GetActor());
	for (UFGPipeConnectionComponentBase* HitEnd : HitEnds)
	{
		UFGPipeConnectionComponentBase* End = bHitTube ? HitEnd->GetConnection() : AHypertubeRegulator::GetEndOfRow(HitEnd);
		if (End == nullptr || !(bHitTube ? IsPointingAtTubeStart(End, Hit.ImpactPoint) : IsSnapEnd(End)))
		{
			continue;
		}
		// Measure from the end that was hit, since the end of the row can be far away.
		const float Distance = (Hit.ImpactPoint - HitEnd->GetConnectorLocation()).Size();
		if (Nearest == nullptr || Distance < NearestDistance)
		{
			Nearest = End;
			NearestDistance = Distance;
		}
	}
	return Nearest;
}
}

AHypertubeRegulatorHologram::AHypertubeRegulatorHologram()
{
	// The length the parent class cuts out of the middle of a tube.
	mPipeSpliceLength = AHypertubeRegulator::Length;
}

UFGPipeConnectionComponentBase* AHypertubeRegulatorHologram::GetSnapEnd() const
{
	return IsSnapEnd(mSnappedConnectionComponent) ? mSnappedConnectionComponent.Get() : nullptr;
}

void AHypertubeRegulatorHologram::UpdateHousing()
{
	AHypertubeRegulator::SetPreviewHousing(this, AHypertubeRegulator::FindEntrancePower(GetSnapEnd()) == nullptr);
}

bool AHypertubeRegulatorHologram::IsValidHitActor(AActor* hitActor) const
{
	return Cast<AFGPipeHyperStart>(hitActor) != nullptr || Super::IsValidHitActor(hitActor);
}

bool AHypertubeRegulatorHologram::TrySnapToActor(const FHitResult& hitResult)
{
	const bool bCanMove = mBuildStep == EPipeAttachmentBuildStep::PABS_PlacementAndDirection && mPipeConnectionComponents.Num() > 0;
	UFGPipeConnectionComponentBase* SnapEnd = bCanMove ? FindSnapEnd(hitResult) : nullptr;
	if (SnapEnd == nullptr)
	{
		if (GetSnapEnd() != nullptr)
		{
			// The parent class doesn't clear snap ends.
			mSnappedConnectionComponent = nullptr;
		}
		return Super::TrySnapToActor(hitResult);
	}

	// Scrolling changes this index without limits, and it can be negative.
	const int32 NumEnds = mPipeConnectionComponents.Num();
	mSnapConnectionIndex = ((mSnapConnectionIndex % NumEnds) + NumEnds) % NumEnds;
	const UFGPipeConnectionComponentBase* End = mPipeConnectionComponents[mSnapConnectionIndex];

	// Line up the two ends, leaving space for the part of the neighbor's model past its connection.
	const float Space = AHypertubeRegulator::GetBuildLength(SnapEnd) - AHypertubeRegulator::Length;
	const FTransform EndInBuilding = End->GetComponentTransform().GetRelativeTransform(GetActorTransform());
	const FQuat Direction = FRotationMatrix::MakeFromXZ(-SnapEnd->GetConnectorNormal(), SnapEnd->GetOwner()->GetActorUpVector()).ToQuat();
	const FTransform Building =
		EndInBuilding.Inverse() * FTransform(Direction, SnapEnd->GetConnectorLocation() + SnapEnd->GetConnectorNormal() * Space);
	SetActorLocationAndRotation(Building.GetLocation(), Building.GetRotation());

	mSnappedPipe = nullptr;
	mSnappedConnectionComponent = SnapEnd;
	return true;
}

bool AHypertubeRegulatorHologram::DoMultiStepPlacement(bool isInputFromARelease)
{
	// The second step rotates the regulator around the tube, which a snap end doesn't need.
	return GetSnapEnd() != nullptr || Super::DoMultiStepPlacement(isInputFromARelease);
}

void AHypertubeRegulatorHologram::CheckValidPlacement()
{
	UpdateHousing();

	const UFGPipeConnectionComponentBase* SnapEnd = GetSnapEnd();
	if (SnapEnd == nullptr)
	{
		Super::CheckValidPlacement();
		return;
	}

	// Skip the parent's rules, which are for the middle and free end of a tube.
	AFGFactoryHologram::CheckValidPlacement();
	if (const TSubclassOf<UFGConstructDisqualifier> Problem =
			HypertubeJoin::GetCutProblem(SnapEnd, AHypertubeRegulator::GetBuildLength(SnapEnd)))
	{
		AddConstructDisqualifier(Problem);
	}
}

void AHypertubeRegulatorHologram::GetIgnoredClearanceActors(TSet<AActor*>& ignoredActors) const
{
	Super::GetIgnoredClearanceActors(ignoredActors);
	const UFGPipeConnectionComponentBase* SnapEnd = GetSnapEnd();
	if (SnapEnd == nullptr)
	{
		return;
	}

	// If this is a junction, the tubes at its other ends are also very close.
	ignoredActors.Add(SnapEnd->GetOwner());
	TInlineComponentArray<UFGPipeConnectionComponentBase*> Ends(SnapEnd->GetOwner());
	for (const UFGPipeConnectionComponentBase* End : Ends)
	{
		if (AActor* Tube = HypertubeJoin::GetTubeAt(End))
		{
			ignoredActors.Add(Tube);
		}
	}
}

void AHypertubeRegulatorHologram::ConfigureComponents(AFGBuildable* inBuildable) const
{
	AFGBuildablePipeHyperAttachment* Building = Cast<AFGBuildablePipeHyperAttachment>(inBuildable);
	UFGPipeConnectionComponentBase* SnapEnd = GetSnapEnd();
	UFGPipeConnectionComponentBase* FarEnd = HypertubeJoin::MakeSpace(Building, SnapEnd, AHypertubeRegulator::GetBuildLength(SnapEnd));

	// The parent class connects the snap end. It can't find the far end, which MakeSpace just created.
	Super::ConfigureComponents(inBuildable);
	HypertubeJoin::ConnectFarEnd(Building, SnapEnd, FarEnd);
	if (AHypertubeRegulator* Regulator = Cast<AHypertubeRegulator>(inBuildable))
	{
		// Set the correct model before the build effect starts.
		Regulator->AdaptToNeighbors();
		Regulator->SelectDefaultSettings();
	}
}
