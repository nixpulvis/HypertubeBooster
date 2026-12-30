// Fakes for the parts of Unreal and the game that HypertubeJoin.cpp uses. See README.md.
#pragma once
#include <cmath>
#include <type_traits>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>
using int32 = int;
using uint8 = unsigned char;

struct FMath
{
	static float Abs(float a) { return std::fabs(a); }

	static float Min(float a, float b) { return a < b ? a : b; }

	static float Max(float a, float b) { return a > b ? a : b; }

	static int Max(int a, int b) { return a > b ? a : b; }
};

using TCHAR = char;
#define TEXT(x) x
#define UE_LOG(...) (++Logs)
inline int Logs = 0;

struct FVector
{
	double X = 0, Y = 0, Z = 0;

	FVector operator+(FVector o) const { return {X + o.X, Y + o.Y, Z + o.Z}; }

	FVector operator-(FVector o) const { return {X - o.X, Y - o.Y, Z - o.Z}; }

	FVector operator-() const { return {-X, -Y, -Z}; }

	FVector operator*(double k) const { return {X * k, Y * k, Z * k}; }

	void operator-=(FVector o) { *this = *this - o; }

	double operator|(FVector o) const { return X * o.X + Y * o.Y + Z * o.Z; }

	FVector operator^(FVector o) const { return {Y * o.Z - Z * o.Y, Z * o.X - X * o.Z, X * o.Y - Y * o.X}; }

	double Size() const { return std::sqrt(*this | *this); }

	FVector GetSafeNormal() const
	{
		double s = Size();
		return s < 1e-8 ? FVector{} : *this * (1 / s);
	}
};

struct FQuat
{
	FVector X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};

	FVector Rot(FVector v) const { return X * v.X + Y * v.Y + Z * v.Z; }

	FQuat operator*(const FQuat& b) const { return {Rot(b.X), Rot(b.Y), Rot(b.Z)}; }

	static FQuat FindBetweenNormals(FVector a, FVector b)
	{
		FVector k = a ^ b;
		double c = a | b, s2 = k | k;
		auto R = [&](FVector v)
		{
			if (s2 < 1e-14)
			{
				return c > 0 ? v : -v;
			}
			return v * c + (k ^ v) + k * ((k | v) * ((1 - c) / s2));
		};
		return {R({1, 0, 0}), R({0, 1, 0}), R({0, 0, 1})};
	}

	FQuat Inv() const { return {{X.X, Y.X, Z.X}, {X.Y, Y.Y, Z.Y}, {X.Z, Y.Z, Z.Z}}; }
};

// Like Unreal, A * B applies A first.
struct FTransform
{
	FQuat Q;
	FVector L;
	FTransform() = default;

	FTransform(FQuat q, FVector l) : Q(q), L(l) {}

	explicit FTransform(FVector l, double Yaw = 0) : Q{{cos(Yaw), sin(Yaw), 0}, {-sin(Yaw), cos(Yaw), 0}, {0, 0, 1}}, L(l) {}

	FVector TransformVector(FVector v) const { return Q.Rot(v); }

	FVector TransformPosition(FVector v) const { return Q.Rot(v) + L; }

	FTransform operator*(const FTransform& b) const { return {{b.Q.Rot(Q.X), b.Q.Rot(Q.Y), b.Q.Rot(Q.Z)}, b.TransformPosition(L)}; }

	FTransform Inverse() const
	{
		FQuat i = Q.Inv();
		return {i, -i.Rot(L)};
	}

	FTransform GetRelativeTransform(const FTransform& o) const { return *this * o.Inverse(); }

	FVector GetLocation() const { return L; }

	FQuat GetRotation() const { return Q; }
};

struct FRotationMatrix
{
	FQuat Q;

	static FRotationMatrix MakeFromXZ(FVector x, FVector z)
	{
		x = x.GetSafeNormal();
		if (std::fabs(x | z.GetSafeNormal()) > .999)
		{
			z = std::fabs(x.Z) < .9 ? FVector{0, 0, 1} : FVector{1, 0, 0};
		}
		FVector y = (z ^ x).GetSafeNormal();
		return {{x, y, x ^ y}};
	}

	FQuat ToQuat() const { return Q; }
};

struct FSplinePointData
{
	FVector Location, ArriveTangent, LeaveTangent;
};

template <class T>
struct TObjectPtr
{
	T* Pointer = nullptr;

	TObjectPtr(T* p = nullptr) : Pointer(p) {}

	operator T*() const { return Pointer; }

	T* operator->() const { return Pointer; }

	T* Get() const { return Pointer; }
};

template <class T>
struct TArray
{
	bool IsValidIndex(int i) const { return i >= 0 && i < this->Num(); }

	std::vector<T> V;
	TArray() = default;

	TArray(std::initializer_list<T> l) : V(l) {}

	int32 Num() const { return V.size(); }

	bool Contains(const T& t) const
	{
		for (auto& x : V)
		{
			if (x == t)
			{
				return true;
			}
		}
		return false;
	}

	void Add(const T& t) { V.push_back(t); }

	void Append(const TArray& o) { V.insert(V.end(), o.V.begin(), o.V.end()); }

	T& Last() { return V.back(); }

	const T& Last() const { return V.back(); }

	T& operator[](int i) { return V.at(i); }

	const T& operator[](int i) const { return V.at(i); }

	auto begin() { return V.begin(); }

	auto end() { return V.end(); }

	auto begin() const { return V.begin(); }

	auto end() const { return V.end(); }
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

struct FSubclass
{
	int V = 0;
	FSubclass() = default;

	FSubclass(int v) : V(v) {}

	FSubclass(std::nullptr_t) {}

	operator int() const { return V; }
};
template <class T>
using TSubclassOf = FSubclass;
struct UFGConstructDisqualifier;
struct UFGRecipe;

struct UObject
{
	virtual ~UObject() = default;
	bool Alive = true;
};

inline bool IsValid(const UObject* o)
{
	return o && o->Alive;
}

template <class T, class U>
T* Cast(U* o)
{
	return dynamic_cast<T*>(o);
}

template <class T, class U>
const T* Cast(const U* o)
{
	return dynamic_cast<const T*>(o);
}

struct UClass
{
	int Rooted = 0;

	void AddToRoot() { ++Rooted; }
};

struct UWorld
{
};

struct FFactoryCustomizationData
{
	int Color = 0;
};

struct AFGBlueprintProxy
{
};
struct AFGBuildable;

struct AFGBuildableBlueprintDesigner
{
	int Known = 0;

	void OnBuildableConstructedInsideDesigner(AFGBuildable*) { ++Known; }
};
struct UFGConnectionComponent;

struct AFGBuildablePassthrough : UObject
{
	UFGConnectionComponent *Top = nullptr, *Bottom = nullptr;

	template <class T>
	T* GetTopSnappedConnection()
	{
		return Top;
	}

	void SetTopSnappedConnection(UFGConnectionComponent* c) { Top = c; }

	void SetBottomSnappedConnection(UFGConnectionComponent* c) { Bottom = c; }
};

struct AActor : UObject
{
	FTransform T;

	FVector GetActorUpVector() const { return {0, 0, 1}; }

	FTransform GetActorTransform() const { return T; }
};

struct UFGConnectionComponent : UObject
{
};

struct UFGPipeConnectionComponentBase : UFGConnectionComponent
{
	FVector Normal;

	FVector GetConnectorNormal() const { return Normal; }

	AActor* Owner = nullptr;
	UFGPipeConnectionComponentBase* Other = nullptr;
	FVector Location;

	AActor* GetOwner() const { return Owner; }

	UFGPipeConnectionComponentBase* GetConnection() const { return IsValid(Other) ? Other : nullptr; }

	void SetConnection(UFGPipeConnectionComponentBase* x)
	{
		if (Other || x->Other)
		{
			throw 1;
		}
		Other = x;
		x->Other = this;
	}

	void ClearConnection()
	{
		if (Other)
		{
			Other->Other = nullptr;
		}
		Other = nullptr;
	}

	virtual FTransform GetComponentTransform() const { return {}; }

	FVector GetConnectorLocation() const { return Location; }

	UWorld* GetWorld() const { return nullptr; }
};

struct AFGBuildable : AActor
{
	bool bDismantled = false, bAboutToBeDismantled = false;
	int Recipe = 0;
	FFactoryCustomizationData Customization;
	AFGBuildableBlueprintDesigner* Designer = nullptr;
	AFGBlueprintProxy* Proxy = nullptr;
	UWorld W;
	UClass* Class;

	bool GetIsDismantled() const { return bDismantled; }

	bool IsAboutToBeDismantled() const { return bAboutToBeDismantled; }

	UClass* GetClass() const { return Class; }

	UWorld* GetWorld() const { return nullptr; }

	int GetBuiltWithRecipe() const { return Recipe; }

	void SetBuiltWithRecipe(int r) { Recipe = r; }

	AFGBuildableBlueprintDesigner* GetBlueprintDesigner() const { return Designer; }

	void SetInsideBlueprintDesigner(AFGBuildableBlueprintDesigner* d) { Designer = d; }

	AFGBlueprintProxy* GetBlueprintProxy() const { return Proxy; }

	void SetBlueprintProxy(AFGBlueprintProxy* p) { Proxy = p; }

	FFactoryCustomizationData& GetCustomizationData_Native() { return Customization; }

	const FFactoryCustomizationData& GetCustomizationData_Native() const { return Customization; }

	void SetCustomizationData_Native(FFactoryCustomizationData c) { Customization = c; }
};

inline UClass TubeClass, OtherClass;

template <class T>
UClass* LoadClass(void*, const char*)
{
	return &TubeClass;
}

struct AFGBuildablePipeHyper : AFGBuildable
{
	UFGPipeConnectionComponentBase End0, End1;
	TArray<FSplinePointData> Points;
	TArray<TObjectPtr<AFGBuildablePassthrough>> Holes;
	bool Begun = false;
	double Length = 0;

	AFGBuildablePipeHyper()
	{
		End0.Owner = End1.Owner = this;
		Class = &TubeClass;
	}

	UFGPipeConnectionComponentBase* GetConnection0() const { return const_cast<UFGPipeConnectionComponentBase*>(&End0); }

	UFGPipeConnectionComponentBase* GetConnection1() const { return const_cast<UFGPipeConnectionComponentBase*>(&End1); }

	const TArray<FSplinePointData>& GetSplinePointData() const { return Points; }

	TArray<FSplinePointData>* GetMutableSplinePointData() { return &Points; }

	TArray<AFGBuildablePassthrough*> GetSnappedPassthroughs()
	{
		TArray<AFGBuildablePassthrough*> r;
		for (auto h : Holes)
		{
			r.Add(h.Get());
		}
		return r;
	}

	FVector At(double t) const
	{
		int i = std::min(int(t), Points.Num() - 2);
		t -= i;
		auto &p = Points[i], &q = Points[i + 1];
		double a = t * t, b = a * t;
		return T.TransformPosition(
			p.Location * (2 * b - 3 * a + 1) + p.LeaveTangent * (b - 2 * a + t) + q.Location * (3 * a - 2 * b) + q.ArriveTangent * (b - a));
	}

	float GetLength() const { return Length; }

	int GetDismantleRefundReturnsMultiplier() const { return std::max(1, int(Length / 400)); }

	static UClass* StaticClass() { return nullptr; }

	bool bDeferBeginPlay = false, Finished = false;

	// The ends have no location before this, and the game doesn't allow starting twice.
	void FinishSpawning(FTransform t, bool)
	{
		T = t;
		Finished = true;
		End0.Location = End1.Location = {1e7, 1e7, 1e7};
		if (!bDeferBeginPlay)
		{
			Start();
		}
	}

	void DeferredBeginPlay()
	{
		if (!Finished || !bDeferBeginPlay)
		{
			throw 2;
		}
		Start();
	}

	void Start()
	{
		if (Begun)
		{
			throw 3;
		}
		Begun = true;
		End0.Normal = -T.TransformVector(Points[0].LeaveTangent).GetSafeNormal();
		End1.Normal = T.TransformVector(Points.Last().ArriveTangent).GetSafeNormal();
		End0.Location = T.TransformPosition(Points[0].Location);
		End1.Location = T.TransformPosition(Points.Last().Location);
		Length = 0;
		int n = (Points.Num() - 1) * 200;
		FVector p = At(0);
		for (int i = 1; i <= n; ++i)
		{
			auto q = At(i / 200.);
			Length += (q - p).Size();
			p = q;
		}
	}

	void Destroy() { Alive = End0.Alive = End1.Alive = false; }
};

struct AFGBuildableSubsystem
{
	static inline std::vector<std::unique_ptr<AFGBuildablePipeHyper>> All;

	static AFGBuildableSubsystem* Get(UWorld*)
	{
		static AFGBuildableSubsystem s;
		return &s;
	}

	static inline bool bFailToSpawn = false;

	AFGBuildable* BeginSpawnBuildable(UClass* c, FTransform t)
	{
		if (bFailToSpawn)
		{
			return nullptr;
		}
		All.push_back(std::make_unique<AFGBuildablePipeHyper>());
		All.back()->Class = c;
		All.back()->T = t;
		return All.back().get();
	}
};

// For TActorIterator. Tests register everything except tubes here.
inline std::vector<AActor*> Actors;

template <class T>
struct TActorIterator
{
	std::vector<T*> L;
	size_t I = 0;

	explicit TActorIterator(UWorld*)
	{
		if constexpr (std::is_same_v<T, AFGBuildablePipeHyper>)
		{
			for (auto& p : AFGBuildableSubsystem::All)
			{
				if (p->Alive)
				{
					L.push_back(p.get());
				}
			}
		}
		else
		{
			for (auto* a : Actors)
			{
				if (auto* t = dynamic_cast<T*>(a))
				{
					L.push_back(t);
				}
			}
		}
	}

	explicit operator bool() const { return I < L.size(); }

	T* operator*() const { return L[I]; }

	void operator++() { ++I; }
};

using AFGBuildablePipeBase = AFGBuildablePipeHyper;

struct FArrayProperty
{
	template <class T>
	T* ContainerPtrToValuePtr(AFGBuildablePipeHyper* p)
	{
		return &p->Holes;
	}
};

template <class T>
T* FindFProperty(UClass*, const char*)
{
	static T t;
	return &t;
}

struct AFGPipeHyperStart : AFGBuildable
{
	UFGPipeConnectionComponentBase* mConnection0 = nullptr;
};

struct AFGBuildablePipeHyperAttachment : AFGBuildable
{
	UFGPipeConnectionComponentBase End0, End1;

	AFGBuildablePipeHyperAttachment() { End0.Owner = End1.Owner = this; }

	UFGPipeConnectionComponentBase* GetConnection0() const { return const_cast<UFGPipeConnectionComponentBase*>(&End0); }

	UFGPipeConnectionComponentBase* GetConnection1() const { return const_cast<UFGPipeConnectionComponentBase*>(&End1); }

	int PipelineRecipe = 0, CostMultiplier = 0;

	void SetBuiltWithPipelineRecipe(int r) { PipelineRecipe = r; }

	void SetBuiltWithPipelineCostMultiplier(int m) { CostMultiplier = m; }
};

struct UFGCDPipeTooShort
{
	static int StaticClass() { return 1; }
};

struct UFGCDPipeAttachmentTooSharpTurn
{
	static int StaticClass() { return 2; }
};

inline std::vector<std::pair<const AActor*, UFGPipeConnectionComponentBase*>> Components;

template <class T>
struct TInlineComponentArray : TArray<T>
{
	explicit TInlineComponentArray(const AActor* a)
	{
		if (auto* t = dynamic_cast<const AFGBuildablePipeHyper*>(a))
		{
			this->Add(t->GetConnection0());
			this->Add(t->GetConnection1());
		}
		for (auto& [o, c] : Components)
		{
			if (o == a)
			{
				this->Add(c);
			}
		}
	}
};
