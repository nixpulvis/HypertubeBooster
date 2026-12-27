// Tests the regulator's preview.
#include "HypertubeRegulatorHologram.h"
#include "HypertubeJoin.h"
#include <initializer_list>
using FTube = AFGBuildablePipeHyper;
using FBuildables = AFGBuildableSubsystem;
using FHologram = AHypertubeRegulatorHologram;
static int Failures = 0;

static void Check(std::string n, bool ok)
{
	printf("%-4s %s\n", ok ? "ok" : "FAIL", n.c_str());
	Failures += !ok;
}

static bool Near(FVector a, FVector b, double e = .01)
{
	return (a - b).Size() < e;
}

static FTube* Tube(std::vector<FSplinePointData> w)
{
	auto* p = static_cast<FTube*>(FBuildables::Get(nullptr)->BeginSpawnBuildable(&TubeClass, FTransform(w[0].Location)));
	for (auto q : w)
	{
		q.Location -= w[0].Location;
		p->Points.Add(q);
	}
	p->Recipe = 7;
	p->FinishSpawning(FTransform(w[0].Location), true);
	return p;
}

static FTube* Line(FVector a, FVector b)
{
	return Tube({{a, b - a, b - a}, {b, b - a, b - a}});
}

template <class T>
struct TBuildingWithEnds : T
{
	std::vector<std::unique_ptr<FEnd>> E;

	FEnd* End(FVector l, FVector n)
	{
		E.push_back(std::make_unique<FEnd>());
		auto* c = E.back().get();
		c->Owner = this;
		c->Location = l;
		c->Normal = n;
		Components.push_back({this, c});
		return c;
	}
};

static bool Aligned(FHologram& h, int i, FEnd* c)
{
	auto t = (i ? h.E1 : h.E0).GetComponentTransform();
	double in = dynamic_cast<AFGPipeHyperStart*>(c->Owner) ? 65 : 0;
	return Near(t.L, c->Location + c->Normal * in) && Near(t.Q.X, -c->Normal, 1e-6) && Near(t.Q.X ^ t.Q.Y, t.Q.Z, 1e-6);
}

int main()
{
	HypertubeJoin::LoadContent();
	{
		FHologram h;
		Check("middle of a tube: the cut has the length of the regulator", h.mPipeSpliceLength == AHypertubeRegulator::Length);
	}
	for (bool up : {false, true})
	{
		for (int idx : {0, 1, -1})
		{
			Components.clear();
			TBuildingWithEnds<AFGPipeHyperStart> s;
			FEnd* e = up ? s.End({100, 50, 20}, {0, 0, 1}) : s.End({100, 50, 20}, {.6, .8, 0});
			FHologram h;
			h.mSnapConnectionIndex = idx;
			bool ok = h.IsValidHitActor(&s) && h.TrySnapToActor({&s, {100, 50, 120}});
			Check(std::string("free entrance") + (up ? " that points up" : "") + ", scroll " + std::to_string(idx) + ": lined up, one step",
				ok && Aligned(h, idx == 0 ? 0 : 1, e) && h.DoMultiStepPlacement(false) && !h.mSnappedPipe);
			h.CheckValidPlacement();
			Check("  valid, with the rules for all buildings", h.Problems.empty() && h.GeneralChecks == 1 && h.ParentChecks == 0);
		}
	}
	auto Kind = [&](const char* name, auto& node)
	{
		Components.clear();
		FBuildables::All.clear();
		// Like a junction: ends 0 and 1 have a tube, and end 2 is free.
		FEnd *e0 = node.End({200, 0, 0}, {1, 0, 0}), *e1 = node.End({-200, 0, 0}, {-1, 0, 0}), *e2 = node.End({0, 200, 0}, {0, 1, 0});
		FTube *t0 = Line({200, 0, 0}, {2000, 0, 0}), *t1 = Line({-200, 0, 0}, {-2000, 0, 0});
		e0->SetConnection(&t0->End0);
		e1->SetConnection(&t1->End0);
		FHologram h;
		bool a = h.TrySnapToActor({&node, {150, 10, 80}}) && Aligned(h, 0, e0),
			 b = h.TrySnapToActor({&node, {-150, 10, 80}}) && Aligned(h, 0, e1);
		Check(std::string(name) + ": the nearest end that has a tube", a && b);
		TSet<AActor*> ignored;
		h.GetIgnoredClearanceActors(ignored);
		Check(std::string(name) + ": its tubes do not block the building",
			ignored.Items.count(&node) && ignored.Items.count(t0) && ignored.Items.count(t1));
		bool c = h.TrySnapToActor({&node, {0, 190, 60}}) && Aligned(h, 0, e2) && h.DoMultiStepPlacement(false);
		h.CheckValidPlacement();
		Check(std::string(name) + ": a free end, in one step", c && h.ParentChecks == 0 && h.Problems.empty());
		h.TrySnapToActor({nullptr, {}});
		Check(std::string(name) + ": away from it, the game decides again", !h.mSnappedConnectionComponent);
		bool d = h.TrySnapToActor({t0, {430, 0, 80}}) && Aligned(h, 0, e0);
		bool f = !h.TrySnapToActor({t0, {470, 0, 80}});
		Check(std::string(name) + ": also from the first 2.5 m of the tube, and not after that", d && f);
		h.TrySnapToActor({t0, {300, 0, 80}});
		AFGBuildablePipeHyperAttachment built;
		h.ConfigureComponents(&built);
		FTube* nt = FBuildables::All.back().get();
		Check(std::string(name) + ": building makes space",
			!t0->Alive && t1->Alive && Near(nt->End0.Location, {500, 0, 0}) && built.PipelineRecipe == 7 && built.CostMultiplier >= 0
				&& h.Configured == 1 && built.End0.Other == e0 && built.End1.Other == &nt->End0 && nt->Begun);
	};
	{
		TBuildingWithEnds<AFGBuildablePipeHyperAttachment> j;
		Kind("junction or regulator", j);
	}
	{
		Components.clear();
		FBuildables::All.clear();
		TBuildingWithEnds<AFGPipeHyperStart> s;
		FEnd* e = s.End({0, 0, 0}, {1, 0, 0});
		FTube* t = Line({0, 0, 0}, {350, 0, 0});
		e->SetConnection(&t->End0);
		FHologram h;
		bool ok = h.TrySnapToActor({&s, {-50, 0, 80}});
		h.CheckValidPlacement();
		Check("entrance, tube too short: red, with the reason", ok && h.Problems.size() == 1 && h.Problems[0] == 1);
		Check("short tube: the game finds the location", !h.TrySnapToActor({t, {100, 0, 80}}));
	}
	{
		Components.clear();
		FBuildables::All.clear();
		TBuildingWithEnds<AFGPipeHyperStart> s;
		FEnd* e = s.End({0, 0, 0}, {1, 0, 0});
		FTube* t = Tube(
			{{{0, 0, 0}, {400, 0, 0}, {400, 0, 0}}, {{250, 250, 0}, {0, 400, 0}, {0, 900, 0}}, {{250, 1200, 0}, {0, 900, 0}, {0, 900, 0}}});
		e->SetConnection(&t->End0);
		FHologram h;
		h.TrySnapToActor({&s, {-50, 0, 80}});
		h.CheckValidPlacement();
		Check("entrance, tube turns too much: red, with the reason", h.Problems.size() == 1 && h.Problems[0] == 2);
	}
	// Directly on an entrance. Both ends must be connected, or the player falls out.
	for (int idx : {0, 1})
	{
		for (bool rev : {false, true})
		{
			Components.clear();
			FBuildables::All.clear();
			TBuildingWithEnds<AFGPipeHyperStart> s, z;
			FEnd *e = s.End({0, 0, 0}, {1, 0, 0}), *f = z.End({2000, 0, 0}, {-1, 0, 0});
			FTube* t = rev ? Line({2000, 0, 0}, {0, 0, 0}) : Line({0, 0, 0}, {2000, 0, 0});
			e->SetConnection(rev ? &t->End1 : &t->End0);
			f->SetConnection(rev ? &t->End0 : &t->End1);
			FHologram h;
			h.mSnapConnectionIndex = idx;
			bool ok = h.TrySnapToActor({&s, {-50, 0, 80}});
			AFGBuildablePipeHyperAttachment b;
			h.ConfigureComponents(&b);
			FEnd &n = idx ? b.End1 : b.End0, &o = idx ? b.End0 : b.End1;
			FTube* nt = FBuildables::All.back().get();
			FEnd *start = rev ? &nt->End1 : &nt->End0, *stop = rev ? &nt->End0 : &nt->End1;
			Check(std::string("entrance with a tube, scroll ") + char('0' + idx) + (rev ? ", reversed" : "") + ": both ends connected",
				ok && n.Other == e && o.Other == start && stop->Other == f);
			// Dismantling must leave one tube again.
			FEnd *a = n.Other, *c = o.Other;
			n.ClearConnection();
			o.ClearConnection();
			HypertubeJoin::Join(a, c);
			nt = FBuildables::All.back().get();
			bool one = (nt->End0.Other == e && nt->End1.Other == f) || (nt->End0.Other == f && nt->End1.Other == e);
			Check("  dismantle: one tube from the entrance to the end", one && nt->Begun && std::abs(nt->Length - 2000) < 1);
		}
	}
	{
		Components.clear();
		FBuildables::All.clear();
		TBuildingWithEnds<AFGPipeHyperStart> s, z;
		FEnd *e = s.End({0, 0, 0}, {1, 0, 0}), *f = z.End({365, 0, 0}, {-1, 0, 0});
		FTube* t = Line({0, 0, 0}, {365, 0, 0});
		e->SetConnection(&t->End0);
		f->SetConnection(&t->End1);
		FHologram h;
		h.TrySnapToActor({&s, {-50, 0, 80}});
		AFGBuildablePipeHyperAttachment b;
		h.ConfigureComponents(&b);
		Check("tube with the length of the regulator, between two entrances: the regulator connects to the two",
			b.End0.Other == e && b.End1.Other == f && !t->Alive);
	}
	{
		Components.clear();
		FBuildables::All.clear();
		TBuildingWithEnds<AFGPipeHyperStart> s;
		FEnd* e = s.End({0, 0, 0}, {1, 0, 0});
		FHologram h;
		h.TrySnapToActor({&s, {-50, 0, 80}});
		AFGBuildablePipeHyperAttachment b;
		h.ConfigureComponents(&b);
		Check("free entrance: one end connected, one end free", b.End0.Other == e && !b.End1.Other);
	}
	// In a row. Pointing at the entrance or any regulator adds to the end.
	{
		Components.clear();
		FBuildables::All.clear();
		TBuildingWithEnds<AFGPipeHyperStart> s, z;
		FEnd *e = s.End({0, 0, 0}, {1, 0, 0}), *f = z.End({3000, 0, 0}, {-1, 0, 0});
		FTube* t = Line({0, 0, 0}, {3000, 0, 0});
		e->SetConnection(&t->End0);
		f->SetConnection(&t->End1);
		std::vector<std::unique_ptr<AHypertubeRegulator>> row;
		bool ok = true, both = true, look = true;
		for (int k = 0; k < 5; ++k)
		{
			FHologram h;
			AActor* target = k % 2 ? (AActor*)row.back().get() : (AActor*)&s;
			FVector at = k % 2 ? FVector{65 + 300. * k - 20, 0, 90} : FVector{-40, 0, 90};
			FEnd* want = k ? &row.back()->End1 : e;
			ok = ok && h.TrySnapToActor({target, at}) && h.mSnappedConnectionComponent.Get() == want;
			h.CheckValidPlacement();
			ok = ok && h.Problems.empty();
			look = look && AHypertubeRegulator::Insulator == 0;
			auto b = std::make_unique<AHypertubeRegulator>();
			auto place = [](FEnd& c, double x, double n)
			{
				c.Location = {x, 0, 0};
				c.Normal = {n, 0, 0};
			};
			place(b->End0, 65 + 300. * k, -1);
			place(b->End1, 65 + 300. * (k + 1), 1);
			h.ConfigureComponents(b.get());
			b->bOnEntrance = true;
			both = both && b->End0.Other == want && b->End1.Other && b->End1.Other->GetOwner() == FBuildables::All.back().get()
				&& b->Updates == 1 && b->bDefaultAfterConnections;
			Components.push_back({b.get(), &b->End0});
			Components.push_back({b.get(), &b->End1});
			row.push_back(std::move(b));
		}
		Check("row of 5 on an entrance: each new one goes at the end of the row", ok);
		Check("  every end has a connection", both && f->Other == &FBuildables::All.back()->End1);
		Check("  the preview has no insulator", look);
		FHologram h;
		row.back()->bOnEntrance = false;
		h.TrySnapToActor({row.back().get(), {1555, 0, 90}});
		h.CheckValidPlacement();
		bool a = AHypertubeRegulator::Insulator == 1;
		FHologram g;
		g.TrySnapToActor({nullptr, {}});
		g.CheckValidPlacement();
		Check("  away from an entrance, the preview has an insulator", a && AHypertubeRegulator::Insulator == 1);
		for (auto& r : row)
		{
			r->End0.Other = r->End1.Other = nullptr;
		}
	}
	// A short tube between two buildings snaps to the closer one.
	{
		Components.clear();
		FBuildables::All.clear();
		TBuildingWithEnds<AFGBuildablePipeHyperAttachment> a, b;
		FEnd *x = a.End({0, 0, 0}, {1, 0, 0}), *y = b.End({450, 0, 0}, {-1, 0, 0});
		FTube* t = Line({0, 0, 0}, {450, 0, 0});
		x->SetConnection(&t->End0);
		y->SetConnection(&t->End1);
		FHologram h;
		bool ok = h.TrySnapToActor({t, {120, 0, 80}}) && Aligned(h, 0, x);
		ok = ok && h.TrySnapToActor({t, {330, 0, 80}}) && Aligned(h, 0, y);
		Check("tube of 4.5 m between two buildings: the near one", ok);
	}
	// Two buildings that touch, with no tube.
	{
		Components.clear();
		FBuildables::All.clear();
		TBuildingWithEnds<AFGBuildablePipeHyperAttachment> a, b;
		FEnd *x = a.End({0, 0, 0}, {1, 0, 0}), *y = b.End({0, 0, 0}, {-1, 0, 0});
		x->SetConnection(y);
		FHologram h;
		Check("two buildings that touch: the game decides", !h.TrySnapToActor({&a, {-50, 0, 80}}) && !h.TrySnapToActor({nullptr, {}}));
	}
	{
		Components.clear();
		TBuildingWithEnds<AFGPipeHyperStart> s;
		s.End({0, 0, 0}, {1, 0, 0});
		FHologram h;
		h.mBuildStep = EPipeAttachmentBuildStep::PABS_AdjustRotation;
		Check("second step on a tube: does not jump to an entrance", !h.TrySnapToActor({&s, {0, 0, 0}}));
	}
	printf("%s\n", Failures ? "FAILED" : "ALL PASSED");
	return Failures;
}
