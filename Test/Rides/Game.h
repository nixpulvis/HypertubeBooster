#pragma once
// Fakes for the parts of Unreal and the game that the regulator and Hypertube Stations use. See README.md.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <type_traits>
#include <vector>
using int32 = int32_t;
using uint8 = uint8_t;
using TCHAR = char;
constexpr uint8 MAX_uint8 = 255;
#define TEXT(x) x
#define INDEX_NONE (-1)
struct UFGPipeConnectionComponentBase;
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define GENERATED_BODY() public:
#define HYPERTUBEDESTINATIONS_API
#define UE_LOG(...)

template <class T>
std::remove_reference_t<T>&& MoveTemp(T&& t)
{
	return static_cast<std::remove_reference_t<T>&&>(t);
}

struct UObject
{
	int Rooted = 0;

	void AddToRoot() { ++Rooted; }

	virtual ~UObject() = default;
	bool bAlive = true;
	struct UWorld* GetWorld() const;
};

struct UClass
{
	int Rooted = 0;

	void AddToRoot() { ++Rooted; }

	const void* Obj = nullptr;
	int Kind = 0;

	template <class T>
	bool IsChildOf() const
	{
		return Kind != 0 && Kind == T::KindId;
	}
};

template <class T>
struct TObjectPtr
{
	T* Pointer = nullptr;
	TObjectPtr() = default;

	TObjectPtr(T* p) : Pointer(p) {}

	T* Get() const { return Pointer; }

	operator T*() const { return Pointer; }

	T* operator->() const { return Pointer; }

	T& operator*() const { return *Pointer; }
};

template <class T>
struct TWeakObjectPtr
{
	T* Pointer = nullptr;
	TWeakObjectPtr() = default;

	TWeakObjectPtr(T* p) : Pointer(p) {}

	T* Get() const { return Pointer; }

	bool IsValid() const { return Pointer; }

	bool operator<(const TWeakObjectPtr& o) const { return Pointer < o.Pointer; }

	bool operator==(const TWeakObjectPtr& o) const { return Pointer == o.Pointer; }
};

inline bool IsValid(const UObject* o)
{
	return o && o->bAlive;
}

template <class T>
bool IsValid(const TObjectPtr<T>& o)
{
	return IsValid((const UObject*)o.Get());
}

template <class T, class U>
T* Cast(U* o)
{
	return o ? dynamic_cast<T*>(o) : nullptr;
}

template <class T, class U>
const T* Cast(const U* o)
{
	return o ? dynamic_cast<const T*>(o) : nullptr;
}

template <class T, class U>
T* Cast(const TObjectPtr<U>& o)
{
	return Cast<T>(o.Get());
}

template <class T>
struct TArray
{
	std::vector<T> V;
	TArray() = default;

	TArray(std::initializer_list<T> l) : V(l) {}

	int32 AddUnique(T v)
	{
		auto i = std::find(V.begin(), V.end(), v);
		if (i != V.end())
		{
			return int32(i - V.begin());
		}
		return Add(std::move(v));
	}

	int32 Remove(const T& v)
	{
		auto n = V.size();
		V.erase(std::remove(V.begin(), V.end(), v), V.end());
		return int32(n - V.size());
	}

	int32 Num() const { return (int32)V.size(); }

	void Reserve(int32 n) { V.reserve(n); }

	int32 Add(T v)
	{
		V.push_back(std::move(v));
		return Num() - 1;
	}

	T& AddDefaulted_GetRef()
	{
		V.emplace_back();
		return V.back();
	}

	void Insert(const T& v, int32 i) { V.insert(V.begin() + i, v); }

	bool IsValidIndex(int32 i) const { return i >= 0 && i < Num(); }

	T& operator[](int32 i)
	{
		if (!IsValidIndex(i))
		{
			throw 1;
		}
		return V[i];
	}

	const T& operator[](int32 i) const
	{
		if (!IsValidIndex(i))
		{
			throw 1;
		}
		return V[i];
	}

	auto begin() { return V.begin(); }

	auto end() { return V.end(); }

	auto begin() const { return V.begin(); }

	auto end() const { return V.end(); }

	template <class F>
	void HeapPush(const T& v, F f)
	{
		V.push_back(v);
		std::push_heap(V.begin(), V.end(), [&](auto& a, auto& b) { return f(b, a); });
	}

	template <class F>
	void HeapPop(T& o, F f)
	{
		std::pop_heap(V.begin(), V.end(), [&](auto& a, auto& b) { return f(b, a); });
		o = V.back();
		V.pop_back();
	}

	template <class F>
	int32 RemoveAll(F f)
	{
		auto n = V.size();
		V.erase(std::remove_if(V.begin(), V.end(), f), V.end());
		return int32(n - V.size());
	}

	template <class F>
	bool ContainsByPredicate(F f) const
	{
		return std::any_of(V.begin(), V.end(), f);
	}

	template <class F>
	T* FindByPredicate(F f)
	{
		for (auto& x : V)
		{
			if (f(x))
			{
				return &x;
			}
		}
		return nullptr;
	}

	template <class F>
	const T* FindByPredicate(F f) const
	{
		for (auto& x : V)
		{
			if (f(x))
			{
				return &x;
			}
		}
		return nullptr;
	}

	template <class F>
	void Sort(F f)
	{
		std::sort(V.begin(), V.end(), f);
	}

	template <class F>
	void StableSort(F f)
	{
		std::stable_sort(V.begin(), V.end(), f);
	}
};

namespace Algo
{
template <class T>
void Reverse(TArray<T>& a)
{
	std::reverse(a.V.begin(), a.V.end());
}
}

template <class T>
struct TSet
{
	std::set<T> S;

	void Add(T v) { S.insert(v); }

	template <class U>
	bool Contains(U v) const
	{
		return S.count(T(v));
	}
};

template <class K, class W>
struct TMap
{
	std::map<K, W> M;

	W* Find(const K& k)
	{
		auto i = M.find(k);
		return i == M.end() ? nullptr : &i->second;
	}

	const W* Find(const K& k) const
	{
		auto i = M.find(k);
		return i == M.end() ? nullptr : &i->second;
	}

	W& FindOrAdd(const K& k) { return M[k]; }

	void Remove(const K& k) { M.erase(k); }

	void Empty() { M.clear(); }
};

template <class K, class W>
struct TPair
{
	K Key;
	W Value;
};

namespace ESearchCase
{
enum T
{
	IgnoreCase
};
}

struct FString
{
	std::string S;

	const char* operator*() const { return S.c_str(); }

	static FString Printf(const char* f, int i)
	{
		char b[99];
		snprintf(b, 99, f, i);
		return std::string(b);
	}

	FString() = default;

	FString(const char* s) : S(s) {}

	FString(std::string s) : S(std::move(s)) {}

	FString TrimStartAndEnd() const
	{
		auto a = S.find_first_not_of(' ');
		if (a == S.npos)
		{
			return {};
		}
		return S.substr(a, S.find_last_not_of(' ') - a + 1);
	}

	FString Left(int n) const { return S.substr(0, n); }

	int32 Len() const { return S.size(); }

	bool IsEmpty() const { return S.empty(); }

	bool Equals(const FString& o, ESearchCase::T) const { return S == o.S; }

	bool operator<(const FString& o) const { return S < o.S; }

	bool operator==(const FString& o) const { return S == o.S; }
};

struct FGuid
{
	int A = 0;

	static FGuid NewGuid()
	{
		static int n = 0;
		return {++n};
	}

	bool IsValid() const { return A != 0; }

	bool operator==(const FGuid& o) const { return A == o.A; }
};

struct FMath
{
	static bool IsFinite(float a) { return std::isfinite(a); }

	static float Clamp(float a, float l, float h) { return a < l ? l : a > h ? h : a; }

	static float Max(float a, float b) { return a > b ? a : b; }

	static float Min(float a, float b) { return a < b ? a : b; }

	static float Abs(float a) { return std::fabs(a); }

	static bool IsNearlyEqual(float a, float b, float t) { return std::fabs(a - b) <= t; }
};

struct FFakeDelegate
{
	template <class... A>
	void Broadcast(A&&...)
	{
	}
};

#define DECLARE_DYNAMIC_MULTICAST_DELEGATE(N) using N = FFakeDelegate

struct FVector
{
	float X = 0, Y = 0, Z = 0;

	float Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }

	static const FVector ZeroVector;

	FVector operator/(float k) const { return {X / k, Y / k, Z / k}; }

	FVector() = default;

	FVector(float x, float y, float z) : X(x), Y(y), Z(z) {}

	FVector operator-() const { return {-X, -Y, -Z}; }

	FVector(float a) : X(a), Y(a), Z(a) {}

	FVector operator*(const FVector& o) const { return {X * o.X, Y * o.Y, Z * o.Z}; }

	FVector operator-(const FVector& o) const { return {X - o.X, Y - o.Y, Z - o.Z}; }

	FVector operator*(float k) const { return {X * k, Y * k, Z * k}; }

	FVector operator+(const FVector& o) const { return {X + o.X, Y + o.Y, Z + o.Z}; }

	float operator|(const FVector& o) const { return X * o.X + Y * o.Y + Z * o.Z; }

	static const FVector RightVector, LeftVector, UpVector, DownVector, ForwardVector, BackwardVector;

	static float Dist(const FVector& a, const FVector& b)
	{
		return std::sqrt((a.X - b.X) * (a.X - b.X) + (a.Y - b.Y) * (a.Y - b.Y) + (a.Z - b.Z) * (a.Z - b.Z));
	}
};

inline const FVector FVector::RightVector{0, 1, 0}, FVector::LeftVector{0, -1, 0}, FVector::UpVector{0, 0, 1},
	FVector::DownVector{0, 0, -1}, FVector::ForwardVector{1, 0, 0}, FVector::BackwardVector{-1, 0, 0};
inline const FVector FVector::ZeroVector{};

namespace EComponentMobility
{
enum T
{
	Static,
	Movable
};
}
struct UStaticMesh;

struct FRotator
{
	float P, Y, R;
	FVector AX, AY;
};

struct FRotationMatrix
{
	FVector X, Y;

	static FRotationMatrix MakeFromXY(FVector x, FVector y) { return {x, y}; }

	FRotator Rotator() const { return {0, 0, 0, X, Y}; }
};

struct UActorComponent : UObject
{
	FVector Scale{1, 1, 1};
	int Mobility = 0;

	void SetMobility(int m) { Mobility = m; }

	void SetRelativeScale3D(FVector v) { Scale = v; }

	void SetRelativeLocation(FVector v) { RelativeLocation = v; }

	void SetRelativeRotation(FRotator r) { RelativeRotation = r; }

	void SetupAttachment(UObject*) {}

	FVector RelativeLocation;
	FRotator RelativeRotation{};
};

struct FTimerHandle
{
};

struct FTimerDelegate
{
	std::function<void()> F;

	template <class L>
	static FTimerDelegate CreateLambda(L l)
	{
		return {l};
	}
};

struct FTimerManager
{
	std::vector<std::function<void()>> Q;

	template <class T>
	void SetTimerForNextTick(T* o, void (T::*f)())
	{
		Q.push_back([=] { (o->*f)(); });
	}

	std::function<void()> Loop;

	template <class T>
	void SetTimer(FTimerHandle&, T* o, void (T::*f)(), float, bool)
	{
		Loop = [=]
		{
			(o->*f)();
		};
	}

	void SetTimer(FTimerHandle&, FTimerDelegate d, float, bool) { Q.push_back(d.F); }

	void Run()
	{
		auto q = std::move(Q);
		Q.clear();
		for (auto& f : q)
		{
			f();
		}
	}
};

struct AActor : UObject
{
	UClass Class;

	virtual int GetKind() const { return 0; }

	const UClass* GetClass()
	{
		Class.Kind = GetKind();
		return &Class;
	}

	FVector At;

	FVector GetActorLocation() const { return At; }

	FTimerManager Timers;

	FTimerManager& GetWorldTimerManager() { return Timers; }

	std::string GetName() const { return "A"; }
};

struct UFGPipeConnectionComponentBase : UActorComponent
{
	AActor* Owner = nullptr;
	UFGPipeConnectionComponentBase* Other = nullptr;
	FVector Location;
	FVector Normal;
	static inline std::vector<UFGPipeConnectionComponentBase*> Near;

	FVector GetConnectorNormal() const { return Normal; }

	void SetConnection(UFGPipeConnectionComponentBase* o)
	{
		if (Other || o->Other)
		{
			throw 2;
		}
		Other = o;
		o->Other = this;
	}

	void ClearConnection()
	{
		if (Other)
		{
			Other->Other = nullptr;
		}
		Other = nullptr;
	}

	static UFGPipeConnectionComponentBase* FindCompatibleOverlappingConnection(
		UFGPipeConnectionComponentBase* c, FVector l, const AActor*, float rad)
	{
		for (auto* n : Near)
		{
			if (n != c && FVector::Dist(n->Location, l) <= rad)
			{
				return n;
			}
		}
		return nullptr;
	}

	FVector GetConnectorLocation(bool = false) const { return Location; }

	AActor* GetOwner() const { return Owner; }

	UFGPipeConnectionComponentBase* GetConnection() const { return IsValid(Other) ? Other : nullptr; }
};

struct FFGPipeHyperJunctionPipeData
{
	int32 TravelRouteIndex = 0;
};

struct FFGPipeHyperJunctionPath
{
	TObjectPtr<UFGPipeConnectionComponentBase> Connection0, Connection1;
};

struct FFGDynamicStruct
{
	bool bSet = false;
	FFGPipeHyperJunctionPipeData D;

	template <class T>
	T* GetValuePtr()
	{
		return bSet ? &D : nullptr;
	}

	template <class T>
	const T* GetValuePtr() const
	{
		return bSet ? &D : nullptr;
	}
};
enum class EPipeHyperEnterResult
{
	PHR_Success,
	PHR_TurnBack
};
template <class F>
using TFunctionRef = std::function<F>;
struct AFGCharacterPlayer;

struct IFGPipeHyperInterface
{
	virtual ~IFGPipeHyperInterface() = default;
	virtual TArray<TPair<UFGPipeConnectionComponentBase*, float>> GetPossibleConnectionsToTransitionThrough(
		AFGCharacterPlayer*, UFGPipeConnectionComponentBase*) const = 0;
	virtual float GetLengthAlongPipe(AFGCharacterPlayer*, const FFGDynamicStruct&) = 0;
	virtual EPipeHyperEnterResult OnPipeEnterReal(
		AFGCharacterPlayer*, UFGPipeConnectionComponentBase*, FFGDynamicStruct&, const FFGDynamicStruct&) = 0;
	virtual UFGPipeConnectionComponentBase* GetConnectionToTransitThrough(AFGCharacterPlayer*, const FFGDynamicStruct&, float, float&) = 0;
};

struct FPlayerPipeHyperData
{
	TObjectPtr<AActor> mTravelingPipeHyperReal;
	FFGDynamicStruct mTravelingPipeHyperRealData;
	float mPipeProgressReal = 0, mPipeVelocityReal = 0, mPipeVelocity = 0, mPipeVelocityLast = 0;
};

struct UCharacterMovementComponent : UActorComponent
{
};

struct UFGCharacterMovementComponent : UCharacterMovementComponent
{
	AFGCharacterPlayer* OwningPlayer = nullptr;
	FPlayerPipeHyperData mPipeData;
	bool bIn = false;

	bool IsInHyperPipe() const { return bIn; }

	FPlayerPipeHyperData& GetPipeHyperDataRef() { return mPipeData; }

	AActor* GetTravelingPipeHyperActorReal() const { return mPipeData.mTravelingPipeHyperReal; }

	AActor* GetOwner() const;
	void PipeHyperForceExit(bool);
};

struct AFGCharacterPlayer : AActor
{
	UFGCharacterMovementComponent Move;
	std::map<UFGPipeConnectionComponentBase*, UFGPipeConnectionComponentBase*> History;

	AFGCharacterPlayer() { Move.OwningPlayer = this; }

	bool HasAuthority() const { return true; }

	UCharacterMovementComponent* GetCharacterMovement() { return &Move; }

	UFGCharacterMovementComponent* GetFGMovementComponent() { return &Move; }

	void Server_UpdateHyperJunctionOutputConnection(UFGPipeConnectionComponentBase* i, UFGPipeConnectionComponentBase* o)
	{
		History[i] = o;
	}

	AActor* Controller = nullptr;

	AActor* GetController() const { return Controller; }

	void Server_CycleHyperJunctionOutputConnection_Implementation(UFGPipeConnectionComponentBase*);
};

inline AActor* UFGCharacterMovementComponent::GetOwner() const
{
	return OwningPlayer;
}

struct AFGBuildable : AActor
{
	bool HasAuthority() const { return true; }

	void Dismantle_Implementation() {}
};

struct AFGBuildablePipeHyperJunction : AFGBuildable, IFGPipeHyperInterface
{
	static constexpr int KindId = 1;

	int GetKind() const override { return 1; }

	TArray<FFGPipeHyperJunctionPath> JunctionPaths;

	static UClass* StaticClass()
	{
		static UClass c;
		return &c;
	}

	TArray<TPair<UFGPipeConnectionComponentBase*, float>> GetPossibleConnectionsToTransitionThrough(
		AFGCharacterPlayer*, UFGPipeConnectionComponentBase*) const override;

	float GetLengthAlongPipe(AFGCharacterPlayer*, const FFGDynamicStruct&) override { return 4; }

	EPipeHyperEnterResult OnPipeEnterReal(
		AFGCharacterPlayer*, UFGPipeConnectionComponentBase*, FFGDynamicStruct&, const FFGDynamicStruct&) override;
	UFGPipeConnectionComponentBase* GetConnectionToTransitThrough(AFGCharacterPlayer*, const FFGDynamicStruct&, float, float&) override;
};

struct AFGBuildablePipeHyper : AFGBuildable, IFGPipeHyperInterface
{
	float mLength = 0;

	float GetLength() const { return mLength; }
};

// Reflection, only for the JunctionPaths property.
struct FProperty
{
};

struct FStructProperty : FProperty
{
};

struct FArrayProperty
{
	FStructProperty In;
	FProperty* Inner = &In;

	template <class T>
	T* ContainerPtrToValuePtr(AFGBuildablePipeHyperJunction* j)
	{
		return (T*)&j->JunctionPaths;
	}
};

template <class T>
T* FindFProperty(UClass*, const char*)
{
	static T p;
	return &p;
}

template <class T>
T* CastField(FProperty* p)
{
	return static_cast<T*>(p);
}

struct FScriptArrayHelper
{
	TArray<FFGPipeHyperJunctionPath>* A;

	FScriptArrayHelper(FArrayProperty*, void* p) : A((TArray<FFGPipeHyperJunctionPath>*)p) {}

	int32 Num() const { return A->Num(); }

	uint8_t* GetRawPtr(int32 i) { return (uint8_t*)&(*A)[i]; }
};

template <class T>
T* GetMutableDefault()
{
	static T t;
	return &t;
}
template <class F, F M>
struct THook;

template <class C, class R, class... A, R (C::*M)(A...)>
struct THook<R (C::*)(A...), M>
{
	using Orig = std::function<R(C*, A...)>;

	struct Scope
	{
		Orig O;
		bool bDone = false;
		std::conditional_t<std::is_void_v<R>, int, R> Res{};

		R operator()(C* c, A... a)
		{
			bDone = true;
			if constexpr (std::is_void_v<R>)
			{
				O(c, a...);
			}
			else
			{
				Res = O(c, a...);
				return Res;
			}
		}

		template <class X>
		void Override(X r)
		{
			bDone = true;
			Res = r;
		}
	};

	static inline std::function<void(Scope&, C*, A...)> H;

	static R Call(Orig o, C* c, A... a)
	{
		Scope s{o};
		if (H)
		{
			H(s, c, a...);
		}
		if (!s.bDone)
		{
			s(c, a...);
		}
		if constexpr (!std::is_void_v<R>)
		{
			return s.Res;
		}
	}
};

#define SUBSCRIBE_METHOD_VIRTUAL(M, CDO, ...)                                                                                              \
	(void)CDO;                                                                                                                             \
	THook<decltype(&M), &M>::H = __VA_ARGS__
#define SUBSCRIBE_METHOD(M, ...) THook<decltype(&M), &M>::H = __VA_ARGS__
#define SUBSCRIBE_METHOD_VIRTUAL_AFTER(M, CDO, ...) (void)CDO

struct IModuleInterface
{
	virtual ~IModuleInterface() = default;

	virtual void StartupModule() {}

	virtual void ShutdownModule() {}
};

#define IMPLEMENT_MODULE(C, N)                                                                                                             \
	IModuleInterface* MakeModule()                                                                                                         \
	{                                                                                                                                      \
		return new C;                                                                                                                      \
	}
#define WITH_EDITOR 0
enum class ESubsystemReplicationPolicy
{
	SpawnOnServer_Replicate
};

struct FLifetimeProperty
{
};

#define DOREPLIFETIME(a, b)

struct UFunctionLibrary : UObject
{
};

using UBlueprintFunctionLibrary = UFunctionLibrary;

struct AModSubsystem : AActor
{
	using Super = AModSubsystem;
	ESubsystemReplicationPolicy ReplicationPolicy;

	virtual void Init() {}

	bool HasAuthority() const { return true; }

	void ForceNetUpdate() {}

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>&) const {}
};

struct IFGSaveInterface
{
	virtual void PostLoadGame_Implementation(int32, int32) {}

	virtual void GatherDependencies_Implementation(TArray<UObject*>&) {}

	virtual bool ShouldSave_Implementation() const { return false; }

	virtual bool NeedTransform_Implementation() { return false; }
};

struct USubsystemActorManager : UObject
{
	static inline AActor* Actor = nullptr;

	template <class T>
	T* GetSubsystemActor()
	{
		return dynamic_cast<T*>(Actor);
	}
};

struct UWorld : UObject
{
	static inline double Now = 100;

	double GetRealTimeSeconds() const { return Now; }

	template <class T>
	T* GetSubsystem()
	{
		static T t;
		return &t;
	}
};

inline UWorld* UObject::GetWorld() const
{
	static UWorld w;
	return &w;
}

#define HYPERTUBEREGULATOR_API
#define LOCTEXT(k, t)                                                                                                                      \
	FText                                                                                                                                  \
	{                                                                                                                                      \
		t                                                                                                                                  \
	}

struct FText
{
	std::string S;

	static FText AsCultureInvariant(const char* s) { return {s}; }
};

template <class T>
struct TSubclassOf
{
	UClass* C = nullptr;
	TSubclassOf() = default;

	TSubclassOf(UClass* c) : C(c) {}
};

#define DECLARE_LOG_CATEGORY_EXTERN(...)
#define DEFINE_LOG_CATEGORY(...)
#define FAKE_CLASS                                                                                                                         \
	static UClass* StaticClass()                                                                                                           \
	{                                                                                                                                      \
		static UClass c;                                                                                                                   \
		return &c;                                                                                                                         \
	}

struct USceneComponent : UActorComponent
{
};

struct USplineComponent : USceneComponent
{
	TArray<FVector> Points;

	void SetSplinePoints(const TArray<FVector>& p, int) { Points = p; }
};

namespace ESplineCoordinateSpace
{
enum T
{
	Local
};
}

struct UBoxComponent : USceneComponent
{
	FVector Extent;

	void SetBoxExtent(FVector v) { Extent = v; }

	void SetCollisionProfileName(const char*) {}
};

static const char* CollisionProfileBuildingMesh = "BuildingMesh";

struct FBounds
{
	FVector BoxExtent;
};

struct UStaticMeshComponent : USceneComponent
{
	UStaticMesh* Mesh = nullptr;

	UStaticMesh* GetStaticMesh() const { return Mesh; }

	void SetStaticMesh(UStaticMesh* m) { Mesh = m; }
};

// Like the game, this doesn't allow changing the mesh while it is instanced.
struct UFGColoredInstanceMeshProxy : UStaticMeshComponent
{
	struct
	{
		int Id = -1;

		bool IsInstanced() const { return Id >= 0; }
	} mInstanceHandle;

	UStaticMesh* Drawn = nullptr;

	void SetInstanced(bool b)
	{
		mInstanceHandle.Id = b ? 1 : -1;
		Drawn = b ? Mesh : nullptr;
	}

	void SetStaticMesh(UStaticMesh* m)
	{
		if (mInstanceHandle.IsInstanced())
		{
			throw 7;
		}
		Mesh = m;
	}
};

template <class T>
struct TInlineComponentArray : TArray<T>
{
	template <class A>
	explicit TInlineComponentArray(const A*)
	{
	}
};

template <class T>
struct TOptional
{
	bool B = false;
	T V{};
	TOptional() = default;

	TOptional(const T& v) : B(true), V(v) {}

	bool IsSet() const { return B; }

	const T& GetValue() const { return V; }
};

enum
{
	NM_Standalone,
	NM_DedicatedServer
};

struct UFGPowerInfoComponent : UActorComponent
{
};

struct UFGCircuitConnectionComponent : USceneComponent
{
	int Wires = 0;
	bool Hidden = false;
	int Circuit = -1;
	static inline int Next = 0, Adds = 0;
	TArray<UFGCircuitConnectionComponent*> Links;

	int GetNumConnections() const { return Wires; }

	void SetIsHidden(bool h) { Hidden = h; }

	int IsConnected() const { return Circuit != -1; }

	int GetCircuitID() const { return Circuit; }

	void GetHiddenConnections(TArray<UFGCircuitConnectionComponent*>& o) const
	{
		for (auto* l : Links)
		{
			o.Add(l);
		}
	}

	bool HasHiddenConnection(UFGCircuitConnectionComponent* c)
	{
		for (auto* l : Links)
		{
			if (l == c)
			{
				return true;
			}
		}
		return false;
	}

	static void Drop(TArray<UFGCircuitConnectionComponent*>& a, UFGCircuitConnectionComponent* c)
	{
		TArray<UFGCircuitConnectionComponent*> n;
		for (auto* l : a)
		{
			if (l != c)
			{
				n.Add(l);
			}
		}
		a = n;
	}

	void AddHiddenConnection(UFGCircuitConnectionComponent* c)
	{
		++Adds;
		if (!HasHiddenConnection(c))
		{
			Links.Add(c);
			c->Links.Add(this);
		}
		if (c->Circuit == -1)
		{
			c->Circuit = Circuit != -1 ? Circuit : Next++;
		}
		Circuit = c->Circuit;
	}

	void RemoveHiddenConnection(UFGCircuitConnectionComponent* c)
	{
		Drop(Links, c);
		Drop(c->Links, this);
		Circuit = -1;
	}
};

struct UFGPowerConnectionComponent : UFGCircuitConnectionComponent
{
	UFGPowerInfoComponent* Info = nullptr;

	void SetPowerInfo(UFGPowerInfoComponent* i) { Info = i; }
};

struct AFGPipeHyperStart : AFGBuildable
{
	static constexpr int KindId = 2;

	int GetKind() const override { return 2; }

	mutable UFGPowerConnectionComponent Power;
	bool bGone = false;

	template <class T>
	T* FindComponentByClass() const
	{
		return &Power;
	}

	bool GetIsDismantled() const { return bGone; }

	TObjectPtr<UFGPipeConnectionComponentBase> mConnection0;
};

struct FInventoryStack
{
	int N;
};

struct FBox
{
	FVector A, B;

	FVector GetSize() const { return B - A; }

	FVector GetExtent() const { return (B - A) * .5f; }

	FVector GetCenter() const { return (A + B) * .5f; }

	FBox() = default;

	FBox(FVector a, FVector b) : A(a), B(b) {}
};
enum class EClearanceType
{
	CT_Default,
	CT_Soft
};

struct FFGClearanceData
{
	EClearanceType Type;
	FBox ClearanceBox;
};

struct UStaticMesh : UObject
{
	FBox GetBoundingBox() const { return {{10, -79.4f, -79.4f}, {110, 79.4f, 79.4f}}; }
};

template <class T>
T* LoadObject(UObject*, const char* p)
{
	static std::map<std::string, T> t;
	return &t[p];
}

struct FUseState
{
};

struct AFGHologram : AActor
{
};

struct AFGPipeHyperAttachmentHologram : AFGHologram
{
	FAKE_CLASS
};

struct UFGFactoryClipboardSettings : UObject
{
};

struct UFGInteractWidget : UObject
{
	FAKE_CLASS
};

struct AFGHUD : AActor
{
	int Opened = 0;

	void OpenInteractUI(TSubclassOf<UFGInteractWidget>, UObject*) { ++Opened; }
};

struct APlayerController : AActor
{
	AFGHUD Hud;

	bool IsLocalPlayerController() const { return true; }

	AActor* GetHUD() { return &Hud; }
};

struct UFGRemoteCallObject : UObject
{
	using Super = UFGRemoteCallObject;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>&) const {}
};

struct AFGPlayerController : APlayerController
{
	UFGRemoteCallObject* Rco = nullptr;

	template <class T>
	T* GetRemoteCallObjectOfClass()
	{
		return dynamic_cast<T*>(Rco);
	}
};

inline UObject* GetTransientPackage()
{
	return nullptr;
}

template <class T>
T* NewObject(UObject*)
{
	static std::vector<std::unique_ptr<T>> All;
	All.push_back(std::make_unique<T>());
	return All.back().get();
}
// The regulator's parent class. How it moves players is an assumption.
using AFGBuildableFactory = struct FakeFactory;

struct FakeFactory : AFGBuildable
{
	mutable int R = 0;
	bool bDismantled = false;

	bool GetIsDismantled() const { return bDismantled; }

	virtual void Dismantle_Implementation() { bDismantled = true; }

	virtual void GetDismantleRefund_Implementation(TArray<FInventoryStack>& o, bool) const { o.Add({1}); }
};

struct AFGBuildablePipeHyperBooster : FakeFactory, IFGPipeHyperInterface
{
	using Super = AFGBuildablePipeHyperBooster;

	void GetDismantleRefund_Implementation(TArray<FInventoryStack>& o, bool) const override
	{
		o.Add({1});
		o.Add({2});
	}

	UFGPipeConnectionComponentBase End0, End1;
	USplineComponent Spline;
	USceneComponent Root;
	UFGPowerInfoComponent PowerInfo;
	std::vector<std::unique_ptr<UObject>> Subs;
	bool bPower = true, bAuthority = true;
	int BeginPlays = 0, Cosmetic = 0;
	TObjectPtr<UFGPipeConnectionComponentBase> mConnection0{&End0}, mConnection1{&End1};
	TObjectPtr<USplineComponent> mSplineComponent{&Spline};
	USceneComponent* RootComponent = &Root;
	FText mDisplayName, mDescription;
	TSubclassOf<AFGHologram> mHologramClass;
	bool mIsUseable = false;
	TSubclassOf<UFGInteractWidget> mInteractWidgetSoftClass;

	virtual float GetProducingPowerConsumptionBase() const { return -1; }

	float mPowerConsumption = 0, ActivePowerConsumption = 0, PipeVelocityBoostImpulse = 99;
	TArray<FFGClearanceData> mClearanceData;

	AFGBuildablePipeHyperBooster() { End0.Owner = End1.Owner = this; }

	AFGBuildablePipeHyperBooster(const AFGBuildablePipeHyperBooster&) = delete;

	template <class T>
	T* CreateDefaultSubobject(const char*)
	{
		auto p = std::make_unique<T>();
		auto r = p.get();
		Subs.push_back(std::move(p));
		return r;
	}

	FAKE_CLASS
	int Net = NM_Standalone;

	int GetNetMode() const { return Net; }

	bool HasAuthority() const { return bAuthority; }

	bool HasPower() const { return Factory_HasPower(); }

	bool Factory_HasPower() const { return bPower; }

	UFGPowerInfoComponent* GetPowerInfo() { return &PowerInfo; }

	void FlushNetDormancy() {}

	void ForceNetUpdate() {}

	void OnPlayerBoosted_Cosmetic(AFGCharacterPlayer*) { ++Cosmetic; }

	bool HasActorBegunPlay() const { return BeginPlays > 0; }

	virtual void BeginPlay() { ++BeginPlays; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>&) const {}

	virtual bool IsUseable_Implementation() const { return false; }

	int Uses = 0;

	virtual void OnUse_Implementation(AFGCharacterPlayer*, const FUseState&) { ++Uses; }

	virtual bool CanUseFactoryClipboard_Implementation() { return false; }

	virtual TSubclassOf<UObject> GetClipboardMappingClass_Implementation() { return {}; }

	virtual UFGFactoryClipboardSettings* CopySettings_Implementation() { return nullptr; }

	virtual bool PasteSettings_Implementation(UFGFactoryClipboardSettings*, AFGPlayerController*) { return false; }

	TArray<TPair<UFGPipeConnectionComponentBase*, float>> GetPossibleConnectionsToTransitionThrough(
		AFGCharacterPlayer*, UFGPipeConnectionComponentBase* in) const override
	{
		TArray<TPair<UFGPipeConnectionComponentBase*, float>> r;
		r.Add({in == mConnection0.Get() ? mConnection1.Get() : mConnection0.Get(), 3});
		return r;
	}

	float GetLengthAlongPipe(AFGCharacterPlayer*, const FFGDynamicStruct&) override { return 3; }

	EPipeHyperEnterResult OnPipeEnterReal(
		AFGCharacterPlayer*, UFGPipeConnectionComponentBase*, FFGDynamicStruct&, const FFGDynamicStruct&) override
	{
		return bPower ? EPipeHyperEnterResult::PHR_Success : EPipeHyperEnterResult::PHR_TurnBack;
	}

	TArray<TWeakObjectPtr<AFGCharacterPlayer>> mTravelingPlayers;

	UFGPipeConnectionComponentBase* GetConnectionToTransitThrough(AFGCharacterPlayer*, const FFGDynamicStruct&, float d, float&) override
	{
		return d <= 0 ? mConnection0.Get() : mConnection1.Get();
	}

	virtual void OnPipeMoveStep(AFGCharacterPlayer*, const FFGDynamicStruct&, float, const FPlayerPipeHyperData&, float& v, float&)
	{
		v += v < 0 ? -PipeVelocityBoostImpulse : PipeVelocityBoostImpulse;
	}

	virtual void OnPipeExitReal(AFGCharacterPlayer*, FFGDynamicStruct&) {}
};

struct UAkAudioEvent : UObject
{
};

struct FOnAkPostEventCallback
{
};

struct FAkExternalSourceInfo
{
};

struct UAkGameplayStatics
{
	static inline int Posted = 0;
	static inline const void* LastActor = nullptr;

	template <class E, class A>
	static void* PostAkEvent(E&&, A* Actor, int, const FOnAkPostEventCallback&, const TArray<FAkExternalSourceInfo>&, int32&, bool = true)
	{
		++Posted;
		LastActor = Actor;
		return nullptr;
	}
};

struct AHypertubeRegulatorHologram : AFGPipeHyperAttachmentHologram
{
	FAKE_CLASS
};

struct UHypertubeRegulatorWidget : UFGInteractWidget
{
	FAKE_CLASS
};
