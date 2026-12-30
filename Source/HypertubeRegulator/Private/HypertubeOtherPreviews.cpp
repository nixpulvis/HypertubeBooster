#include "HypertubeOtherPreviews.h"

#include "Buildables/FGBuildablePipeHyper.h"
#include "Buildables/FGBuildablePipeHyperAttachment.h"
#include "Buildables/FGPipeHyperStart.h"
#include "Engine/HitResult.h"
#include "FGConstructDisqualifier.h"
#include "FGPipeConnectionComponent.h"
#include "Hologram/FGPipeHyperAttachmentHologram.h"
#include "Hologram/FGPipePartHologram.h"
#include "HypertubeRegulator.h"
#include "HypertubeRegulatorHologram.h"
#include "HypertubeJoin.h"
#include "Patching/NativeHookManager.h"

void FHypertubeOtherPreviews::InstallHooks()
{
	// SML can't hook functions in the editor.
#if !WITH_EDITOR
	SUBSCRIBE_UOBJECT_METHOD(AFGPipeAttachmentHologram, TrySnapToActor,
		[](auto& Scope, AFGPipeAttachmentHologram* Preview, const FHitResult& Hit)
	{
		FHitResult TubeHit;
		if (FindTubeHit(Preview, Hit, TubeHit))
		{
			Scope(Preview, TubeHit);
		}
	});
	SUBSCRIBE_UOBJECT_METHOD_AFTER(AFGPipeAttachmentHologram, TrySnapToActor,
		[](const bool& bSnapped, AFGPipeAttachmentHologram* Preview, const FHitResult& Hit)
	{
		if (bSnapped)
		{
			MoveFromTubeToRegulator(Preview);
			MoveOutOfRegulator(Preview);
		}
	});
	SUBSCRIBE_UOBJECT_METHOD_AFTER(AFGPipeAttachmentHologram, GetIgnoredClearanceActors,
		[](const AFGPipeAttachmentHologram* Preview, TSet<AActor*>& IgnoredActors)
	{
		// This tube gets shorter, so it isn't in the way.
		if (AActor* Tube = HypertubeJoin::GetTubeAt(GetRegulatorEnd(Preview)))
		{
			IgnoredActors.Add(Tube);
		}
	});
	SUBSCRIBE_UOBJECT_METHOD_AFTER(
		AFGPipeHyperAttachmentHologram, CheckValidPlacement, [](AFGPipeHyperAttachmentHologram* Preview) { CheckCut(Preview); });
	SUBSCRIBE_UOBJECT_METHOD(AFGPipeHyperAttachmentHologram, ConfigureComponents,
		[](auto& Scope, const AFGPipeHyperAttachmentHologram* Preview, AFGBuildable* NewBuildable)
	{
		UFGPipeConnectionComponentBase* RegulatorEnd = GetRegulatorEnd(Preview);
		const float CutLength = GetCutLength(Preview, RegulatorEnd);
		if (CutLength <= 0.0f)
		{
			return;
		}
		AFGBuildablePipeHyperAttachment* Building = Cast<AFGBuildablePipeHyperAttachment>(NewBuildable);
		UFGPipeConnectionComponentBase* FarEnd = HypertubeJoin::MakeSpace(Building, RegulatorEnd, CutLength);
		// The regulator's end is free now, so the game connects it.
		Scope(Preview, NewBuildable);
		HypertubeJoin::ConnectFarEnd(Building, RegulatorEnd, FarEnd);
	});
	// Entrances have a different preview class.
	SUBSCRIBE_UOBJECT_METHOD_AFTER(AFGPipePartHologram, TrySnapToActor,
		[](const bool& bSnapped, AFGPipePartHologram* Preview, const FHitResult& Hit)
	{
		if (bSnapped)
		{
			MoveEntranceOutOfRegulator(Preview);
		}
	});
	SUBSCRIBE_UOBJECT_METHOD_AFTER(AFGPipePartHologram, ConfigureComponents,
		[](const AFGPipePartHologram* Preview, AFGBuildable* NewBuildable)
	{
		// In case the game only connects ends that touch.
		const AFGPipeHyperStart* Entrance = Cast<AFGPipeHyperStart>(NewBuildable);
		UFGPipeConnectionComponentBase* End = Preview->mSnappedConnectionComponent;
		if (Entrance != nullptr && End != nullptr && Cast<AHypertubeRegulator>(End->GetOwner()) != nullptr)
		{
			HypertubeJoin::Connect(Entrance->mConnection0, End);
			AHypertubeRegulator::SelectDefaultSettingsInRow(End);
		}
	});
#endif
}

UFGPipeConnectionComponentBase* FHypertubeOtherPreviews::GetRegulatorEnd(const AFGPipeAttachmentHologram* Preview)
{
	// Regulator previews handle this themselves.
	UFGPipeConnectionComponentBase* End = Preview->mSnappedConnectionComponent;
	const bool bOnRegulator = End != nullptr && Cast<AHypertubeRegulator>(End->GetOwner()) != nullptr;
	return bOnRegulator && Cast<AHypertubeRegulatorHologram>(Preview) == nullptr ? End : nullptr;
}

const UFGPipeConnectionComponentBase* FHypertubeOtherPreviews::GetOppositeEnd(
	const AFGPipeAttachmentHologram* Preview, const UFGPipeConnectionComponentBase* End)
{
	for (const UFGPipeConnectionComponentBase* Other : Preview->mPipeConnectionComponents)
	{
		if ((Other->GetConnectorNormal() | End->GetConnectorNormal()) < -0.99f)
		{
			return Other;
		}
	}
	return nullptr;
}

float FHypertubeOtherPreviews::GetCutLength(const AFGPipeAttachmentHologram* Preview, const UFGPipeConnectionComponentBase* RegulatorEnd)
{
	// The index can come from a client.
	if (HypertubeJoin::GetTubeAt(RegulatorEnd) == nullptr
		|| !Preview->mPipeConnectionComponents.IsValidIndex(Preview->mSnapConnectionIndex))
	{
		return 0.0f;
	}
	const UFGPipeConnectionComponentBase* Opposite =
		GetOppositeEnd(Preview, Preview->mPipeConnectionComponents[Preview->mSnapConnectionIndex]);
	return Opposite != nullptr
		? (Opposite->GetConnectorLocation() - RegulatorEnd->GetConnectorLocation()) | RegulatorEnd->GetConnectorNormal()
		: 0.0f;
}

bool FHypertubeOtherPreviews::FindTubeHit(const AFGPipeAttachmentHologram* Preview, const FHitResult& Hit, FHitResult& OutTubeHit)
{
	const AHypertubeRegulator* Regulator = Cast<AHypertubeRegulator>(Hit.GetActor());
	const bool bCanUseTube = Preview->mAllowSnapToPipeline && Preview->mBuildStep == EPipeAttachmentBuildStep::PABS_PlacementAndDirection;
	if (Regulator == nullptr || !bCanUseTube || Cast<AHypertubeRegulatorHologram>(Preview) != nullptr)
	{
		return false;
	}
	const UFGPipeConnectionComponentBase* End0 = Regulator->GetConnection0();
	const UFGPipeConnectionComponentBase* End1 = Regulator->GetConnection1();
	const bool bEnd0IsNearest =
		(Hit.ImpactPoint - End0->GetConnectorLocation()).Size() < (Hit.ImpactPoint - End1->GetConnectorLocation()).Size();
	const UFGPipeConnectionComponentBase* Nearest = bEnd0IsNearest ? End0 : End1;
	AFGBuildablePipeHyper* Tube = HypertubeJoin::GetTubeAt(Nearest);
	if (Tube == nullptr)
	{
		return false;
	}
	OutTubeHit = Hit;
	OutTubeHit.HitObjectHandle = FActorInstanceHandle(Tube);
	OutTubeHit.Location = Nearest->GetConnectorLocation();
	OutTubeHit.ImpactPoint = Nearest->GetConnectorLocation();
	return true;
}

void FHypertubeOtherPreviews::MoveFromTubeToRegulator(AFGPipeAttachmentHologram* Preview)
{
	const AFGPipeHyperAttachmentHologram* HyperPreview = Cast<AFGPipeHyperAttachmentHologram>(Preview);
	const AFGBuildablePipeHyper* Tube = Cast<AFGBuildablePipeHyper>(Preview->mSnappedPipe);
	// If the game found a free end, the preview is already in place.
	const bool bInTube = HyperPreview != nullptr && Tube != nullptr && Preview->mSnappedConnectionComponent == nullptr;
	if (!bInTube || Cast<AHypertubeRegulatorHologram>(Preview) != nullptr)
	{
		return;
	}

	// Find the regulator that is too close for the game's own rule.
	UFGPipeConnectionComponentBase* RegulatorEnd = nullptr;
	float Distance = HyperPreview->mPipeSpliceLength / 2.0f + HyperPreview->mMinimumPipeSplitRemnantLength;
	for (const bool bStart : {true, false})
	{
		UFGPipeConnectionComponentBase* Neighbor = (bStart ? Tube->GetConnection0() : Tube->GetConnection1())->GetConnection();
		const float NeighborDistance = bStart ? Preview->mSnappedPipeOffset : Tube->GetLength() - Preview->mSnappedPipeOffset;
		if (Neighbor != nullptr && Cast<AHypertubeRegulator>(Neighbor->GetOwner()) != nullptr && NeighborDistance <= Distance)
		{
			RegulatorEnd = Neighbor;
			Distance = NeighborDistance;
		}
	}
	if (RegulatorEnd == nullptr)
	{
		return;
	}

	// Use the end that faces the regulator, so the player can still turn the building around.
	int32 BestIndex = INDEX_NONE;
	float BestDirection = 0.0f;
	for (int32 Index = 0; Index < Preview->mPipeConnectionComponents.Num(); ++Index)
	{
		const UFGPipeConnectionComponentBase* End = Preview->mPipeConnectionComponents[Index];
		const float Direction = End->GetConnectorNormal() | RegulatorEnd->GetConnectorNormal();
		if (Direction < BestDirection && GetOppositeEnd(Preview, End) != nullptr)
		{
			BestIndex = Index;
			BestDirection = Direction;
		}
	}
	if (BestIndex == INDEX_NONE)
	{
		return;
	}

	// The tube may curve here, but the building must line up with the regulator. MoveOutOfRegulator sets the location.
	const FVector Forward = -RegulatorEnd->GetConnectorNormal();
	const FQuat Turn = FQuat::FindBetweenNormals(Preview->mPipeConnectionComponents[BestIndex]->GetConnectorNormal(), Forward);
	Preview->SetActorRotation(Turn * Preview->GetActorQuat());
	Preview->mSnappedPipe = nullptr;
	Preview->mSnappedPipeOffset = 0.0f;
	Preview->mSnapConnectionIndex = BestIndex;
	Preview->mSnappedConnectionComponent = RegulatorEnd;
	// The axis for rotating the building in the second step.
	Preview->mSnappedConnectionComponentForwardVector = Forward;
}

void FHypertubeOtherPreviews::MoveOutOfRegulator(AFGPipeAttachmentHologram* Preview)
{
	const UFGPipeConnectionComponentBase* RegulatorEnd = GetRegulatorEnd(Preview);
	if (RegulatorEnd == nullptr || !Preview->mPipeConnectionComponents.IsValidIndex(Preview->mSnapConnectionIndex))
	{
		return;
	}
	// The game connects the ends even though they don't touch, and the regulator then extends its tube to meet the other end.
	const UFGPipeConnectionComponentBase* End = Preview->mPipeConnectionComponents[Preview->mSnapConnectionIndex];
	const float Depth = AHypertubeRegulator::GetModelDepth(Preview->GetBuildClass(), End);
	const FVector Location = RegulatorEnd->GetConnectorLocation() + RegulatorEnd->GetConnectorNormal() * Depth;
	Preview->SetActorLocation(Preview->GetActorLocation() + Location - End->GetConnectorLocation());
}

void FHypertubeOtherPreviews::MoveEntranceOutOfRegulator(AFGPipePartHologram* Preview)
{
	const UFGPipeConnectionComponentBase* RegulatorEnd = Preview->mSnappedConnectionComponent;
	const UFGPipeConnectionComponentBase* End = Preview->GetSnapConnection();
	if (RegulatorEnd == nullptr || End == nullptr || Cast<AHypertubeRegulator>(RegulatorEnd->GetOwner()) == nullptr
		|| !Preview->GetBuildClass()->IsChildOf<AFGPipeHyperStart>())
	{
		return;
	}
	const float Depth = AHypertubeRegulator::GetModelDepth(Preview->GetBuildClass(), End);
	const FVector Location = RegulatorEnd->GetConnectorLocation() + RegulatorEnd->GetConnectorNormal() * Depth;
	Preview->SetActorLocation(Preview->GetActorLocation() + Location - End->GetConnectorLocation());
}

void FHypertubeOtherPreviews::CheckCut(AFGPipeHyperAttachmentHologram* Preview)
{
	const UFGPipeConnectionComponentBase* RegulatorEnd = GetRegulatorEnd(Preview);
	const float CutLength = GetCutLength(Preview, RegulatorEnd);
	if (CutLength <= 0.0f)
	{
		return;
	}
	Preview->mConstructDisqualifiers.Remove(UFGCDInvalidPlacement::StaticClass());
	if (const TSubclassOf<UFGConstructDisqualifier> Problem = HypertubeJoin::GetCutProblem(RegulatorEnd, CutLength))
	{
		Preview->AddConstructDisqualifier(Problem);
	}
}
