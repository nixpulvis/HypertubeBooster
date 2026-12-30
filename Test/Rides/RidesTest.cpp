// Tests the regulator, and rides through it using Hypertube Stations' route planner.
#include "AkGameplayStatics.h"
#include "HypertubeDestinationSubsystem.h"
#include "HypertubeRoutePlanner.h"
#include <cstdio>
#include "HypertubeRegulator.h"
#include "HypertubeRegulatorRCO.h"
#include "HypertubeRegulatorView.h"
#include "HypertubeRegulatorWidget.h"
#include "HypertubeJoin.h"

// Simple versions of HypertubeJoin. The Tubes tests cover the real one.
UFGPipeConnectionComponentBase* HypertubeJoin::FindFreeEndAt(const UFGPipeConnectionComponentBase* e)
{
	auto* o = UFGPipeConnectionComponentBase::FindCompatibleOverlappingConnection(
		const_cast<UFGPipeConnectionComponentBase*>(e), e->GetConnectorLocation(), nullptr, 30.f);
	return o && o->GetOwner() != e->GetOwner() && !o->GetConnection() && (o->GetConnectorNormal() | e->GetConnectorNormal()) < -.9f
		? o
		: nullptr;
}

void HypertubeJoin::Connect(UFGPipeConnectionComponentBase* a, UFGPipeConnectionComponentBase* b)
{
	if (a && b && !a->GetConnection() && !b->GetConnection())
	{
		a->SetConnection(b);
	}
}

static int Joins = 0;
static bool bCanJoin = true;

void HypertubeJoin::LoadContent() {}

bool HypertubeJoin::CanJoin(const UFGPipeConnectionComponentBase* a, const UFGPipeConnectionComponentBase* b)
{
	return a && b && bCanJoin;
}

void HypertubeJoin::Join(UFGPipeConnectionComponentBase* a, UFGPipeConnectionComponentBase* b)
{
	if (a && b && !a->Other && !b->Other)
	{
		++Joins;
	}
}

IModuleInterface* MakeModule();

static UStaticMesh* ClampMesh()
{
	return LoadObject<UStaticMesh>(
		nullptr, "/Game/FactoryGame/Buildable/Factory/HyperTubeWallSupport/Mesh/SM_HyperPipe_WallHole_01.SM_HyperPipe_WallHole_01");
}

static UStaticMesh* EntranceMesh()
{
	return LoadObject<UStaticMesh>(
		nullptr, "/Game/FactoryGame/Buildable/Factory/PipeHyperStart/Mesh/SM_HyperTubeStart_01.SM_HyperTubeStart_01");
}

using FEnd = UFGPipeConnectionComponentBase;
using FJunction = AFGBuildablePipeHyperJunction;

// The game's junctions and tubes. Their behavior is an assumption.
TArray<TPair<FEnd*, float>> FJunction::GetPossibleConnectionsToTransitionThrough(AFGCharacterPlayer*, FEnd* in) const
{
	TArray<TPair<FEnd*, float>> r;
	for (auto& p : JunctionPaths)
	{
		if (p.Connection0 == in)
		{
			r.Add({p.Connection1, 4});
		}
		if (p.Connection1 == in)
		{
			r.Add({p.Connection0, 4});
		}
	}
	return r;
}

static EPipeHyperEnterResult VanillaEnter(FJunction* j, AFGCharacterPlayer* pl, FEnd* in, FFGDynamicStruct& d, const FFGDynamicStruct&)
{
	d.bSet = true;
	d.D.TravelRouteIndex = -1;
	FEnd* want = pl->History.count(in) ? pl->History[in] : nullptr;
	for (int i = 0; i < j->JunctionPaths.Num(); ++i)
	{
		auto& p = j->JunctionPaths[i];
		FEnd* o = p.Connection0 == in ? p.Connection1.Get() : p.Connection1 == in ? p.Connection0.Get() : nullptr;
		if (o && (d.D.TravelRouteIndex < 0 || o == want))
		{
			d.D.TravelRouteIndex = i;
		}
	}
	return EPipeHyperEnterResult::PHR_Success;
}

static FEnd* VanillaExit(FJunction* j, AFGCharacterPlayer*, const FFGDynamicStruct& d, float dist, float&)
{
	auto& p = j->JunctionPaths[d.D.TravelRouteIndex];
	return dist <= 0 ? p.Connection0 : p.Connection1;
}

EPipeHyperEnterResult FJunction::OnPipeEnterReal(AFGCharacterPlayer* p, FEnd* c, FFGDynamicStruct& o, const FFGDynamicStruct& q)
{
	return THook<decltype(&FJunction::OnPipeEnterReal), &FJunction::OnPipeEnterReal>::Call(VanillaEnter, this, p, c, o, q);
}

FEnd* FJunction::GetConnectionToTransitThrough(AFGCharacterPlayer* p, const FFGDynamicStruct& d, float x, float& o)
{
	return THook<decltype(&FJunction::GetConnectionToTransitThrough), &FJunction::GetConnectionToTransitThrough>::Call(
		VanillaExit, this, p, d, x, o);
}

struct FTube : AFGBuildablePipeHyper
{
	FEnd End0, End1;
	float L;

	FTube(float l) : L(l)
	{
		mLength = l;
		End0.Owner = End1.Owner = this;
	}

	TArray<TPair<FEnd*, float>> GetPossibleConnectionsToTransitionThrough(AFGCharacterPlayer*, FEnd* in) const override
	{
		TArray<TPair<FEnd*, float>> r;
		r.Add({const_cast<FEnd*>(in == &End0 ? &End1 : &End0), L});
		return r;
	}

	float GetLengthAlongPipe(AFGCharacterPlayer*, const FFGDynamicStruct&) override { return L; }

	EPipeHyperEnterResult OnPipeEnterReal(AFGCharacterPlayer*, FEnd*, FFGDynamicStruct&, const FFGDynamicStruct&) override
	{
		return EPipeHyperEnterResult::PHR_Success;
	}

	FEnd* GetConnectionToTransitThrough(AFGCharacterPlayer*, const FFGDynamicStruct&, float d, float&) override
	{
		return d <= 0 ? &End0 : &End1;
	}
};

// The tubes and buildings of one test, and a player riding through them.
struct FWorldSetup
{
	std::vector<std::unique_ptr<UObject>> Objects;
	std::map<std::string, AFGPipeHyperStart*> Entrances;
	std::map<std::string, FGuid> Ids;
	AHypertubeDestinationSubsystem* Subsystem;
	AFGCharacterPlayer Player;

	FWorldSetup()
	{
		auto s = std::make_unique<AHypertubeDestinationSubsystem>();
		Subsystem = s.get();
		USubsystemActorManager::Actor = Subsystem;
		Objects.push_back(std::move(s));
	}

	FEnd* MakeEnd(AActor* a)
	{
		auto c = std::make_unique<FEnd>();
		c->Owner = a;
		auto r = c.get();
		Objects.push_back(std::move(c));
		return r;
	}

	FEnd* Entrance(const std::string& n)
	{
		auto e = std::make_unique<AFGPipeHyperStart>();
		e->mConnection0 = MakeEnd(e.get());
		auto r = e.get();
		Objects.push_back(std::move(e));
		Entrances[n] = r;
		Subsystem->SetDestinationName(&Player, r, FString(n));
		FHypertubeDestinationRecord rec;
		Subsystem->GetDestinationForEntrance(r, rec);
		Ids[n] = rec.DestinationId;
		return r->mConnection0;
	}

	// Three ends with a path between each pair, except between 1 and 2 on a branch.
	std::vector<FEnd*> Junction(bool branch = false)
	{
		auto j = std::make_unique<FJunction>();
		std::vector<FEnd*> c{MakeEnd(j.get()), MakeEnd(j.get()), MakeEnd(j.get())};
		j->JunctionPaths.Add({c[0], c[1]});
		j->JunctionPaths.Add({c[2], c[0]});
		if (!branch)
		{
			j->JunctionPaths.Add({c[1], c[2]});
		}
		Objects.push_back(std::move(j));
		return c;
	}

	FTube* Tube(FEnd* a, FEnd* b, float l)
	{
		auto p = std::make_unique<FTube>(l);
		p->End0.Other = a;
		a->Other = &p->End0;
		p->End1.Other = b;
		b->Other = &p->End1;
		auto r = p.get();
		Objects.push_back(std::move(p));
		return r;
	}

	void Enter(FEnd* in)
	{
		auto& m = Player.Move;
		auto& d = m.mPipeData;
		float v = std::fabs(d.mPipeVelocityReal);
		auto* a = in->GetOwner();
		auto* i = dynamic_cast<IFGPipeHyperInterface*>(a);
		if (i->OnPipeEnterReal(&Player, in, d.mTravelingPipeHyperRealData, {}) == EPipeHyperEnterResult::PHR_TurnBack)
		{
			++Turned;
			d.mPipeVelocityReal *= -1;
			return;
		}
		d.mTravelingPipeHyperReal = a;
		bool rev;
		if (auto* j = dynamic_cast<FJunction*>(a))
		{
			rev = j->JunctionPaths[d.mTravelingPipeHyperRealData.D.TravelRouteIndex].Connection1 == in;
		}
		else if (auto* b = dynamic_cast<AFGBuildablePipeHyperBooster*>(a))
		{
			rev = b->mConnection1 == in;
		}
		else
		{
			rev = &static_cast<FTube*>(a)->End1 == in;
		}
		d.mPipeVelocityReal = rev ? -v : v;
		d.mPipeProgressReal = rev ? i->GetLengthAlongPipe(&Player, d.mTravelingPipeHyperRealData) : 0;
	}

	void Start(const std::string& e, float v = 30)
	{
		Player.Move.bIn = true;
		Player.Move.mPipeData.mPipeVelocityReal = v;
		Enter(Entrances[e]->mConnection0->GetConnection());
	}

	void Reverse() { Player.Move.mPipeData.mPipeVelocityReal *= -1; }

	// Returns the entrance where the player comes out, or an empty string. Distance past the end of one part carries over to the next in
	// the same step, so a fast player can skip OnPipeMoveStep in a short part.
	std::string Ride(float seconds, float dt = 0.016f)
	{
		auto& d = Player.Move.mPipeData;
		auto Boost = [&]
		{
			return dynamic_cast<AFGBuildablePipeHyperBooster*>(d.mTravelingPipeHyperReal.Get());
		};
		for (float t = 0; t < seconds; t += dt)
		{
			if (auto* b = Boost())
			{
				++Steps;
				float ms = 0, v = d.mPipeVelocityReal * 100;
				b->OnPipeMoveStep(&Player, d.mTravelingPipeHyperRealData, dt, d, v, ms);
				d.mPipeVelocityReal = v / 100;
			}
			d.mPipeProgressReal += d.mPipeVelocityReal * dt;
			for (;;)
			{
				auto* i = dynamic_cast<IFGPipeHyperInterface*>(d.mTravelingPipeHyperReal.Get());
				float L = i->GetLengthAlongPipe(&Player, d.mTravelingPipeHyperRealData), x0 = d.mPipeProgressReal;
				if (x0 >= 0 && x0 <= L)
				{
					break;
				}
				float over = x0 < 0 ? -x0 : x0 - L;
				float o;
				FEnd* x = i->GetConnectionToTransitThrough(&Player, d.mTravelingPipeHyperRealData, x0, o);
				if (!x)
				{
					break;
				}
				FEnd* n = x->GetConnection();
				if (!n)
				{
					return "OPEN END";
				}
				if (auto* b = Boost())
				{
					d.mPipeVelocityReal *= 100;
					b->OnPipeExitReal(&Player, d.mTravelingPipeHyperRealData);
					d.mPipeVelocityReal /= 100;
				}
				for (auto& [k, e] : Entrances)
				{
					if (e->mConnection0 == n)
					{
						Player.Move.bIn = false;
						return k;
					}
				}
				Enter(n);
				d.mPipeProgressReal += d.mPipeVelocityReal < 0 ? -over : over;
			}
		}
		return "";
	}

	int Steps = 0, Turned = 0;

	bool InJunction() { return dynamic_cast<FJunction*>(Player.Move.mPipeData.mTravelingPipeHyperReal.Get()); }

	// Rides into the n-th junction from here.
	void RideInto(int n)
	{
		for (int k = 0; k < n; ++k)
		{
			while (InJunction())
			{
				Ride(0.004f, 0.004f);
			}
			while (!InJunction())
			{
				Ride(0.004f, 0.004f);
			}
		}
	}
};

static int Failures = 0;

static void Check(const char* n, bool ok, const std::string& got = "")
{
	printf("%-4s %s%s\n", ok ? "ok" : "FAIL", n, ok ? "" : (" (got '" + got + "')").c_str());
	Failures += !ok;
}

// Stands in for the network call to the server.
void UHypertubeRegulatorRCO::Server_SetRegulatorSettings(AHypertubeRegulator* b, const FHypertubeRegulatorSettings& s)
{
	++Calls;
	b->bAuthority = true;
	Server_SetRegulatorSettings_Implementation(b, s);
	b->bAuthority = false;
}

using FRegulator = AHypertubeRegulator;
using FSettings = FHypertubeRegulatorSettings;
using EMode = EHypertubeRegulatorMode;
using FRule = FHypertubeRegulatorRule;
constexpr float CmsPerKmh = FRule::CmsPerKmh;

static bool Near(float a, float b)
{
	return std::fabs(a - b) <= 0.01f * std::fabs(b) + 0.01f;
}

static FRule MakeRule(EMode m, float f, float x)
{
	FRule s;
	s.Mode = m;
	s.SpeedKmh = f;
	s.Multiplier = x;
	return s;
}

static FSettings BothDirections(FRule r)
{
	FSettings s;
	s.Orange = r;
	return s;
}

static FSettings PerDirection(FRule o, FRule b)
{
	FSettings s;
	s.bSameInBothDirections = false;
	s.Orange = o;
	s.Blue = b;
	return s;
}

static void TestRules()
{
	Check(
		"fixed: slow player leaves at the set speed", Near(MakeRule(EMode::AtLeast, 150, 2).GetExitSpeed(20 * CmsPerKmh), 150 * CmsPerKmh));
	Check("fixed: faster player keeps their speed", Near(MakeRule(EMode::AtLeast, 150, 2).GetExitSpeed(200 * CmsPerKmh), 200 * CmsPerKmh));
	Check("multiplier: 60 km/h x1.5 = 90 km/h", Near(MakeRule(EMode::Multiplier, 150, 1.5f).GetExitSpeed(60 * CmsPerKmh), 90 * CmsPerKmh));
	Check(
		"multiplier: stops at the speed limit", Near(MakeRule(EMode::Multiplier, 150, 10).GetExitSpeed(500 * CmsPerKmh), 600 * CmsPerKmh));
	{
		float v = 54 * CmsPerKmh;
		for (int i = 0; i < 40; ++i)
		{
			v = MakeRule(EMode::Multiplier, 150, 10).GetExitSpeed(v);
		}
		Check("40 regulators in a row stay at the limit", Near(v, 600 * CmsPerKmh), std::to_string(v / CmsPerKmh));
	}
	Check("at most: faster player slows to the set speed",
		Near(MakeRule(EMode::AtMost, 60, 2).GetExitSpeed(200 * CmsPerKmh), 60 * CmsPerKmh));
	Check("at most: slower player keeps their speed", Near(MakeRule(EMode::AtMost, 60, 2).GetExitSpeed(40 * CmsPerKmh), 40 * CmsPerKmh));
	Check("exactly: slow and fast players leave at the set speed",
		Near(MakeRule(EMode::Exactly, 90, 2).GetExitSpeed(30 * CmsPerKmh), 90 * CmsPerKmh)
			&& Near(MakeRule(EMode::Exactly, 90, 2).GetExitSpeed(300 * CmsPerKmh), 90 * CmsPerKmh));
	Check("multiplier: 100 km/h x0.5 = 50 km/h", Near(MakeRule(EMode::Multiplier, 150, .5f).GetExitSpeed(100 * CmsPerKmh), 50 * CmsPerKmh));
	Check("multiplier x1 changes nothing",
		Near(MakeRule(EMode::Multiplier, 150, 1).GetExitSpeed(77 * CmsPerKmh), 77 * CmsPerKmh)
			&& Near(MakeRule(EMode::Multiplier, 150, 1).GetExitSpeed(700 * CmsPerKmh), 700 * CmsPerKmh));
	{
		float v = 600 * CmsPerKmh;
		for (int i = 0; i < 40; ++i)
		{
			v = MakeRule(EMode::Multiplier, 150, .1f).GetExitSpeed(v);
		}
		Check("40 brakes in a row stop at 20 km/h", Near(v, 20 * CmsPerKmh), std::to_string(v / CmsPerKmh));
	}
	Check("a brake does not speed up a player below 20 km/h",
		Near(MakeRule(EMode::Multiplier, 150, .5f).GetExitSpeed(12 * CmsPerKmh), 12 * CmsPerKmh));
	{
		bool ok = true, up = true, dn = true;
		for (int mo = 0; mo < 4; ++mo)
		{
			for (float x = .1f; x <= 10.01f; x += .1f)
			{
				for (float f = 20; f <= 600; f += 58)
				{
					float p = 0;
					for (float v = 0; v < 900 * CmsPerKmh; v += 5 * CmsPerKmh)
					{
						float e = MakeRule(EMode(mo), f, x).GetExitSpeed(v);
						ok &= e >= p && std::isfinite(e);
						if (EMode(mo) == EMode::AtLeast || (EMode(mo) == EMode::Multiplier && x >= 1))
						{
							up &= e >= v;
						}
						if (EMode(mo) == EMode::AtMost || (EMode(mo) == EMode::Multiplier && x < .99f))
						{
							dn &= e <= v;
						}
						p = e;
					}
				}
			}
		}
		Check("all modes: faster in never means slower out", ok);
		Check("boost modes never slow a player", up);
		Check("brake modes never speed up a player", dn);
	}
	{
		float n = std::nanf(""), i = INFINITY;
		auto a = MakeRule(EMode(77), n, i).GetSanitized(), b = MakeRule(EMode::Multiplier, 1e9f, -5).GetSanitized();
		Check("bad values from a client become permitted values",
			a.Mode == FRule().Mode && a.SpeedKmh == 150 && a.Multiplier == 2 && b.SpeedKmh == 600 && b.Multiplier == 0.1f
				&& MakeRule(EMode::Multiplier, 150, 50).GetSanitized().Multiplier == 10);
	}
}

static void TestBuilding()
{
	{
		FRegulator b;
		b.BeginPlay();
		Check("setup: ends 1.52 m apart, power linked, no parent boost",
			b.End0.RelativeLocation.X == -76 && b.End1.RelativeLocation.X == 76 && b.End0.RelativeRotation.Y == 180
				&& b.PipeVelocityBoostImpulse == 0 && b.BeginPlays == 1 && b.mPowerConsumption == 10
				&& b.GetProducingPowerConsumptionBase() == 10);
		AFGPlayerController c;
		Check("the game opens and closes the window",
			b.mIsUseable && b.mInteractWidgetSoftClass.C == UHypertubeRegulatorWidget::StaticClass()
				&& b.GetProducingPowerConsumptionBase() == 10);
		FRegulator o;
		o.SetSettings(BothDirections(MakeRule(EMode::Multiplier, 90, 2.5f)));
		Check("copy and paste",
			b.PasteSettings_Implementation(o.CopySettings_Implementation(), &c) && b.GetSettings().Orange.Mode == EMode::Multiplier
				&& b.GetSettings().Orange.Multiplier == 2.5f);
		Check("paste from a different building fails", !b.PasteSettings_Implementation(nullptr, &c));
		b.bAuthority = false;
		b.SetSettings(BothDirections(MakeRule(EMode::AtLeast, 300, 2)));
		Check("a client cannot change the regulator directly", b.GetSettings().Orange.Mode == EMode::Multiplier);
		UHypertubeRegulatorRCO r;
		b.bAuthority = true;
		r.Server_SetRegulatorSettings_Implementation(&b, BothDirections(MakeRule(EMode::AtLeast, 1e6f, 2)));
		r.Server_SetRegulatorSettings_Implementation(nullptr, {});
		Check("server request works and is limited", b.GetSettings().Orange.SpeedKmh == 600);
	}
	{
		FRegulator b;
		b.bAuthority = false;
		AFGPlayerController c;
		UHypertubeRegulatorRCO r;
		c.Rco = &r;
		b.RequestSettings(&c, BothDirections(MakeRule(EMode::Multiplier, 150, 2)));
		Check("a client changes the regulator through the server", r.Calls == 1 && b.GetSettings().Orange.Multiplier == 2);
		b.RequestSettings(nullptr, BothDirections(MakeRule(EMode::Multiplier, 150, 3)));
		Check("a request without a player does nothing", b.GetSettings().Orange.Multiplier == 2);
	}
}

/** Placed buildings must have their own meshes, and the tube sections must leave no gaps. */
static void TestModel()
{
	{
		auto okModel = [](FRegulator& b)
		{
			auto* h = b.HousingMesh.Get();
			bool ok = h->Mesh && h->RelativeLocation.X == 0 && h->RelativeLocation.Y == 0 && h->RelativeLocation.Z == -106
				&& b.TubeSections.Num() == 2;
			for (auto t : b.TubeSections)
			{
				ok &= t->Mesh && t->Mesh != nullptr && t->RelativeLocation.Y == 0 && t->RelativeLocation.Z == 0;
			}
			return ok && b.TubeSections[0]->RelativeLocation.X == -76 && b.TubeSections[1]->RelativeLocation.X == 0
				&& Near(b.TubeSections[0]->Scale.X, .76f) && Near(b.TubeSections[1]->Scale.X, .76f);
		};
		FRegulator placed;
		Check("model: a placed regulator has all its meshes, and the tube starts and stops at the ends", okModel(placed));
		Check("model: the build preview has the same model", okModel(*GetMutableDefault<FRegulator>()));
		Check("model: the power line connects to the top of the insulator",
			placed.PowerInput->RelativeLocation.X == 0 && placed.PowerInput->RelativeLocation.Z == 158);
	}
	{
		FRegulator b;
		b.OnUse_Implementation(nullptr, {});
		b.OnWindowClosed();
		b.OnUse_Implementation(nullptr, {});
		bool once = b.Uses == 1;
		UWorld::Now += .25;
		b.OnUse_Implementation(nullptr, {});
		Check("window: the key press that closes it does not open it again", once && b.Uses == 2);
	}
}

/** In a gap, the build gun only connects one end. */
static void TestGaps()
{
	{
		FRegulator b;
		b.End0.Location = {-150, 0, 0};
		b.End0.Normal = {-1, 0, 0};
		b.End1.Location = {150, 0, 0};
		b.End1.Normal = {1, 0, 0};
		FEnd t0, t1;
		t0.Location = {-150, 0, 0};
		t0.Normal = {1, 0, 0};
		t1.Location = {152, 0, 0};
		t1.Normal = {-1, 0, 0};
		b.End1.SetConnection(&t1);
		FEnd::Near = {&t0, &t1};
		b.BeginPlay();
		b.Timers.Run();
		Check("gap: the open end connects by itself", b.End0.Other == &t0 && t0.Other == &b.End0 && b.End1.Other == &t1);
		FRegulator d;
		d.End0.Location = {-150, 0, 0};
		d.End0.Normal = {-1, 0, 0};
		d.End1.Location = {900, 0, 0};
		d.End1.Normal = {1, 0, 0};
		FEnd busy, x, side;
		busy.Location = {-150, 0, 0};
		busy.Normal = {1, 0, 0};
		busy.SetConnection(&x);
		FEnd::Near = {&busy};
		d.BeginPlay();
		d.Timers.Run();
		side.Location = {-150, 0, 0};
		side.Normal = {0, 1, 0};
		bool a = !d.End0.Other;
		FEnd::Near = {&side};
		d.ConnectOpenEnds();
		Check("gap: ignores an end that is in use or points elsewhere", a && !d.End0.Other);
		FEnd::Near = {};
		TArray<FInventoryStack> r1, r2;
		b.GetDismantleRefund_Implementation(r1, false);
		bCanJoin = false;
		b.GetDismantleRefund_Implementation(r2, false);
		bCanJoin = true;
		Check("refund: no refund for a tube section that comes back", r1.Num() == 1 && r2.Num() == 2);
		b.Dismantle_Implementation();
		bool free = !t0.Other && !t1.Other;
		b.Timers.Run();
		Check("dismantle: releases the tubes, then joins them one time", free && Joins == 1, std::to_string(Joins));
		b.Dismantle_Implementation();
		b.Timers.Run();
		Check("dismantle: a second call does nothing", Joins == 1);
	}
}

static void TestDirections()
{
	{
		FRegulator b;
		auto& d = b.GetSettings();
		Check("default: a new regulator multiplies the speed by 2 in the two directions",
			d.bSameInBothDirections && d.Orange.Mode == EMode::Multiplier && d.Orange.Multiplier == 2
				&& Near(b.GetExitSpeed(60 * CmsPerKmh, &b.End0), 120 * CmsPerKmh)
				&& Near(b.GetExitSpeed(60 * CmsPerKmh, &b.End1), 120 * CmsPerKmh));
	}
	{
		FSettings d;
		Check("default: the two directions are the same",
			d.bSameInBothDirections && &d.GetRule(EHypertubeRegulatorDirection::Orange) == &d.GetRule(EHypertubeRegulatorDirection::Blue));
		FRule o = MakeRule(EMode::AtLeast, 150, 2), b = MakeRule(EMode::AtMost, 40, 2);
		FSettings t = PerDirection(o, b);
		Check("different rules: each direction has its own",
			t.GetRule(EHypertubeRegulatorDirection::Orange) == o && t.GetRule(EHypertubeRegulatorDirection::Blue) == b
				&& t.GetSanitized() == t);
		FSettings s = BothDirections(b).GetSanitized();
		s.bSameInBothDirections = false;
		Check("separating the directions does not change a speed",
			s.GetRule(EHypertubeRegulatorDirection::Orange) == b && s.GetRule(EHypertubeRegulatorDirection::Blue) == b);
		auto x = PerDirection(MakeRule(EMode(77), 1e9f, NAN), MakeRule(EMode(77), -5, NAN)).GetSanitized();
		Check("bad blue values from a client become permitted values",
			x.Blue.Mode == FRule().Mode && x.Blue.SpeedKmh == 20 && x.Blue.Multiplier == 2 && x.Orange.SpeedKmh == 600);
		FRegulator p, q;
		AFGPlayerController c;
		q.SetSettings(t);
		Check("copy and paste keeps the two rules",
			p.PasteSettings_Implementation(q.CopySettings_Implementation(), &c) && p.GetSettings() == t);
		Check("route planners get the speed for each direction",
			Near(q.GetExitSpeed(100 * CmsPerKmh, &q.End0), 150 * CmsPerKmh)
				&& Near(q.GetExitSpeed(100 * CmsPerKmh, &q.End1), 40 * CmsPerKmh));
	}
}

static void TestDirectionNames()
{
	using V = EHypertubeRegulatorView;
	// The right side of the screen when looking along +X, -X and +Y.
	const FVector LookX(0, 1, 0), LookBack(0, -1, 0), LookY(-1, 0, 0);
	const FVector TubeX(1, 0, 0), TubeY(0, 1, 0), TubeUp(0, 0, 1);
	auto View = GetHypertubeRegulatorView;

	Check("view: a tube across the screen goes right and left", View(TubeY, LookX) == V::Right && View(-TubeY, LookX) == V::Left);
	Check(
		"view: from the other side, right and left change places", View(TubeY, LookBack) == V::Left && View(-TubeY, LookBack) == V::Right);
	Check("view: a tube along the view goes away and comes closer",
		View(TubeX, LookX) == V::Away && View(-TubeX, LookX) == V::Closer && View(TubeY, LookY) == V::Away);
	Check("view: a vertical tube goes up and down", View(TubeUp, LookX) == V::Up && View(-TubeUp, LookBack) == V::Down);

	// All directions and cameras in steps of 5 degrees.
	bool opposite = true, side = true;
	auto Opposite = [](V a, V b)
	{
		return (int(a) ^ 1) == int(b);
	};
	const double Deg = 3.14159265358979 / 180;
	for (int yaw = 2; yaw < 360; yaw += 5)
	{
		const FVector Right(-sin(yaw * Deg), cos(yaw * Deg), 0);
		for (int a = 0; a < 360; a += 5)
		{
			for (int up = -85; up <= 85; up += 5)
			{
				const FVector D(cos(a * Deg) * cos(up * Deg), sin(a * Deg) * cos(up * Deg), sin(up * Deg));
				opposite &= Opposite(View(D, Right), View(-D, Right));
				const double Angle = (a - yaw) * Deg;
				if (up > -40 && up < 40 && fabs(sin(Angle)) > 0.5)
				{
					side &= View(D, Right) == (sin(Angle) > 0 ? V::Right : V::Left);
				}
			}
		}
	}
	Check("view: the two directions always have opposite names", opposite);
	Check("view: right and left agree with the screen", side);
}

static void TestEntranceDefault()
{
	const auto Boosts = [](FRegulator& b, FEnd& in)
	{
		return Near(b.GetExitSpeed(60 * CmsPerKmh, &in), 120 * CmsPerKmh);
	};
	const auto Brakes = [](FRegulator& b, FEnd& in)
	{
		return Near(b.GetExitSpeed(200 * CmsPerKmh, &in), 20 * CmsPerKmh) && Near(b.GetExitSpeed(15 * CmsPerKmh, &in), 15 * CmsPerKmh);
	};
	for (bool turned : {false, true})
	{
		// An entrance and a row of three regulators, with the middle one reversed.
		AFGPipeHyperStart e;
		FEnd ec;
		ec.Owner = &e;
		FRegulator r[3];
		FEnd *in[3], *out[3];
		for (int i = 0; i < 3; ++i)
		{
			const bool t = turned != (i == 1);
			in[i] = t ? &r[i].End1 : &r[i].End0;
			out[i] = t ? &r[i].End0 : &r[i].End1;
			(i == 0 ? ec : *out[i - 1]).SetConnection(in[i]);
			r[i].SelectDefaultSettings();
		}
		bool ok = true;
		for (int i = 0; i < 3; ++i)
		{
			const TOptional<EHypertubeRegulatorDirection> entering = r[i].GetEnteringDirection();
			ok = ok && entering.IsSet()
				&& entering.GetValue() == (in[i] == &r[i].End0 ? EHypertubeRegulatorDirection::Orange : EHypertubeRegulatorDirection::Blue);
			ok = ok && Boosts(r[i], *in[i]) && Brakes(r[i], *out[i]) && !r[i].GetSettings().bSameInBothDirections
				&& r[i].GetSettings() == r[i].GetSettings().GetSanitized();
		}
		Check(turned ? "entrance, turned around: boost on the way in, brake on the way out"
					 : "entrance: boost on the way in, brake on the way out",
			ok);
	}
	for (bool reversed : {false, true})
	{
		// A row of three regulators, then an entrance at its start. The player already changed the last one.
		FRegulator r[3];
		FEnd *in[3], *out[3];
		for (int i = 0; i < 3; ++i)
		{
			const bool t = reversed != (i == 1);
			in[i] = t ? &r[i].End1 : &r[i].End0;
			out[i] = t ? &r[i].End0 : &r[i].End1;
			if (i > 0)
			{
				out[i - 1]->SetConnection(in[i]);
			}
			r[i].SelectDefaultSettings();
		}
		const FSettings mine = BothDirections(MakeRule(EMode::Exactly, 90, 2)).GetSanitized();
		r[2].SetSettings(mine);
		bool ok = r[0].GetSettings() == FSettings() && r[1].GetSettings() == FSettings();
		AFGPipeHyperStart e;
		FEnd ec;
		ec.Owner = &e;
		ec.SetConnection(in[0]);
		FRegulator::SelectDefaultSettingsInRow(in[0]);
		for (int i = 0; i < 2; ++i)
		{
			ok = ok && Boosts(r[i], *in[i]) && Brakes(r[i], *out[i]) && !r[i].GetSettings().bSameInBothDirections;
		}
		Check((std::string("entrance built on a row: sets the entrance defaults, but keeps changed settings")
				  + (reversed ? ", reversed" : ""))
				  .c_str(),
			ok && r[2].GetSettings() == mine);
	}
	{
		FRegulator alone;
		alone.SelectDefaultSettings();
		AFGPipeHyperStart e0, e1;
		FEnd c0, c1;
		c0.Owner = &e0;
		c1.Owner = &e1;
		FRegulator between;
		c0.SetConnection(&between.End0);
		c1.SetConnection(&between.End1);
		between.SelectDefaultSettings();
		Check("no entrance, or one at each end: the usual default",
			alone.GetSettings() == FSettings() && between.GetSettings() == FSettings() && !alone.GetEnteringDirection().IsSet()
				&& !between.GetEnteringDirection().IsSet());
	}
	{
		AFGPipeHyperStart e;
		FEnd c;
		c.Owner = &e;
		FRegulator b;
		c.SetConnection(&b.End0);
		const FSettings mine = BothDirections(MakeRule(EMode::Exactly, 90, 2)).GetSanitized();
		b.SetSettings(mine);
		b.SelectDefaultSettings();
		b.BeginPlay();
		b.Timers.Loop();
		Check("entrance: a configuration that is there stays", b.GetSettings() == mine);
	}
	const FSettings d = GetMutableDefault<FRegulator>()->Settings;
	const FRegulator b;
	Check("the game saves each value, because no regulator has the values of the default object",
		d.Orange.Mode > EMode::Multiplier && d.Orange.SpeedKmh < FRule::MinSpeedKmh && d.Orange.Multiplier < FRule::MinMultiplier
			&& d.Blue == d.Orange && b.Settings == FSettings());
}

static void TestRides()
{
	for (float in : {30.f, 250.f})
	{
		for (float dt : {.016f, 1 / 30.f})
		{
			for (const char* from : {"A", "Z"})
			{
				FWorldSetup w;
				FRegulator b;
				b.SetSettings(PerDirection(MakeRule(EMode::AtLeast, 150, 2), MakeRule(EMode::AtMost, 40, 2)));
				w.Tube(w.Entrance("A"), &b.End0, 60);
				w.Tube(&b.End1, w.Entrance("Z"), 60);
				bool o = from[0] == 'A';
				w.Subsystem->SelectDestination(&w.Player, w.Entrances[from], w.Entrances[o ? "Z" : "A"]);
				w.Start(from, in / 3.6f);
				auto g = w.Ride(120, dt);
				float v = std::fabs(w.Player.Move.mPipeData.mPipeVelocityReal) * 3.6f;
				Check(
					(std::string("ride: station, ") + (o ? "leave (boost) at " : "arrive (brake) at ") + std::to_string(int(in)) + " km/h")
						.c_str(),
					g == (o ? "Z" : "A") && Near(v, o ? std::max(in, 150.f) : std::min(in, 40.f)), g + " at " + std::to_string(v));
			}
		}
	}

	// Hub, regulator, junction, then Coal or Oil.
	struct T
	{
		const char *n, *s, *d;
		EMode mo;
		bool pw;
		float in, out;
	};

	for (T t : {T{"fixed, Hub -> Oil", "Hub", "Oil", EMode::AtLeast, true, 54, 150},
			 T{"fixed, Oil -> Hub (other direction)", "Oil", "Hub", EMode::AtLeast, true, 54, 150},
			 T{"multiplier, Hub -> Coal", "Hub", "Coal", EMode::Multiplier, true, 60, 120},
			 T{"multiplier, Coal -> Hub (other direction)", "Coal", "Hub", EMode::Multiplier, true, 60, 120},
			 T{"at most, Hub -> Oil", "Hub", "Oil", EMode::AtMost, true, 250, 150},
			 T{"exactly, Oil -> Hub (other direction)", "Oil", "Hub", EMode::Exactly, true, 250, 150},
			 T{"no power: same speed, same route", "Hub", "Oil", EMode::AtLeast, false, 54, 54}})
	{
		FWorldSetup w;
		auto a = w.Junction();
		FRegulator b;
		b.bPower = t.pw;
		b.SetSettings(BothDirections(MakeRule(t.mo, 150, 2)));
		w.Tube(w.Entrance("Hub"), &b.End0, 100);
		w.Tube(&b.End1, a[0], 100);
		w.Tube(a[1], w.Entrance("Coal"), 80);
		w.Tube(a[2], w.Entrance("Oil"), 80);
		w.Subsystem->SelectDestination(&w.Player, w.Entrances[t.s], w.Entrances[t.d]);
		w.Start(t.s, t.in / 3.6f);
		auto g = w.Ride(120);
		float v = std::fabs(w.Player.Move.mPipeData.mPipeVelocityReal) * 3.6f;
		Check((std::string("ride: ") + t.n).c_str(), g == t.d && Near(v, t.out) && b.Cosmetic == (t.pw ? 1 : 0),
			g + " at " + std::to_string(v));
	}
	// Entrance A, regulator, junction, then entrances Y and Z.
	for (float dt : {.016f, 1 / 30.f})
	{
		for (bool arrive : {false, true})
		{
			for (bool turned : {false, true})
			{
				FWorldSetup w;
				auto j = w.Junction();
				FRegulator b;
				FRule boost = MakeRule(EMode::AtLeast, 150, 2), brake = MakeRule(EMode::AtMost, 40, 2);
				b.SetSettings(turned ? PerDirection(brake, boost) : PerDirection(boost, brake));
				FEnd *e = w.Entrance("A"), *in = turned ? &b.End1 : &b.End0, *out = turned ? &b.End0 : &b.End1;
				e->Other = in;
				in->Other = e;
				w.Tube(out, j[0], 60);
				w.Tube(j[1], w.Entrance("Y"), 60);
				w.Tube(j[2], w.Entrance("Z"), 60);
				std::string from = arrive ? "Z" : "A", to = arrive ? "A" : "Z";
				w.Subsystem->SelectDestination(&w.Player, w.Entrances[from], w.Entrances[to]);
				w.Start(from, (arrive ? 250 : 15) / 3.6f);
				auto g = w.Ride(120, dt);
				float v = std::fabs(w.Player.Move.mPipeData.mPipeVelocityReal) * 3.6f;
				Check((std::string("on the entrance: ") + (arrive ? "arrive (brake)" : "leave (boost)") + (turned ? ", turned around" : ""))
						  .c_str(),
					g == to && Near(v, arrive ? 40 : 150) && b.Cosmetic == 1, g + " at " + std::to_string(v));
			}
		}
	}
	// A regulator on each end of a junction, with no tubes in between.
	for (float dt : {.016f, 1 / 30.f})
	{
		for (const char* from : {"X", "Y", "Z"})
		{
			for (const char* to : {"X", "Y", "Z"})
			{
				if (from[0] == to[0])
				{
					continue;
				}
				FWorldSetup w;
				auto j = w.Junction();
				FRegulator b[3];
				const char* names[] = {"X", "Y", "Z"};
				for (int i = 0; i < 3; ++i)
				{
					b[i].SetSettings(PerDirection(MakeRule(EMode::AtMost, 60, 2), MakeRule(EMode::AtLeast, 150, 2)));
					j[i]->Other = &b[i].End0;
					b[i].End0.Other = j[i];
					w.Tube(&b[i].End1, w.Entrance(names[i]), 60);
				}
				w.Subsystem->SelectDestination(&w.Player, w.Entrances[from], w.Entrances[to]);
				w.Start(from, 30 / 3.6f);
				auto g = w.Ride(120, dt);
				float v = std::fabs(w.Player.Move.mPipeData.mPipeVelocityReal) * 3.6f;
				Check((std::string("on the junction: ") + from + " to " + to).c_str(),
					g == to && Near(v, 60) && b[from[0] - 'X'].Cosmetic == 1 && b[to[0] - 'X'].Cosmetic == 1,
					g + " at " + std::to_string(v));
			}
		}
	}
	{
		FWorldSetup w;
		FRegulator b[2];
		b[0].SetSettings(BothDirections(MakeRule(EMode::AtLeast, 150, 2)));
		b[1].SetSettings(BothDirections(MakeRule(EMode::AtMost, 40, 2)));
		auto c = [](FEnd* x, FEnd* y)
		{
			x->Other = y;
			y->Other = x;
		};
		c(w.Entrance("A"), &b[0].End0);
		c(&b[0].End1, &b[1].End0);
		c(&b[1].End1, w.Entrance("Z"));
		w.Subsystem->SelectDestination(&w.Player, w.Entrances["A"], w.Entrances["Z"]);
		w.Start("A", 15 / 3.6f);
		auto g = w.Ride(60);
		float v = w.Player.Move.mPipeData.mPipeVelocityReal * 3.6f;
		Check("entrance, regulator, regulator, entrance, with no tube", g == "Z" && Near(v, 40), g + " at " + std::to_string(v));
	}
	{
		FWorldSetup w;
		FRegulator b[3];
		FEnd* p = w.Entrance("A");
		for (auto& x : b)
		{
			x.SetSettings(BothDirections(MakeRule(EMode::Multiplier, 150, 2)));
			w.Tube(p, &x.End0, 50);
			p = &x.End1;
		}
		w.Tube(p, w.Entrance("Z"), 50);
		w.Subsystem->SelectDestination(&w.Player, w.Entrances["A"], w.Entrances["Z"]);
		w.Start("A", 36 / 3.6f);
		auto g = w.Ride(120);
		float v = w.Player.Move.mPipeData.mPipeVelocityReal * 3.6f;
		Check("ride: three x2 regulators, 36 -> 288 km/h", g == "Z" && Near(v, 288), g + " at " + std::to_string(v));
	}
	for (int c = 0; c < 4; ++c)
	{
		bool pw = c != 1, ded = c == 2;
		float in = c == 3 ? 600 : 36;
		FWorldSetup w;
		FRegulator b;
		b.bPower = pw;
		b.Net = ded ? NM_DedicatedServer : NM_Standalone;
		b.BeginPlay();
		b.SetSettings(BothDirections(MakeRule(EMode::Exactly, 150, 2)));
		w.Tube(w.Entrance("A"), &b.End0, 100);
		w.Tube(&b.End1, w.Entrance("Z"), 100);
		int before = UAkGameplayStatics::Posted;
		w.Subsystem->SelectDestination(&w.Player, w.Entrances["A"], w.Entrances["Z"]);
		w.Start("A", in / 3.6f);
		auto g = w.Ride(120, 1 / 30.f);
		int n = UAkGameplayStatics::Posted - before;
		Check((std::string("whoosh: ")
				  + (ded		   ? "silent on a dedicated server"
						  : !pw	   ? "silent without power"
						  : c == 3 ? "one time at 600 km/h"
								   : "one time"))
				  .c_str(),
			g == "Z" && n == (pw && !ded ? 1 : 0) && (n == 0 || UAkGameplayStatics::LastActor == &w.Player), std::to_string(n));
	}
}

/** The ends must meet the neighbors, also for regulators saved by an older version. */
static void TestLength()
{
	{
		auto put = [](FRegulator& b, float x)
		{
			b.At = {x, 0, 0};
			b.End0.Normal = {-1, 0, 0};
			b.End1.Normal = {1, 0, 0};
		};
		auto is = [](FRegulator& b, float r0, float r1)
		{
			return b.End0.RelativeLocation.X == -r0 && b.End1.RelativeLocation.X == r1 && b.Spline.Points[0].X == -r0
				&& b.Spline.Points[1].X == r1 && Near(b.TubeCollisionBox->Extent.X, (r0 + r1) / 2)
				&& b.TubeCollisionBox->RelativeLocation.X == (r1 - r0) / 2 && b.TubeSections[0]->RelativeLocation.X == -r0
				&& Near(b.TubeSections[0]->Scale.X, r0 / 100) && Near(b.TubeSections[1]->Scale.X, r1 / 100);
		};
		AFGPipeHyperStart e;
		FEnd ec, jc;
		ec.Owner = &e;
		ec.Location = {0, 0, 0};
		AFGBuildable tube;
		jc.Owner = &tube;
		FRegulator r[3];
		float at = FRegulator::GetBuildLength(&ec) - FRegulator::Length / 2;
		for (int k = 0; k < 3; ++k)
		{
			put(r[k], at + 152 * k);
		}
		jc.Location = {at + 2 * 152 + 76, 0, 0};
		ec.SetConnection(&r[0].End0);
		r[0].End1.SetConnection(&r[1].End0);
		r[1].End1.SetConnection(&r[2].End0);
		r[2].End1.SetConnection(&jc);
		for (auto& b : r)
		{
			b.AdaptToNeighbors();
		}
		Check("length: a row on an entrance has no space between the regulators",
			is(r[0], 141, 76) && is(r[1], 76, 76) && is(r[2], 76, 76) && r[0].HousingMesh.Get()->Scale.X * 120.7f > 151.9f);
		{
			bool ok = true;
			auto arm = [&](float x, float y, float want)
			{
				FJunction j;
				FEnd c;
				c.Owner = &j;
				j.At = {1000, 500, 0};
				c.Location = {1000 + x, 500 + y, 0};
				float d = FRegulator::GetModelDepth(((AActor*)&j)->GetClass(), &c);
				ok = ok && std::fabs(d - want) < .3f && std::fabs(FRegulator::GetBuildLength(&c) - 152 - want) < .3f;
			};
			arm(229.78f, 0, 30.6f);
			arm(-251.98f, 0, 8.4f);
			arm(-116.13f, 201.1f, 28.2f);
			arm(-206.96f, -121.34f, 20.5f);
			arm(206.96f, -121.34f, 20.5f);
			arm(0, 240, 20.4f);
			arm(400, 0, 0);
			arm(100, 0, 0);
			Check("length: the arms of a branch and a junction get the correct space, other shapes get none", ok);
		}
		Check("length: a tube adds no length",
			FRegulator::GetBuildLength(&jc) == 152 && FRegulator::GetBuildLength(nullptr) == 152 && FRegulator::GetBuildLength(&ec) == 217);
		for (auto t : r[0].TubeSections)
		{
			t->SetInstanced(true);
		}
		r[0].End0.ClearConnection();
		r[0].AdaptToNeighbors();
		bool drawn = true;
		for (auto t : r[0].TubeSections)
		{
			drawn = drawn && t->Drawn == t->Mesh;
		}
		Check("length: a free end goes back to the housing", is(r[0], 76, 76) && drawn);
	}
	{
		auto put = [](FRegulator& b, float x)
		{
			b.At = {x, 0, 0};
			b.End0.Normal = {-1, 0, 0};
			b.End1.Normal = {1, 0, 0};
		};
		AFGPipeHyperStart e;
		FEnd ec, t;
		AFGBuildable tube;
		ec.Owner = &e;
		t.Owner = &tube;
		t.Location = {600, 0, 0};
		FRegulator a, b;
		put(a, 150);
		put(b, 450);
		ec.SetConnection(&a.End0);
		a.End1.SetConnection(&b.End0);
		b.End1.SetConnection(&t);
		a.AdaptToNeighbors();
		b.AdaptToNeighbors();
		Check("length: regulators of 3 m from an old save keep their ends",
			a.End0.RelativeLocation.X == -150 && a.End1.RelativeLocation.X == 150 && b.End0.RelativeLocation.X == -150
				&& b.End1.RelativeLocation.X == 150);
	}
}

static void TestRowWithoutPower()
{
	for (const char* from : {"A", "Z"})
	{
		for (float in : {15.f, 60.f, 400.f})
		{
			FWorldSetup w;
			FRegulator b[3];
			FEnd* p = w.Entrance("A");
			for (auto& x : b)
			{
				x.bPower = false;
				x.SetSettings(BothDirections(MakeRule(EMode::Exactly, 150, 2)));
				w.Tube(p, &x.End0, 50);
				p = &x.End1;
			}
			w.Tube(p, w.Entrance("Z"), 50);
			std::string to = from[0] == 'A' ? "Z" : "A";
			w.Subsystem->SelectDestination(&w.Player, w.Entrances[from], w.Entrances[to]);
			w.Start(from, in / 3.6f);
			auto g = w.Ride(120);
			float v = std::fabs(w.Player.Move.mPipeData.mPipeVelocityReal) * 3.6f;
			Check((std::string("no power: a player goes through a row from ") + from + " at " + std::to_string(int(in)) + " km/h").c_str(),
				g == to && Near(v, in) && w.Turned == 0, g + " turned " + std::to_string(w.Turned));
		}
	}
}

/** Power from an entrance reaches every regulator in a row. */
static void TestPower()
{
	{
		AFGPipeHyperStart e;
		FEnd ec;
		ec.Owner = &e;
		e.mConnection0 = &ec;
		e.Power.Circuit = 77;
		FRegulator r[3];
		auto all = [&]
		{
			for (auto& b : r)
			{
				b.AdaptToNeighbors();
			}
		};
		auto clamp = [](FRegulator& b)
		{
			return b.HousingMesh.Get()->Mesh == ClampMesh() && b.HousingMesh.Get()->RelativeLocation.Z == -100 && b.PowerInput->Hidden
				&& b.IsPoweredByEntrance();
		};
		auto insul = [](FRegulator& b)
		{
			return b.HousingMesh.Get()->Mesh == EntranceMesh() && b.HousingMesh.Get()->RelativeLocation.Z == -106 && !b.PowerInput->Hidden
				&& !b.IsPoweredByEntrance();
		};
		auto grid = [&](FRegulator& b)
		{
			return b.PowerInput->Circuit == 77 && b.PowerInput->Links.Num() == 1 && b.PowerInput->HasHiddenConnection(&e.Power);
		};
		auto off = [](FRegulator& b)
		{
			return b.PowerInput->Links.Num() == 0;
		};
		ec.SetConnection(&r[0].End0);
		r[0].End1.SetConnection(&r[1].End1);
		r[1].End0.SetConnection(&r[2].End0);
		all();
		Check("power: before a regulator starts, it does not touch the power grid", clamp(r[0]) && off(r[0]) && off(r[2]));
		for (auto& b : r)
		{
			b.BeginPlay();
		}
		all();
		bool on = true, cl = true;
		for (auto& b : r)
		{
			on = on && grid(b) && b.GetProducingPowerConsumptionBase() == 10;
			cl = cl && clamp(b);
		}
		Check("power: each regulator in a row adds 10 MW to the grid of the entrance", on && e.Power.Links.Num() == 3);
		Check("power: a row on an entrance has no insulators", cl);
		int adds = UFGCircuitConnectionComponent::Adds;
		all();
		all();
		Check("power: nothing connects again while nothing changes", UFGCircuitConnectionComponent::Adds == adds);
		r[1].PowerInput->Circuit = 5;
		all();
		Check("power: a regulator from a blueprint goes into the grid", grid(r[1]));
		for (auto& b : r)
		{
			b.HousingMesh.Get()->SetInstanced(true);
		}
		r[1].End1.ClearConnection();
		all();
		bool cut = clamp(r[0]) && grid(r[0]) && insul(r[1]) && insul(r[2]) && off(r[1]) && off(r[2]) && e.Power.Links.Num() == 1;
		for (auto& b : r)
		{
			cut = cut && b.HousingMesh.Get()->Drawn == b.HousingMesh.Get()->Mesh;
		}
		Check("power: the part of a row that loses the entrance leaves its grid", cut);
		r[1].PowerInput->Wires = 1;
		r[1].PowerInput->Circuit = 9;
		r[0].End1.SetConnection(&r[1].End1);
		all();
		Check("power: a regulator with its own line does not connect the two grids",
			insul(r[1]) && off(r[1]) && r[1].PowerInput->Circuit == 9 && e.Power.Circuit == 77 && grid(r[2]) && clamp(r[2]));
		r[1].PowerInput->Wires = 0;
		all();
		Check("power: without its line, it uses the entrance again", clamp(r[1]) && grid(r[1]));
		e.bGone = true;
		all();
		Check("power: a dismantled entrance gives no power", insul(r[0]) && off(r[0]) && e.Power.Links.Num() == 0);
		e.bGone = false;
		all();
		r[0].Dismantle_Implementation();
		bool same = clamp(r[0]);
		r[0].AdaptToNeighbors();
		Check("power: the model does not change during the dismantle effect", same && clamp(r[0]));
	}
	{
		AFGPipeHyperStart e;
		FEnd ec;
		ec.Owner = &e;
		FRegulator b;
		b.bAuthority = false;
		b.End0.SetConnection(&ec);
		b.BeginPlay();
		b.AdaptToNeighbors();
		Check("power: a client shows the clamp, but only the server changes the grid", b.IsPoweredByEntrance() && e.Power.Links.Num() == 0);
	}
	{
		FRegulator r[3];
		for (int k = 0; k < 3; ++k)
		{
			r[k].End1.SetConnection(&r[(k + 1) % 3].End0);
		}
		r[0].AdaptToNeighbors();
		Check("power: a ring of regulators does not stop the game", !r[0].IsPoweredByEntrance());
	}
	{
		AFGPipeHyperStart e;
		FEnd ec;
		ec.Owner = &e;
		FRegulator b;
		b.End0.SetConnection(&ec);
		b.BeginPlay();
		b.Timers.Run();
		bool first = b.IsPoweredByEntrance() && e.Power.Links.Num() == 1;
		b.End0.ClearConnection();
		b.Timers.Loop();
		Check("power: a regulator finds a change by itself", first && !b.IsPoweredByEntrance() && e.Power.Links.Num() == 0);
	}
}

/** Fast players can skip the movement step inside the regulator. Many tube lengths cover all offsets. */
static void TestFastPlayers()
{
	{
		int skipped = 0, wrong = 0, n = 0;
		for (EMode mo : {EMode::AtMost, EMode::Exactly, EMode::Multiplier})
		{
			for (const char* from : {"A", "Z"})
			{
				for (float len = 50; len < 56; len += .25f)
				{
					FWorldSetup w;
					FRegulator b;
					b.SetSettings(BothDirections(MakeRule(mo, 60, .5f)));
					w.Tube(w.Entrance("A"), &b.End0, len);
					w.Tube(&b.End1, w.Entrance("Z"), len);
					std::string to = from[0] == 'A' ? "Z" : "A";
					w.Subsystem->SelectDestination(&w.Player, w.Entrances[from], w.Entrances[to]);
					w.Start(from, 600 / 3.6f);
					auto g = w.Ride(60, 1 / 30.f);
					float v = std::fabs(w.Player.Move.mPipeData.mPipeVelocityReal) * 3.6f;
					++n;
					skipped += w.Steps == 0;
					wrong += g != to || !Near(v, mo == EMode::Multiplier ? 300 : 60) || b.Cosmetic != 1;
				}
			}
		}
		Check("600 km/h at 30 steps per second: each ride changes the speed one time", wrong == 0 && skipped > 0,
			std::to_string(wrong) + " wrong of " + std::to_string(n) + ", " + std::to_string(skipped) + " skipped the step");
		printf("     (%d of %d rides skipped the movement step)\n", skipped, n);
	}
}

int main()
{
	// Loads the content of both mods.
	const std::unique_ptr<IModuleInterface> Stations(MakeModule());
	Stations->StartupModule();
	AHypertubeRegulator::LoadContent();

	TestRules();
	TestBuilding();
	TestModel();
	TestGaps();
	TestDirections();
	TestDirectionNames();
	TestEntranceDefault();
	TestRides();
	TestLength();
	TestRowWithoutPower();
	TestPower();
	TestFastPlayers();
	printf("%s\n", Failures ? "FAILED" : "ALL PASSED");
	return Failures != 0;
}
