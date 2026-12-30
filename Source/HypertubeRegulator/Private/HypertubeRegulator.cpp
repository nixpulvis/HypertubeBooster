#include "HypertubeRegulator.h"

#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "Buildables/FGBuildablePipeHyperJunction.h"
#include "Buildables/FGPipeHyperStart.h"
#include "Components/BoxComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FGCharacterMovementComponent.h"
#include "FGCharacterPlayer.h"
#include "FGColoredInstanceMeshProxy.h"
#include "FGPipeConnectionComponent.h"
#include "FGPlayerController.h"
#include "FGPowerConnectionComponent.h"
#include "FGPowerInfoComponent.h"
#include "HypertubeRegulatorAssets.h"
#include "HypertubeRegulatorHologram.h"
#include "HypertubeRegulatorRCO.h"
#include "HypertubeRegulatorWidget.h"
#include "HypertubeJoin.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogHypertubeRegulator);

#define LOCTEXT_NAMESPACE "HypertubeRegulator"

namespace
{
// Game meshes, set by LoadContent. In all of them the tube runs along the X axis.

UStaticMesh* TubeMeshAsset = nullptr;
UStaticMesh* EntranceMeshAsset = nullptr;
/** The clamp from the hypertube wall support. */
UStaticMesh* ClampMeshAsset = nullptr;

// Mesh measurements, in centimeters.
constexpr float TubeSectionLength = 100.0f;
constexpr float TubeRadius = 80.0f;
constexpr float HousingLength = AHypertubeRegulator::Length;
constexpr float ClampLength = 120.7f;
constexpr float HousingRadius = 112.0f;
/** Height of the tube's center line in each mesh. */
constexpr float EntranceTubeHeight = 106.0f;
constexpr float ClampTubeHeight = 100.0f;
/** From an entrance's connection to the outside of its model. */
constexpr float EntranceDepth = 65.0f;
/** From the center of a junction or branch to the end of each arm. */
constexpr float JunctionArmLength = 260.4f;
/** Upper limit for the distance from a junction's connection to the end of its arm. */
constexpr float MaxJunctionDepth = 40.0f;
/** Top of the insulator above the tube's center line. */
constexpr float InsulatorHeight = 158.0f;

constexpr float ClearanceRadius = 110.0f;

/** Megawatts. */
constexpr float PowerConsumption = 10.0f;

/** Seconds between calls to AdaptToNeighbors. */
constexpr float AdaptInterval = 0.5f;

/** Farthest an end can be from the center. Before 0.7, every end was this far out. */
constexpr float MaxReach = 150.0f;

/** Stops GetEndOfRow if the regulators form a ring. */
constexpr int32 MaxRowLength = 200;

/** Seconds to wait before closing the gap, so that everything in a mass dismantle is gone first. */
constexpr float JoinDelay = 0.2f;

/** Seconds before the window can open again after it closes. */
constexpr double ReopenDelay = 0.2;

/** Changes a mesh of a placed regulator. Instanced meshes can't change, so take it out of its instance group first. */
void ChangeMesh(UStaticMeshComponent* Mesh, TFunctionRef<void()> Change)
{
	UFGColoredInstanceMeshProxy* Proxy = Cast<UFGColoredInstanceMeshProxy>(Mesh);
	const bool bInGroup = Proxy != nullptr && Proxy->mInstanceHandle.IsInstanced();
	if (bInGroup)
	{
		Proxy->SetInstanced(false);
	}
	Change();
	if (bInGroup)
	{
		Proxy->SetInstanced(true);
	}
}
}

AHypertubeRegulator::AHypertubeRegulator()
{
	mDisplayName = LOCTEXT("RegulatorName", "Hypertube Regulator");
	mDescription = LOCTEXT("RegulatorDescription",
		"Boosts or slows down pioneers traveling through a Hypertube.\nSpeed can be configured for each direction.\n\nCan be attached to a "
		"Hypertube, Hypertube Entrance, Hypertube Junction or another Regulator.\n\nNOTE: Does not affect speed when unpowered.\nNOTE: "
		"Draws power from the Hypertube Entrance if attached to one, no Power Line required.");
	mHologramClass = AHypertubeRegulatorHologram::StaticClass();

	mIsUseable = true;
	mInteractWidgetSoftClass = UHypertubeRegulatorWidget::StaticClass();

	mPowerConsumption = PowerConsumption;
	ActivePowerConsumption = PowerConsumption;
	// Regulate replaces the parent's boost.
	PipeVelocityBoostImpulse = 0.0f;

	// The origin is on the tube's center line, in the middle of the regulator.
	mConnection0->SetRelativeRotation(FRotator(0.0f, 180.0f, 0.0f));
	// SetReach and SetHousing change these components after placement, so they must be movable.
	mConnection0->SetMobility(EComponentMobility::Movable);
	mConnection1->SetMobility(EComponentMobility::Movable);

	PowerInput = CreateDefaultSubobject<UFGPowerConnectionComponent>(TEXT("PowerInput"));
	PowerInput->SetupAttachment(RootComponent);
	PowerInput->SetRelativeLocation(FVector(0.0f, 0.0f, InsulatorHeight));

	HousingCollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HousingCollisionBox"));
	HousingCollisionBox->SetupAttachment(RootComponent);
	HousingCollisionBox->SetBoxExtent(FVector(HousingLength / 2.0f, HousingRadius, HousingRadius));
	HousingCollisionBox->SetCollisionProfileName(CollisionProfileBuildingMesh);

	TubeCollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TubeCollisionBox"));
	TubeCollisionBox->SetupAttachment(RootComponent);
	TubeCollisionBox->SetMobility(EComponentMobility::Movable);
	TubeCollisionBox->SetCollisionProfileName(CollisionProfileBuildingMesh);

	HousingMesh = CreateDefaultSubobject<UFGColoredInstanceMeshProxy>(TEXT("HousingMesh"));
	HousingMesh->SetupAttachment(RootComponent);
	HousingMesh->SetMobility(EComponentMobility::Movable);
	for (const TCHAR* Name : {TEXT("TubeSection0"), TEXT("TubeSection1")})
	{
		UFGColoredInstanceMeshProxy* Section = CreateDefaultSubobject<UFGColoredInstanceMeshProxy>(Name);
		Section->SetupAttachment(RootComponent);
		Section->SetMobility(EComponentMobility::Movable);
		TubeSections.Add(Section);
	}
	SetReach(Length / 2.0f, Length / 2.0f);
	// C++ classes don't copy meshes from the default object.
	SetMeshes();

	FFGClearanceData Clearance;
	Clearance.Type = EClearanceType::CT_Soft;
	Clearance.ClearanceBox =
		FBox(FVector(-Length / 2.0f, -ClearanceRadius, -ClearanceRadius), FVector(Length / 2.0f, ClearanceRadius, ClearanceRadius));
	mClearanceData.Add(Clearance);
}

void AHypertubeRegulator::LoadContent()
{
	using HypertubeRegulatorAssets::LoadAsset;

	TubeMeshAsset =
		LoadAsset<UStaticMesh>(TEXT("/Game/FactoryGame/Buildable/Factory/PipeHyper/Mesh/SM_HyperTube_01_Static.SM_HyperTube_01_Static"));
	EntranceMeshAsset =
		LoadAsset<UStaticMesh>(TEXT("/Game/FactoryGame/Buildable/Factory/PipeHyperStart/Mesh/SM_HyperTubeStart_01.SM_HyperTubeStart_01"));
	ClampMeshAsset = LoadAsset<UStaticMesh>(
		TEXT("/Game/FactoryGame/Buildable/Factory/HyperTubeWallSupport/Mesh/SM_HyperPipe_WallHole_01.SM_HyperPipe_WallHole_01"));
	// The build gun copies its preview from the default object, which was made before the meshes were loaded.
	AHypertubeRegulator* DefaultObject = GetMutableDefault<AHypertubeRegulator>();
	DefaultObject->SetMeshes();
	// Only values that differ from the default object are saved, so changing a default later would change old regulators. Invalid values
	// here force every regulator to save its settings.
	FHypertubeRegulatorRule NotPermitted;
	NotPermitted.Mode = static_cast<EHypertubeRegulatorMode>(MAX_uint8);
	NotPermitted.SpeedKmh = 0.0f;
	NotPermitted.Multiplier = 0.0f;
	DefaultObject->Settings.Orange = NotPermitted;
	DefaultObject->Settings.Blue = NotPermitted;
}

void AHypertubeRegulator::SetMeshes()
{
	SetHousing(HousingMesh, true);
	if (TubeMeshAsset != nullptr)
	{
		for (UFGColoredInstanceMeshProxy* Section : TubeSections)
		{
			Section->SetStaticMesh(TubeMeshAsset);
		}
	}
}

void AHypertubeRegulator::SetHousing(UStaticMeshComponent* Housing, bool bPowerLine)
{
	UStaticMesh* Mesh = bPowerLine ? EntranceMeshAsset : ClampMeshAsset;
	if (Mesh == nullptr || Housing->GetStaticMesh() == Mesh)
	{
		return;
	}

	ChangeMesh(Housing, [Housing, Mesh, bPowerLine]()
	{
		Housing->SetStaticMesh(Mesh);
		Housing->SetRelativeLocation(FVector(0.0f, 0.0f, bPowerLine ? -EntranceTubeHeight : -ClampTubeHeight));
		// Stretch the clamp so that regulators in a row have no gaps.
		Housing->SetRelativeScale3D(FVector(bPowerLine ? 1.0f : HousingLength / ClampLength, 1.0f, 1.0f));
	});
}

void AHypertubeRegulator::SetPreviewHousing(const AActor* Preview, bool bPowerLine)
{
	TInlineComponentArray<UStaticMeshComponent*> Parts(Preview);
	for (UStaticMeshComponent* Part : Parts)
	{
		const UStaticMesh* Mesh = Part->GetStaticMesh();
		if (Mesh != nullptr && (Mesh == EntranceMeshAsset || Mesh == ClampMeshAsset))
		{
			SetHousing(Part, bPowerLine);
		}
	}
}

UFGPipeConnectionComponentBase* AHypertubeRegulator::GetEndOfRow(UFGPipeConnectionComponentBase* End)
{
	for (int32 Step = 0; Step < MaxRowLength; ++Step)
	{
		const UFGPipeConnectionComponentBase* Other = End->GetConnection();
		const AHypertubeRegulator* Next = Other != nullptr ? Cast<AHypertubeRegulator>(Other->GetOwner()) : nullptr;
		if (Next == nullptr)
		{
			break;
		}
		End = Next->mConnection0 == Other ? Next->mConnection1 : Next->mConnection0;
	}
	return End;
}

UFGPowerConnectionComponent* AHypertubeRegulator::FindEntrancePower(const UFGPipeConnectionComponentBase* Neighbor)
{
	if (Neighbor == nullptr)
	{
		return nullptr;
	}
	if (const AHypertubeRegulator* Regulator = Cast<AHypertubeRegulator>(Neighbor->GetOwner()))
	{
		Neighbor = GetEndOfRow(Regulator->mConnection0 == Neighbor ? Regulator->mConnection1 : Regulator->mConnection0)->GetConnection();
	}
	const AFGPipeHyperStart* Entrance = Neighbor != nullptr ? Cast<AFGPipeHyperStart>(Neighbor->GetOwner()) : nullptr;
	return IsValid(Entrance) && !Entrance->GetIsDismantled() ? Entrance->FindComponentByClass<UFGPowerConnectionComponent>() : nullptr;
}

float AHypertubeRegulator::GetModelDepth(const UClass* BuildingClass, const UFGPipeConnectionComponentBase* End)
{
	if (BuildingClass->IsChildOf<AFGPipeHyperStart>())
	{
		return EntranceDepth;
	}
	if (BuildingClass->IsChildOf<AFGBuildablePipeHyperJunction>())
	{
		// The connections are at different distances from the center, but all arms have the same length.
		const float Depth = JunctionArmLength - (End->GetConnectorLocation() - End->GetOwner()->GetActorLocation()).Size();
		// Leave junctions from other mods alone if their shape doesn't match.
		return Depth > 0.0f && Depth < MaxJunctionDepth ? Depth : 0.0f;
	}
	return 0.0f;
}

float AHypertubeRegulator::GetBuildLength(const UFGPipeConnectionComponentBase* Neighbor)
{
	return Neighbor != nullptr ? Length + GetModelDepth(Neighbor->GetOwner()->GetClass(), Neighbor) : Length;
}

float AHypertubeRegulator::FindReach(const UFGPipeConnectionComponentBase* End) const
{
	const UFGPipeConnectionComponentBase* Neighbor = End->GetConnection();
	if (Neighbor == nullptr)
	{
		return Length / 2.0f;
	}
	// Two regulators meet halfway. Anything else has a fixed end.
	const bool bRegulator = Cast<AHypertubeRegulator>(Neighbor->GetOwner()) != nullptr;
	const float Distance = bRegulator ? (Neighbor->GetOwner()->GetActorLocation() - GetActorLocation()).Size() / 2.0f
									  : (Neighbor->GetConnectorLocation() - GetActorLocation()) | End->GetConnectorNormal();
	return FMath::Clamp(Distance, Length / 2.0f, MaxReach);
}

void AHypertubeRegulator::SetReach(float NewReach0, float NewReach1)
{
	if (FMath::IsNearlyEqual(NewReach0, Reach0, 0.5f) && FMath::IsNearlyEqual(NewReach1, Reach1, 0.5f))
	{
		return;
	}
	Reach0 = NewReach0;
	Reach1 = NewReach1;

	const FVector Start(-Reach0, 0.0f, 0.0f);
	const FVector End(Reach1, 0.0f, 0.0f);
	mConnection0->SetRelativeLocation(Start);
	mConnection1->SetRelativeLocation(End);
	mSplineComponent->SetSplinePoints({Start, End}, ESplineCoordinateSpace::Local);
	TubeCollisionBox->SetRelativeLocation((Start + End) / 2.0f);
	TubeCollisionBox->SetBoxExtent(FVector((Reach0 + Reach1) / 2.0f, TubeRadius, TubeRadius));

	ChangeMesh(TubeSections[0], [this, Start]()
	{
		TubeSections[0]->SetRelativeLocation(Start);
		TubeSections[0]->SetRelativeScale3D(FVector(Reach0 / TubeSectionLength, 1.0f, 1.0f));
	});
	ChangeMesh(TubeSections[1], [this]()
	{
		TubeSections[1]->SetRelativeLocation(FVector::ZeroVector);
		TubeSections[1]->SetRelativeScale3D(FVector(Reach1 / TubeSectionLength, 1.0f, 1.0f));
	});
}

void AHypertubeRegulator::AdaptToNeighbors()
{
	// Don't change the model during the dismantle effect.
	if (!GetIsDismantled())
	{
		SetReach(FindReach(mConnection0), FindReach(mConnection1));
		UpdatePowerSource();
	}
}

void AHypertubeRegulator::UpdatePowerSource()
{
	// With a power line attached, using the entrance too would join two power grids.
	EntrancePower = nullptr;
	if (PowerInput->GetNumConnections() == 0)
	{
		UFGPowerConnectionComponent* Found = FindEntrancePower(mConnection0->GetConnection());
		EntrancePower = Found != nullptr ? Found : FindEntrancePower(mConnection1->GetConnection());
	}
	// This also stops players from attaching a power line.
	PowerInput->SetIsHidden(IsPoweredByEntrance());
	SetHousing(HousingMesh, !IsPoweredByEntrance());

	// The power grid doesn't know this regulator before BeginPlay.
	if (HasActorBegunPlay() && HasAuthority())
	{
		UpdateHiddenConnection();
	}
}

void AHypertubeRegulator::UpdateHiddenConnection()
{
	UFGPowerConnectionComponent* Wanted = EntrancePower.Get();
	TArray<UFGCircuitConnectionComponent*> Connected;
	PowerInput->GetHiddenConnections(Connected);
	for (UFGCircuitConnectionComponent* Other : Connected)
	{
		if (Other != nullptr && Other != Wanted)
		{
			PowerInput->RemoveHiddenConnection(Other);
		}
	}
	// A regulator from a blueprint can have the connection without being on the circuit.
	if (Wanted != nullptr
		&& (!PowerInput->HasHiddenConnection(Wanted) || !PowerInput->IsConnected() || PowerInput->GetCircuitID() != Wanted->GetCircuitID()))
	{
		PowerInput->AddHiddenConnection(Wanted);
	}
}

void AHypertubeRegulator::BeginPlay()
{
	PowerInput->SetPowerInfo(GetPowerInfo());
	Settings = Settings.GetSanitized();
	// Must run before the parent class shows the model.
	AdaptToNeighbors();
	Super::BeginPlay();
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, this, &AHypertubeRegulator::AdaptToNeighbors, AdaptInterval, true);
	if (GetNetMode() != NM_DedicatedServer)
	{
		LoadWhoosh();
	}
	if (HasAuthority())
	{
		// Wait a tick: the build gun may still set connections, and in a save the tubes may start after this.
		GetWorldTimerManager().SetTimerForNextTick(this, &AHypertubeRegulator::ConnectOpenEnds);
	}
}

void AHypertubeRegulator::ConnectOpenEnds()
{
	if (GetIsDismantled())
	{
		return;
	}
	for (UFGPipeConnectionComponentBase* End : {mConnection0.Get(), mConnection1.Get()})
	{
		if (End->GetConnection() != nullptr)
		{
			continue;
		}
		if (UFGPipeConnectionComponentBase* Other = HypertubeJoin::FindFreeEndAt(End))
		{
			HypertubeJoin::Connect(End, Other);
			UE_LOG(LogHypertubeRegulator, Log, TEXT("%s: connected an open end to %s"), *GetName(), *Other->GetOwner()->GetName());
		}
	}
	AdaptToNeighbors();
}

void AHypertubeRegulator::OnWindowClosed()
{
	WindowCloseTime = GetWorld()->GetRealTimeSeconds();
}

void AHypertubeRegulator::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHypertubeRegulator, Settings);
}

float AHypertubeRegulator::GetProducingPowerConsumptionBase() const
{
	return ActivePowerConsumption;
}

void AHypertubeRegulator::OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	// One key opens and closes the window, so without this a single press could do both.
	if (GetWorld()->GetRealTimeSeconds() - WindowCloseTime >= ReopenDelay)
	{
		Super::OnUse_Implementation(byCharacter, state);
	}
}

void AHypertubeRegulator::Dismantle_Implementation()
{
	const bool bFirstCall = !GetIsDismantled();
	if (HasAuthority() && bFirstCall)
	{
		// Join needs to know both neighbors.
		ConnectOpenEnds();

		// The regulator or its neighbors may be gone when the timer fires.
		TWeakObjectPtr<UFGPipeConnectionComponentBase> End0 = mConnection0->GetConnection();
		TWeakObjectPtr<UFGPipeConnectionComponentBase> End1 = mConnection1->GetConnection();
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(
			Timer, FTimerDelegate::CreateLambda([End0, End1]() { HypertubeJoin::Join(End0.Get(), End1.Get()); }), JoinDelay, false);
	}
	Super::Dismantle_Implementation();
	if (HasAuthority())
	{
		// The actor stays for the dismantle effect. Free the tubes now so they can be used right away.
		mConnection0->ClearConnection();
		mConnection1->ClearConnection();
	}
}

void AHypertubeRegulator::GetDismantleRefund_Implementation(TArray<FInventoryStack>& out_refund, bool noBuildCostEnabled) const
{
	if (HypertubeJoin::CanJoin(mConnection0->GetConnection(), mConnection1->GetConnection()))
	{
		// The parent class also refunds the tube section this replaced, but Join puts that back.
		AFGBuildableFactory::GetDismantleRefund_Implementation(out_refund, noBuildCostEnabled);
		return;
	}
	Super::GetDismantleRefund_Implementation(out_refund, noBuildCostEnabled);
}

bool AHypertubeRegulator::CanUseFactoryClipboard_Implementation()
{
	return true;
}

TSubclassOf<UObject> AHypertubeRegulator::GetClipboardMappingClass_Implementation()
{
	return StaticClass();
}

UFGFactoryClipboardSettings* AHypertubeRegulator::CopySettings_Implementation()
{
	UHypertubeRegulatorClipboard* Clipboard = NewObject<UHypertubeRegulatorClipboard>(GetTransientPackage());
	Clipboard->Settings = Settings;
	return Clipboard;
}

bool AHypertubeRegulator::PasteSettings_Implementation(UFGFactoryClipboardSettings* factoryClipboard, AFGPlayerController* player)
{
	const UHypertubeRegulatorClipboard* Clipboard = Cast<UHypertubeRegulatorClipboard>(factoryClipboard);
	if (Clipboard == nullptr)
	{
		return false;
	}
	RequestSettings(player, Clipboard->Settings);
	return true;
}

EPipeHyperEnterResult AHypertubeRegulator::OnPipeEnterReal(AFGCharacterPlayer* charPlayer,
	UFGPipeConnectionComponentBase* connectionEnteredThrough, FFGDynamicStruct& outPipeData, const FFGDynamicStruct& predictionPipeData)
{
	// The parent function turns players back when there is no power.
	mTravelingPlayers.AddUnique(charPlayer);
	PlayersToRegulate.AddUnique(charPlayer);
	return EPipeHyperEnterResult::PHR_Success;
}

void AHypertubeRegulator::OnPipeMoveStep(AFGCharacterPlayer* charPlayer, const FFGDynamicStruct& pipeData, float stepLength,
	const FPlayerPipeHyperData& pipeTravelData, float& pipeVelocityReal, float& pipeTempMinSpeed)
{
	// The parent function adds its own boost.
	Regulate(charPlayer, pipeVelocityReal);
}

void AHypertubeRegulator::OnPipeExitReal(AFGCharacterPlayer* charPlayer, FFGDynamicStruct& pipeData)
{
	// A fast player can pass through in one step, without a call to OnPipeMoveStep.
	if (UFGCharacterMovementComponent* Movement = charPlayer != nullptr ? charPlayer->GetFGMovementComponent() : nullptr)
	{
		Regulate(charPlayer, Movement->GetPipeHyperDataRef().mPipeVelocityReal);
	}
	Super::OnPipeExitReal(charPlayer, pipeData);
}

void AHypertubeRegulator::Regulate(AFGCharacterPlayer* Player, float& Velocity)
{
	if (PlayersToRegulate.Remove(Player) == 0 || !HasPower())
	{
		return;
	}

	const EHypertubeRegulatorDirection Direction =
		Velocity >= 0.0f ? EHypertubeRegulatorDirection::Orange : EHypertubeRegulatorDirection::Blue;
	const bool bOrange = Direction == EHypertubeRegulatorDirection::Orange;
	const float EntrySpeed = FMath::Abs(Velocity);
	const float ExitSpeed = GetExitSpeedInDirection(EntrySpeed, Direction);
	Velocity = bOrange ? ExitSpeed : -ExitSpeed;
	UE_LOG(LogHypertubeRegulator, Log, TEXT("%s, %s direction: %.0f km/h in, %.0f km/h out"), *GetName(),
		bOrange ? TEXT("orange") : TEXT("blue"), EntrySpeed / FHypertubeRegulatorRule::CmsPerKmh,
		ExitSpeed / FHypertubeRegulatorRule::CmsPerKmh);
	PlayWhoosh(Player);
	// For Blueprints that extend this class.
	OnPlayerBoosted_Cosmetic(Player);
}

void AHypertubeRegulator::LoadWhoosh()
{
	// The sound engine may not be running yet in LoadContent.
	WhooshSound = HypertubeRegulatorAssets::LoadAsset<UAkAudioEvent>(
		TEXT("/Game/WwiseAudio/Events/Buildable/Factory/HyperTube/SFX/Play_EnterTube.Play_EnterTube"));
}

void AHypertubeRegulator::PlayWhoosh(AFGCharacterPlayer* Player) const
{
	// Every machine simulates the ride, so no replication is needed.
	if (WhooshSound != nullptr && IsValid(Player))
	{
		int32 PlayingId = 0;
		UAkGameplayStatics::PostAkEvent(WhooshSound, Player, 0, FOnAkPostEventCallback(), TArray<FAkExternalSourceInfo>(), PlayingId);
	}
}

void AHypertubeRegulator::SetSettings(const FHypertubeRegulatorSettings& NewSettings)
{
	if (HasAuthority())
	{
		Settings = NewSettings.GetSanitized();
		FlushNetDormancy();
		ForceNetUpdate();
	}
}

TOptional<EHypertubeRegulatorDirection> AHypertubeRegulator::GetEnteringDirection() const
{
	const bool bEntranceAtEnd0 = FindEntrancePower(mConnection0->GetConnection()) != nullptr;
	const bool bEntranceAtEnd1 = FindEntrancePower(mConnection1->GetConnection()) != nullptr;
	if (bEntranceAtEnd0 == bEntranceAtEnd1)
	{
		return {};
	}
	return bEntranceAtEnd0 ? EHypertubeRegulatorDirection::Orange : EHypertubeRegulatorDirection::Blue;
}

void AHypertubeRegulator::SelectDefaultSettings()
{
	const TOptional<EHypertubeRegulatorDirection> Entering = GetEnteringDirection();
	// Keep settings that the player chose or copied onto the regulator.
	if (Entering.IsSet() && Settings == FHypertubeRegulatorSettings())
	{
		SetSettings(FHypertubeRegulatorSettings::MakeEntranceDefault(Entering.GetValue()));
	}
}

void AHypertubeRegulator::SelectDefaultSettingsInRow(UFGPipeConnectionComponentBase* End)
{
	for (int32 Step = 0; Step < MaxRowLength && End != nullptr; ++Step)
	{
		AHypertubeRegulator* Regulator = Cast<AHypertubeRegulator>(End->GetOwner());
		if (Regulator == nullptr)
		{
			break;
		}
		Regulator->SelectDefaultSettings();
		End = (Regulator->mConnection0 == End ? Regulator->mConnection1 : Regulator->mConnection0)->GetConnection();
	}
}

void AHypertubeRegulator::RequestSettings(AFGPlayerController* Player, const FHypertubeRegulatorSettings& NewSettings)
{
	if (HasAuthority())
	{
		SetSettings(NewSettings);
	}
	else if (UHypertubeRegulatorRCO* Rco = Player != nullptr ? Player->GetRemoteCallObjectOfClass<UHypertubeRegulatorRCO>() : nullptr)
	{
		Rco->Server_SetRegulatorSettings(this, NewSettings);
	}
}

float AHypertubeRegulator::GetExitSpeed(float EntrySpeed, const UFGPipeConnectionComponentBase* EnteredThrough) const
{
	return GetExitSpeedInDirection(
		EntrySpeed, EnteredThrough == mConnection1 ? EHypertubeRegulatorDirection::Blue : EHypertubeRegulatorDirection::Orange);
}

float AHypertubeRegulator::GetExitSpeedInDirection(float EntrySpeed, EHypertubeRegulatorDirection Direction) const
{
	return HasPower() ? Settings.GetRule(Direction).GetExitSpeed(EntrySpeed) : EntrySpeed;
}

#undef LOCTEXT_NAMESPACE
