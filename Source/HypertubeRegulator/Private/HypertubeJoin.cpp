#include "HypertubeJoin.h"

#include "Buildables/FGBuildableBlueprintDesigner.h"
#include "Buildables/FGBuildablePassthrough.h"
#include "Buildables/FGBuildablePipeHyper.h"
#include "Buildables/FGBuildablePipeHyperAttachment.h"
#include "Buildables/FGPipeHyperStart.h"
#include "EngineUtils.h"
#include "FGBuildableSubsystem.h"
#include "FGConstructDisqualifier.h"
#include "FGPipeConnectionComponent.h"
#include "HypertubeRegulator.h"
#include "HypertubeRegulatorAssets.h"
#include "HypertubeLine.h"

// A tube's near end is at the regulator or gap, and its far end is the other one.
// A neighbor is whatever an end connects to.

namespace
{
/** The game's hypertube, set by LoadContent. */
UClass* DefaultTubeClass = nullptr;

/** The game's limit plus a margin for rounding. All lengths here are in centimeters. */
constexpr float MaxTubeLength = 10010.0f;

/** The shortest piece the game leaves when it cuts a tube. */
constexpr float MinTubeLength = 100.0f;

/** If less than this would be left after a cut, the building replaces the whole tube. */
constexpr float NoTubeLength = 5.0f;

/** The tightest bend allowed when a tube has to curve to meet a building. */
constexpr float MinBendRadius = 400.0f;

/** How much longer to make the bend on each attempt. */
constexpr float BendStep = 200.0f;

/** How far apart two touching ends can be. */
constexpr float TouchDistance = 30.0f;

AFGBuildablePipeHyper* GetTube(const UFGPipeConnectionComponentBase* End)
{
	return Cast<AFGBuildablePipeHyper>(End->GetOwner());
}

/** Returns null for tubes that go through a floor or wall hole, which Join leaves alone. */
AFGBuildablePipeHyper* GetReplaceableTube(const UFGPipeConnectionComponentBase* End)
{
	AFGBuildablePipeHyper* Tube = GetTube(End);
	if (Tube == nullptr || Tube->GetSplinePointData().Num() < 2)
	{
		return nullptr;
	}
	for (const AFGBuildablePassthrough* Hole : Tube->GetSnappedPassthroughs())
	{
		if (IsValid(Hole))
		{
			return nullptr;
		}
	}
	return Tube;
}

UFGPipeConnectionComponentBase* GetFarEnd(const AFGBuildablePipeHyper* Tube, const UFGPipeConnectionComponentBase* NearEnd)
{
	return Tube->GetConnection0() == NearEnd ? Tube->GetConnection1() : Tube->GetConnection0();
}

/** Returns false if the building is gone or being dismantled. */
bool IsStaying(const UFGPipeConnectionComponentBase* End)
{
	const AFGBuildable* Building = IsValid(End) ? Cast<AFGBuildable>(End->GetOwner()) : nullptr;
	return IsValid(Building) && !Building->GetIsDismantled() && !Building->IsAboutToBeDismantled();
}

void Disconnect(UFGPipeConnectionComponentBase* End)
{
	if (End->GetConnection() != nullptr)
	{
		End->ClearConnection();
	}
}

/** Returns the tube's center line in world space, beginning at StartEnd. */
FHypertubeLine GetLineFrom(const AFGBuildablePipeHyper* Tube, const UFGPipeConnectionComponentBase* StartEnd)
{
	const FTransform Transform = Tube->GetActorTransform();
	FHypertubeLine Line;
	for (FSplinePointData Point : Tube->GetSplinePointData())
	{
		Point.Location = Transform.TransformPosition(Point.Location);
		Point.ArriveTangent = Transform.TransformVector(Point.ArriveTangent);
		Point.LeaveTangent = Transform.TransformVector(Point.LeaveTangent);
		Line.Add(Point);
	}
	return Tube->GetConnection1() == StartEnd ? HypertubeLine::Reverse(Line) : Line;
}

/** What a new tube takes over from the one it replaces. */
struct FTubeTraits
{
	UClass* Class = DefaultTubeClass;
	TSubclassOf<UFGRecipe> Recipe{};
	/** Unset for the default colors. */
	TOptional<FFactoryCustomizationData> Colors;
	/** The placed blueprint this tube belongs to, or null. */
	AFGBlueprintProxy* BlueprintProxy = nullptr;
	/** The blueprint designer this tube is in, or null. */
	AFGBuildableBlueprintDesigner* BlueprintDesigner = nullptr;

	FTubeTraits() = default;

	explicit FTubeTraits(const AFGBuildablePipeHyper* Tube)
		: Class(Tube->GetClass())
		, Recipe(Tube->GetBuiltWithRecipe())
		, Colors(Tube->GetCustomizationData_Native())
		, BlueprintProxy(Tube->GetBlueprintProxy())
		, BlueprintDesigner(Tube->GetBlueprintDesigner())
	{
	}
};

/** Checks all buildings of one type, keeping the closest match in Nearest. */
template <typename BuildingType>
void FindNearestFreeEnd(const UFGPipeConnectionComponentBase* End, UFGPipeConnectionComponentBase*& Nearest, float& NearestDistance)
{
	for (TActorIterator<BuildingType> Building(End->GetWorld()); Building; ++Building)
	{
		TInlineComponentArray<UFGPipeConnectionComponentBase*> Others(*Building);
		for (UFGPipeConnectionComponentBase* Other : Others)
		{
			if (*Building == End->GetOwner() || Other->GetConnection() != nullptr || !IsStaying(Other))
			{
				continue;
			}
			const float Distance = (Other->GetConnectorLocation() - End->GetConnectorLocation()).Size();
			const bool bPointsAtEnd = (Other->GetConnectorNormal() | End->GetConnectorNormal()) < -0.9f;
			if (bPointsAtEnd && Distance <= NearestDistance)
			{
				Nearest = Other;
				NearestDistance = Distance;
			}
		}
	}
}

// New tubes are made the way the game does it: BeginTube, then connect the ends and assign any holes, then StartTube.

/** Creates a tube along a line in world space, or returns null. The caller must finish it with StartTube. */
AFGBuildablePipeHyper* BeginTube(UWorld* World, FHypertubeLine Line, const FTubeTraits& Traits)
{
	const FVector Origin = Line[0].Location;
	AFGBuildableSubsystem* Buildings = AFGBuildableSubsystem::Get(World);
	AFGBuildablePipeHyper* Tube = Buildings != nullptr && Traits.Class != nullptr
		? Cast<AFGBuildablePipeHyper>(Buildings->BeginSpawnBuildable(Traits.Class, FTransform(Origin)))
		: nullptr;
	if (Tube == nullptr)
	{
		UE_LOG(LogHypertubeRegulator, Error, TEXT("Cannot create a tube"));
		return nullptr;
	}

	for (FSplinePointData& Point : Line)
	{
		Point.Location -= Origin;
	}
	*Tube->GetMutableSplinePointData() = Line;
	// Otherwise FinishSpawning starts the tube before it is connected.
	Tube->bDeferBeginPlay = true;
	Tube->FinishSpawning(Tube->GetActorTransform(), true);

	Tube->SetBuiltWithRecipe(Traits.Recipe);
	if (Traits.BlueprintProxy != nullptr)
	{
		Tube->SetBlueprintProxy(Traits.BlueprintProxy);
	}
	if (Traits.BlueprintDesigner != nullptr)
	{
		// The designer only saves buildings it knows about.
		Traits.BlueprintDesigner->OnBuildableConstructedInsideDesigner(Tube);
		Tube->SetInsideBlueprintDesigner(Traits.BlueprintDesigner);
	}
	if (Traits.Colors.IsSet())
	{
		Tube->SetCustomizationData_Native(Traits.Colors.GetValue());
	}
	return Tube;
}

/** Puts the ends in place and makes the tube visible and solid. */
void StartTube(AFGBuildablePipeHyper* Tube)
{
	Tube->DeferredBeginPlay();
}

/** Removes a tube that is being replaced. Returns the neighbor at its far end, or null. */
UFGPipeConnectionComponentBase* RemoveTube(AFGBuildablePipeHyper* Tube, UFGPipeConnectionComponentBase* NearEnd)
{
	UFGPipeConnectionComponentBase* FarEnd = GetFarEnd(Tube, NearEnd);
	UFGPipeConnectionComponentBase* FarNeighbor = FarEnd->GetConnection();
	Disconnect(NearEnd);
	Disconnect(FarEnd);
	// Dismantle would play an effect.
	Tube->Destroy();
	return FarNeighbor;
}

bool CanMerge(const UFGPipeConnectionComponentBase* End0, const AFGBuildablePipeHyper* Tube0, const UFGPipeConnectionComponentBase* End1,
	const AFGBuildablePipeHyper* Tube1)
{
	const bool bSameKind = Tube0->GetClass() == Tube1->GetClass() && Tube0->GetBlueprintProxy() == Tube1->GetBlueprintProxy();
	// A ring can't become one tube, since a tube can't connect to itself.
	const UFGPipeConnectionComponentBase* FarNeighbor = GetFarEnd(Tube0, End0)->GetConnection();
	const bool bRing = Tube0 == Tube1 || (FarNeighbor != nullptr && FarNeighbor == GetFarEnd(Tube1, End1));
	return bSameKind && !bRing;
}

/** Goes along Tube0, straight across the gap, then along Tube1. Either tube can be null. */
FHypertubeLine MakeLineAcrossGap(const UFGPipeConnectionComponentBase* End0, const AFGBuildablePipeHyper* Tube0,
	const UFGPipeConnectionComponentBase* End1, const AFGBuildablePipeHyper* Tube1)
{
	const FVector Gap = End1->GetConnectorLocation() - End0->GetConnectorLocation();
	FHypertubeLine Line({HypertubeLine::MakePoint(End0->GetConnectorLocation(), Gap)});
	FHypertubeLine After({HypertubeLine::MakePoint(End1->GetConnectorLocation(), Gap)});
	if (Tube0 != nullptr)
	{
		Line = GetLineFrom(Tube0, GetFarEnd(Tube0, End0));
		Line.Last().LeaveTangent = Gap;
	}
	if (Tube1 != nullptr)
	{
		After = GetLineFrom(Tube1, End1);
		After[0].ArriveTangent = Gap;
	}
	Line.Append(After);
	return HypertubeLine::Simplify(Line);
}

/** Copies the look of a tube at either end, or uses the default tube. */
FTubeTraits GetTraitsForGap(const UFGPipeConnectionComponentBase* End0, const AFGBuildablePipeHyper* Tube0,
	const UFGPipeConnectionComponentBase* End1, const AFGBuildablePipeHyper* Tube1)
{
	FTubeTraits Traits;
	for (const AFGBuildablePipeHyper* Candidate :
		{Tube0, Tube1, static_cast<const AFGBuildablePipeHyper*>(GetTube(End0)), static_cast<const AFGBuildablePipeHyper*>(GetTube(End1))})
	{
		if (Candidate != nullptr)
		{
			Traits = FTubeTraits(Candidate);
			break;
		}
	}

	// Only part of a blueprint if it replaces a tube from that blueprint.
	const AFGBuildablePipeHyper* Replaced = Tube0 != nullptr ? Tube0 : Tube1;
	Traits.BlueprintProxy = Replaced != nullptr ? Replaced->GetBlueprintProxy() : nullptr;
	const AFGBuildable* Building = Cast<AFGBuildable>(End0->GetOwner());
	Traits.BlueprintDesigner = Building != nullptr ? Building->GetBlueprintDesigner() : nullptr;
	return Traits;
}

/**
 * Bridges the gap with one tube, which also replaces Tube0 and Tube1 if they aren't null. Returns false and changes nothing if that isn't
 * possible.
 */
bool CloseGap(
	UFGPipeConnectionComponentBase* End0, AFGBuildablePipeHyper* Tube0, UFGPipeConnectionComponentBase* End1, AFGBuildablePipeHyper* Tube1)
{
	if (Tube0 != nullptr && Tube1 != nullptr && !CanMerge(End0, Tube0, End1, Tube1))
	{
		return false;
	}
	const float Length = (End1->GetConnectorLocation() - End0->GetConnectorLocation()).Size()
		+ (Tube0 != nullptr ? Tube0->GetLength() : 0.0f) + (Tube1 != nullptr ? Tube1->GetLength() : 0.0f);
	if (Length > MaxTubeLength)
	{
		return false;
	}

	const FTubeTraits Traits = GetTraitsForGap(End0, Tube0, End1, Tube1);
	AFGBuildablePipeHyper* Tube = BeginTube(End0->GetWorld(), MakeLineAcrossGap(End0, Tube0, End1, Tube1), Traits);
	if (Tube == nullptr)
	{
		return false;
	}
	UFGPipeConnectionComponentBase* Neighbor0 = Tube0 != nullptr ? RemoveTube(Tube0, End0) : End0;
	UFGPipeConnectionComponentBase* Neighbor1 = Tube1 != nullptr ? RemoveTube(Tube1, End1) : End1;
	HypertubeJoin::Connect(Tube->GetConnection0(), Neighbor0);
	HypertubeJoin::Connect(Tube->GetConnection1(), Neighbor1);
	StartTube(Tube);
	return true;
}

/**
 * For tubes that curve right at the building: makes a line that leaves Start along Direction, then bends to rejoin the old line as soon as
 * it can. MinCut is the length of the building. Returns an empty line if every bend is too tight.
 */
FHypertubeLine BendToLine(const FVector& Start, const FVector& Direction, const FHypertubeLine& OldLine, float MinCut)
{
	const float RestLength = HypertubeLine::GetLength(OldLine) - MinCut;
	for (float BendLength = BendStep;; BendLength += BendStep)
	{
		// If too little would be left after the bend, bend all the way to the end instead.
		const bool bToEnd = BendLength > RestLength - MinTubeLength;
		FHypertubeLine Kept = bToEnd ? FHypertubeLine({OldLine.Last()}) : HypertubeLine::RemoveStart(OldLine, MinCut + BendLength);
		if (Kept.Num() == 0)
		{
			return {};
		}

		// Tangents as long as the distance give a smooth curve.
		const float Distance = (Kept[0].Location - Start).Size();
		const FVector KeptDirection = (bToEnd ? Kept[0].ArriveTangent : Kept[0].LeaveTangent).GetSafeNormal();
		const FSplinePointData First = HypertubeLine::MakePoint(Start, Direction * Distance);
		Kept[0].ArriveTangent = KeptDirection * Distance;
		if (Distance >= MinTubeLength && HypertubeLine::IsGentle(First, Kept[0], MinBendRadius))
		{
			FHypertubeLine Result({First});
			Result.Append(Kept);
			return Result;
		}
		if (bToEnd)
		{
			return {};
		}
	}
}

/**
 * Finds what is left of a tube after a building takes its start, starting at the building's far end. OutLine is empty if the building
 * replaces the whole tube.
 */
HypertubeJoin::ECutResult FindCut(const UFGPipeConnectionComponentBase* NeighborEnd, float Length, FHypertubeLine& OutLine)
{
	using HypertubeJoin::ECutResult;

	OutLine = {};
	const UFGPipeConnectionComponentBase* NearEnd = NeighborEnd->GetConnection();
	const AFGBuildablePipeHyper* Tube = NearEnd != nullptr ? GetTube(NearEnd) : nullptr;
	if (Tube == nullptr || Tube->GetSplinePointData().Num() < 2)
	{
		return ECutResult::NoTube;
	}

	const FVector Direction = NeighborEnd->GetConnectorNormal();
	const FVector Start = NeighborEnd->GetConnectorLocation() + Direction * Length;
	const FHypertubeLine OldLine = GetLineFrom(Tube, NearEnd);
	const float RestLength = HypertubeLine::GetLength(OldLine) - Length;
	if (FMath::Abs(RestLength) <= NoTubeLength)
	{
		// The building is as long as the tube, but it only fits if it ends in the same place.
		const bool bFits = (OldLine.Last().Location - Start).Size() <= NoTubeLength;
		return bFits ? ECutResult::Possible : ECutResult::TooSharp;
	}
	if (RestLength < MinTubeLength)
	{
		return ECutResult::TooShort;
	}

	// Usually the tube is straight here, and the rest keeps its shape.
	OutLine = HypertubeLine::RemoveStart(OldLine, Length);
	const bool bStraight = OutLine.Num() >= 2 && (OutLine[0].Location - Start).Size() <= 2.0f
		&& (OutLine[0].LeaveTangent.GetSafeNormal() | Direction) > 0.9995f;
	if (bStraight)
	{
		OutLine[0].Location = Start;
		return ECutResult::Possible;
	}

	OutLine = BendToLine(Start, Direction, OldLine, Length);
	return OutLine.Num() > 0 ? ECutResult::Possible : ECutResult::TooSharp;
}

/** The floor and wall holes a tube goes through. They refer to the tube, so they must be moved to its replacement. */
struct FTubeHoles
{
	TArray<AFGBuildablePassthrough*> All;
	/** Holes with the tube on their top side. The rest have it on the bottom. */
	TArray<AFGBuildablePassthrough*> OnTop;

	FTubeHoles(AFGBuildablePipeHyper* Tube, const UFGPipeConnectionComponentBase* FarEnd) : All(Tube->GetSnappedPassthroughs())
	{
		for (AFGBuildablePassthrough* Hole : All)
		{
			if (IsValid(Hole) && Hole->GetTopSnappedConnection<UFGConnectionComponent>() == FarEnd)
			{
				OnTop.Add(Hole);
			}
		}
	}

	/** The new tube must run in the same direction as the old one. */
	void MoveTo(AFGBuildablePipeHyper* Tube, UFGPipeConnectionComponentBase* FarEnd) const
	{
		if (All.Num() == 0)
		{
			return;
		}
		// There is no setter for this list.
		FArrayProperty* Property = FindFProperty<FArrayProperty>(AFGBuildablePipeBase::StaticClass(), TEXT("mSnappedPassthroughs"));
		TArray<TObjectPtr<AFGBuildablePassthrough>>* List =
			Property != nullptr ? Property->ContainerPtrToValuePtr<TArray<TObjectPtr<AFGBuildablePassthrough>>>(Tube) : nullptr;
		if (List == nullptr)
		{
			UE_LOG(LogHypertubeRegulator, Error, TEXT("Cannot find the list of floor holes"));
			return;
		}

		*List = {};
		for (AFGBuildablePassthrough* Hole : All)
		{
			// There is an entry for each end of the tube, so keep the empty ones too.
			List->Add(Hole);
			if (!IsValid(Hole))
			{
				continue;
			}
			if (OnTop.Contains(Hole))
			{
				Hole->SetTopSnappedConnection(FarEnd);
			}
			else
			{
				Hole->SetBottomSnappedConnection(FarEnd);
			}
		}
	}
};
}

void HypertubeJoin::LoadContent()
{
	DefaultTubeClass = HypertubeRegulatorAssets::LoadBlueprint<AFGBuildablePipeHyper>(
		TEXT("/Game/FactoryGame/Buildable/Factory/PipeHyper/Build_PipeHyper.Build_PipeHyper_C"));
}

AFGBuildablePipeHyper* HypertubeJoin::GetTubeAt(const UFGPipeConnectionComponentBase* End)
{
	const UFGPipeConnectionComponentBase* Other = End != nullptr ? End->GetConnection() : nullptr;
	return Other != nullptr ? GetTube(Other) : nullptr;
}

void HypertubeJoin::Connect(UFGPipeConnectionComponentBase* End0, UFGPipeConnectionComponentBase* End1)
{
	// SetConnection logs an error if either end is taken.
	if (IsValid(End0) && IsValid(End1) && End0->GetConnection() == nullptr && End1->GetConnection() == nullptr)
	{
		End0->SetConnection(End1);
	}
}

UFGPipeConnectionComponentBase* HypertubeJoin::FindFreeEndAt(const UFGPipeConnectionComponentBase* End)
{
	UFGPipeConnectionComponentBase* Nearest = nullptr;
	float NearestDistance = TouchDistance;
	FindNearestFreeEnd<AFGBuildablePipeHyper>(End, Nearest, NearestDistance);
	FindNearestFreeEnd<AFGPipeHyperStart>(End, Nearest, NearestDistance);
	FindNearestFreeEnd<AFGBuildablePipeHyperAttachment>(End, Nearest, NearestDistance);
	return Nearest;
}

bool HypertubeJoin::CanJoin(const UFGPipeConnectionComponentBase* End0, const UFGPipeConnectionComponentBase* End1)
{
	return IsStaying(End0) && IsStaying(End1);
}

void HypertubeJoin::Join(UFGPipeConnectionComponentBase* End0, UFGPipeConnectionComponentBase* End1)
{
	// The player may have built something in the gap by now.
	if (!CanJoin(End0, End1) || End0->GetConnection() != nullptr || End1->GetConnection() != nullptr)
	{
		UE_LOG(LogHypertubeRegulator, Log, TEXT("Did not close the gap in a hypertube, because one of its ends is gone or not free"));
		return;
	}

	AFGBuildablePipeHyper* Tube0 = GetReplaceableTube(End0);
	AFGBuildablePipeHyper* Tube1 = GetReplaceableTube(End1);
	// Prefer one long tube, because regulators don't fit on very short ones.
	const bool bClosed = CloseGap(End0, Tube0, End1, Tube1) || CloseGap(End0, Tube0, End1, nullptr) || CloseGap(End0, nullptr, End1, Tube1)
		|| CloseGap(End0, nullptr, End1, nullptr);
	if (!bClosed)
	{
		UE_LOG(LogHypertubeRegulator, Warning, TEXT("Cannot close the gap in a hypertube"));
	}
}

HypertubeJoin::ECutResult HypertubeJoin::CanCut(const UFGPipeConnectionComponentBase* NeighborEnd, float Length)
{
	FHypertubeLine Line;
	return FindCut(NeighborEnd, Length, Line);
}

int32 HypertubeJoin::Cut(UFGPipeConnectionComponentBase* NeighborEnd, float Length, UFGPipeConnectionComponentBase*& OutFarEnd)
{
	OutFarEnd = nullptr;
	FHypertubeLine Line;
	if (FindCut(NeighborEnd, Length, Line) != ECutResult::Possible)
	{
		return 0;
	}

	UFGPipeConnectionComponentBase* NearEnd = NeighborEnd->GetConnection();
	AFGBuildablePipeHyper* OldTube = GetTube(NearEnd);
	const int32 OldCost = OldTube->GetDismantleRefundReturnsMultiplier();
	if (Line.Num() == 0)
	{
		OutFarEnd = RemoveTube(OldTube, NearEnd);
		return OldCost;
	}

	// Keep the old direction, because holes can depend on it.
	const bool bStartsAtFarEnd = OldTube->GetConnection1() == NearEnd;
	const FTubeTraits Traits(OldTube);
	const FTubeHoles Holes(OldTube, GetFarEnd(OldTube, NearEnd));
	AFGBuildablePipeHyper* Tube = BeginTube(OldTube->GetWorld(), bStartsAtFarEnd ? HypertubeLine::Reverse(Line) : Line, Traits);
	if (Tube == nullptr)
	{
		return 0;
	}
	UFGPipeConnectionComponentBase* FarNeighbor = RemoveTube(OldTube, NearEnd);
	UFGPipeConnectionComponentBase* FarEnd = bStartsAtFarEnd ? Tube->GetConnection0() : Tube->GetConnection1();
	Connect(FarEnd, FarNeighbor);
	Holes.MoveTo(Tube, FarEnd);
	StartTube(Tube);
	OutFarEnd = GetFarEnd(Tube, FarEnd);
	return FMath::Max(OldCost - Tube->GetDismantleRefundReturnsMultiplier(), 0);
}

TSubclassOf<UFGConstructDisqualifier> HypertubeJoin::GetCutProblem(const UFGPipeConnectionComponentBase* NeighborEnd, float Length)
{
	switch (CanCut(NeighborEnd, Length))
	{
	case ECutResult::TooShort:
		return UFGCDPipeTooShort::StaticClass();
	case ECutResult::TooSharp:
		return UFGCDPipeAttachmentTooSharpTurn::StaticClass();
	default:
		return nullptr;
	}
}

UFGPipeConnectionComponentBase* HypertubeJoin::MakeSpace(
	AFGBuildablePipeHyperAttachment* Building, UFGPipeConnectionComponentBase* NeighborEnd, float Length)
{
	const AFGBuildablePipeHyper* Tube = GetTubeAt(NeighborEnd);
	if (Tube == nullptr)
	{
		return nullptr;
	}
	const TSubclassOf<UFGRecipe> TubeRecipe = Tube->GetBuiltWithRecipe();
	UFGPipeConnectionComponentBase* FarEnd = nullptr;
	const int32 Cost = Cut(NeighborEnd, Length, FarEnd);
	if (Building != nullptr && Cost > 0)
	{
		// Refunded if the tube doesn't come back when the building is dismantled.
		Building->SetBuiltWithPipelineRecipe(TubeRecipe);
		Building->SetBuiltWithPipelineCostMultiplier(Cost);
	}
	return FarEnd;
}

void HypertubeJoin::ConnectFarEnd(const AFGBuildablePipeHyperAttachment* Building, const UFGPipeConnectionComponentBase* NeighborEnd,
	UFGPipeConnectionComponentBase* FarEnd)
{
	if (Building != nullptr && FarEnd != nullptr)
	{
		UFGPipeConnectionComponentBase* End0 = Building->GetConnection0();
		Connect(End0->GetConnection() == NeighborEnd ? Building->GetConnection1() : End0, FarEnd);
	}
}
