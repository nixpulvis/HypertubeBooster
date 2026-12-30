// Fakes for the build gun, on top of Tubes/Game.h, which is TubeGame.h here. See README.md.
#pragma once
#include <functional>
#include "TubeGame.h"
#include <set>
#define UCLASS(...)
#define GENERATED_BODY() public:
#define HYPERTUBEREGULATOR_API
constexpr int INDEX_NONE = -1;

template <class T, class U>
T* Cast(const TObjectPtr<U>& p)
{
	return dynamic_cast<T*>(p.Get());
}

using FEnd = UFGPipeConnectionComponentBase;

template <class T>
struct TSet
{
	std::set<T> Items;

	void Add(T t) { Items.insert(t); }
};

struct FActorInstanceHandle
{
	AActor* A = nullptr;

	FActorInstanceHandle(AActor* a = nullptr) : A(a) {}
};

struct FHitResult
{
	FActorInstanceHandle HitObjectHandle;
	FVector ImpactPoint, Location;
	FHitResult() = default;

	FHitResult(AActor* a, FVector p) : HitObjectHandle(a), ImpactPoint(p), Location(p) {}

	AActor* GetActor() const { return HitObjectHandle.A; }
};
struct AFGPipeHyperAttachmentHologram;

struct FBuildClass
{
	bool bEntrance = false;

	template <class T>
	bool IsChildOf() const
	{
		return bEntrance && std::is_same_v<T, AFGPipeHyperStart>;
	}
};

struct AHypertubeRegulator : AFGBuildablePipeHyperAttachment
{
	static constexpr float Length = 300;
	bool bOnEntrance = false;
	int Updates = 0;

	static const void* FindEntrancePower(const FEnd* c)
	{
		if (!c)
		{
			return nullptr;
		}
		auto* n = dynamic_cast<AHypertubeRegulator*>(c->GetOwner());
		return n ? (n->bOnEntrance ? (void*)n : nullptr) : dynamic_cast<AFGPipeHyperStart*>(c->GetOwner());
	}

	void AdaptToNeighbors() { ++Updates; }

	/** True if both ends were connected when the defaults were selected. */
	bool bDefaultAfterConnections = false;

	void SelectDefaultSettings() { bDefaultAfterConnections = End0.Other && End1.Other; }

	/** The end from the last call, or null if it wasn't connected yet. */
	static inline FEnd* DefaultsEnd = nullptr;

	static void SelectDefaultSettingsInRow(FEnd* e) { DefaultsEnd = e->Other ? e : nullptr; }

	static float GetModelDepth(int, const FEnd*) { return 30.6f; }

	static float GetModelDepth(const FBuildClass*, const FEnd*) { return 65; }

	static float GetBuildLength(const FEnd* c) { return c && dynamic_cast<AFGPipeHyperStart*>(c->GetOwner()) ? 365 : 300; }

	static inline int Insulator = -1;

	static void SetPreviewHousing(const AFGPipeHyperAttachmentHologram*, bool b) { Insulator = b; }

	static FEnd* GetEndOfRow(FEnd* e)
	{
		for (int i = 0; i < 200; ++i)
		{
			auto* o = e->GetConnection();
			auto* n = o ? dynamic_cast<AHypertubeRegulator*>(o->GetOwner()) : nullptr;
			if (!n)
			{
				break;
			}
			e = &n->End0 == o ? &n->End1 : &n->End0;
		}
		return e;
	}
};

struct UFGCDInvalidPlacement
{
	static int StaticClass() { return 9; }
};
enum class EPipeAttachmentBuildStep
{
	PABS_PlacementAndDirection,
	PABS_AdjustRotation
};

struct FPreviewEnd : FEnd
{
	const FTransform* Actor;
	FTransform RelativeTransform;

	FTransform GetComponentTransform() const override { return RelativeTransform * *Actor; }
};

struct FBadList : std::vector<int>
{
	void Remove(int v) { std::erase(*this, v); }
};

struct AFGFactoryHologram
{
	union
	{
		FBadList Problems, mConstructDisqualifiers;
	};

	AFGFactoryHologram() : Problems() {}

	int GeneralChecks = 0, ParentChecks = 0, Snaps = 0;

	virtual ~AFGFactoryHologram() { Problems.~FBadList(); }

	virtual void CheckValidPlacement() { ++GeneralChecks; }

	void AddConstructDisqualifier(int d) { Problems.push_back(d); }
};

#define AFGPipeAttachmentHologram AFGPipeHyperAttachmentHologram
// Fakes for SML's hooks.
struct AFGPipeHyperAttachmentHologram;
struct AFGPipePartHologram;
using FPreview = AFGPipeHyperAttachmentHologram;

template <class R, class... A>
struct TScope
{
	std::function<R(A...)> F;
	bool Done = false;
	R Out{};

	void operator()(A... a)
	{
		Out = F(a...);
		Done = true;
	}
};

/** Hooks with the same name on different classes. Each lambda goes to the function that can take it. */
template <class... F>
struct THooks : F...
{
	using F::operator()...;

	template <class L>
	void operator=(L Lambda)
	{
		(Set<F>(Lambda), ...);
	}

	template <class T, class L>
	void Set(L& Lambda)
	{
		if constexpr (std::is_constructible_v<T, L>)
		{
			static_cast<T&>(*this) = Lambda;
		}
	}
};

inline std::function<void(TScope<bool, FPreview*, const FHitResult&>&, FPreview*, const FHitResult&)> Before_TrySnapToActor;
inline THooks<std::function<void(const bool&, FPreview*, const FHitResult&)>,
	std::function<void(const bool&, AFGPipePartHologram*, const FHitResult&)>>
	After_TrySnapToActor;
inline std::function<void(const AFGPipePartHologram*, AFGBuildable*)> After_ConfigureComponents;
inline std::function<void(const FPreview*, TSet<AActor*>&)> After_GetIgnoredClearanceActors;
inline std::function<void(FPreview*)> After_CheckValidPlacement;
inline std::function<void(TScope<int, const FPreview*, AFGBuildable*>&, const FPreview*, AFGBuildable*)> Before_ConfigureComponents;
#define SUBSCRIBE_UOBJECT_METHOD_AFTER(FEnd, M, ...) After_##M = __VA_ARGS__
#define SUBSCRIBE_UOBJECT_METHOD(FEnd, M, ...) Before_##M = __VA_ARGS__

struct AFGPipeHyperAttachmentHologram : AFGFactoryHologram
{
	int GetBuildClass() const { return 0; }

	FVector GetActorLocation() const { return Placement.L; }

	FQuat GetActorQuat() const { return Placement.Q; }

	void Sync()
	{
		for (auto& e : mPipeConnectionComponents)
		{
			auto t = e->GetComponentTransform();
			e->Location = t.L;
			e->Normal = t.Q.X;
		}
	}

	void SetActorLocation(FVector l)
	{
		Placement.L = l;
		Sync();
	}

	void SetActorRotation(FQuat q)
	{
		Placement.Q = q;
		Sync();
	}

	bool mAllowSnapToPipeline = true;
	float mSnappedPipeOffset = 0, mMinimumPipeSplitRemnantLength = 100;
	FVector mSnappedConnectionComponentForwardVector;
	float mPipeSpliceLength = 1;
	using Super = AFGPipeHyperAttachmentHologram;
	FTransform Placement;
	FPreviewEnd E0, E1;
	TArray<TObjectPtr<FPreviewEnd>> mPipeConnectionComponents;
	int mSnapConnectionIndex = 0;
	TObjectPtr<AFGBuildablePipeHyper> mSnappedPipe;
	TObjectPtr<FEnd> mSnappedConnectionComponent;
	EPipeAttachmentBuildStep mBuildStep = EPipeAttachmentBuildStep::PABS_PlacementAndDirection;

	AFGPipeHyperAttachmentHologram()
	{
		E0.Actor = E1.Actor = &Placement;
		E0.RelativeTransform = {{{-1, 0, 0}, {0, -1, 0}, {0, 0, 1}}, {-150, 0, 0}};
		E1.RelativeTransform = {{}, {150, 0, 0}};
		mPipeConnectionComponents = {&E0, &E1};
		Placement = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}, {77, -5, 9}};
	}

	FTransform GetActorTransform() const { return Placement; }

	void SetActorLocationAndRotation(FVector l, FQuat q) { Placement = {q, l}; }

	virtual bool IsValidHitActor(AActor*) const { return false; }

	virtual bool TrySnapToActor(const FHitResult&)
	{
		++Snaps;
		return false;
	}

	virtual bool DoMultiStepPlacement(bool) { return false; }

	virtual void GetIgnoredClearanceActors(TSet<AActor*>&) const {}

	mutable int Configured = 0;

	// Like the game, this connects the end at the snap end, and doesn't find the other one.
	virtual void ConfigureComponents(AFGBuildable* b) const
	{
		++Configured;
		if (mSnappedConnectionComponent)
		{
			auto* a = dynamic_cast<AFGBuildablePipeHyperAttachment*>(b);
			auto* e = mSnappedConnectionComponent.Get();
			if (e->GetConnection())
			{
				throw 4;
			}
			(mSnapConnectionIndex ? a->End1 : a->End0).SetConnection(e);
		}
	}

	virtual void CheckValidPlacement() override { ++ParentChecks; }
};

/** The preview of entrances and tube supports. */
struct AFGPipePartHologram : AFGFactoryHologram
{
	FBuildClass BuildClass;
	FTransform Placement;
	FPreviewEnd Snap;
	FEnd* mSnappedConnectionComponent = nullptr;

	AFGPipePartHologram() { Snap.Actor = &Placement; }

	const FBuildClass* GetBuildClass() const { return &BuildClass; }

	FEnd* GetSnapConnection() const { return const_cast<FPreviewEnd*>(&Snap); }

	FVector GetActorLocation() const { return Placement.L; }

	void SetActorLocation(FVector l)
	{
		Placement.L = l;
		Snap.Location = Snap.GetComponentTransform().L;
	}
};
