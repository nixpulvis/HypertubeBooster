// Tests cutting and joining hypertubes.
#include "HypertubeJoin.h"
#include "Game.h"
using FTube = AFGBuildablePipeHyper;
using FEnd = UFGPipeConnectionComponentBase;
using FBuildables = AFGBuildableSubsystem;
static int Failures = 0;

static void Check(const char* n, bool ok)
{
	printf("%-4s %s\n", ok ? "ok" : "FAIL", n);
	Failures += !ok;
}

// Makes a tube through world space points. "rev" reverses the points, and "yaw" rotates the actor.
static FTube* Make(std::vector<FSplinePointData> w, bool rev = false, double yaw = 0)
{
	if (rev)
	{
		std::vector<FSplinePointData> r;
		for (int i = w.size() - 1; i >= 0; --i)
		{
			r.push_back({w[i].Location, -w[i].LeaveTangent, -w[i].ArriveTangent});
		}
		w = r;
	}
	auto* p = static_cast<FTube*>(FBuildables::Get(nullptr)->BeginSpawnBuildable(&TubeClass, FTransform()));
	FTransform inv({}, -yaw);
	FVector o = w[0].Location;
	for (auto q : w)
	{
		p->Points.Add({inv.TransformVector(q.Location - o), inv.TransformVector(q.ArriveTangent), inv.TransformVector(q.LeaveTangent)});
	}
	p->Recipe = 7;
	p->Customization.Color = 3;
	p->FinishSpawning(FTransform(o, yaw), true);
	return p;
}

static std::vector<FSplinePointData> Line(FVector a, FVector b)
{
	return {{a, b - a, b - a}, {b, b - a, b - a}};
}

static FTube* Newest()
{
	auto* p = FBuildables::All.back().get();
	if (p->Alive && !p->Begun)
	{
		printf("FAIL the tube did not start\n");
		++Failures;
	}
	return p;
}

static bool Near(FVector a, FVector b, double e = .01)
{
	return (a - b).Size() < e;
}

static int Alive()
{
	int n = 0;
	for (auto& p : FBuildables::All)
	{
		n += p->Alive;
	}
	return n;
}

struct FOtherBuilding : AFGBuildable
{
	FEnd End0;

	FOtherBuilding() { End0.Owner = this; }
};

int main()
{
	HypertubeJoin::LoadContent();
	Check("keeps the tube class loaded", TubeClass.Rooted == 1);
	for (bool r0 : {false, true})
	{
		for (bool r1 : {false, true})
		{
			FBuildables::All.clear();
			FOtherBuilding in, out;
			auto* a = Make(Line({0, 0, 0}, {1000, 0, 0}), r0, .7);
			auto* b = Make(Line({1300, 0, 0}, {2000, 0, 0}), r1, -1.1);
			FEnd *e0 = r0 ? &a->End0 : &a->End1, *e1 = r1 ? &b->End1 : &b->End0;
			(r0 ? a->End1 : a->End0).SetConnection(&in.End0);
			(r1 ? b->End0 : b->End1).SetConnection(&out.End0);
			HypertubeJoin::Join(e0, e1);
			auto* n = Newest();
			Check((std::string("straight, reversed ") + char('0' + r0) + char('0' + r1) + ": one tube, same ends, same neighbors").c_str(),
				Alive() == 1 && n->Points.Num() == 2 && Near(n->End0.Location, {0, 0, 0}) && Near(n->End1.Location, {2000, 0, 0})
					&& n->End0.Other == &in.End0 && n->End1.Other == &out.End0 && n->Recipe == 7 && n->Customization.Color == 3
					&& std::abs(n->Length - 2000) < .1);
		}
	}
	// A curve that was cut in its straight part. The joined tube must follow the original.
	for (bool r0 : {false, true})
	{
		for (bool r1 : {false, true})
		{
			FBuildables::All.clear();
			std::vector<FSplinePointData> l{{{0, -800, 100}, {700, 0, 0}, {700, 900, 0}}, {{800, 0, 0}, {600, 0, 0}, {600, 0, 0}}},
				r{{{1100, 0, 0}, {600, 0, 0}, {600, 0, 0}}, {{1900, 700, 300}, {500, 800, 200}, {0, 900, 0}}};
			auto *a = Make(l, r0, .3), *b = Make(r, r1, 2);
			std::vector<FVector> want;
			for (int i = 0; i <= 20; ++i)
			{
				want.push_back(a->At(r0 ? 1 - i / 20. : i / 20.));
			}
			for (int i = 0; i <= 20; ++i)
			{
				want.push_back(b->At(r1 ? 1 - i / 20. : i / 20.));
			}
			double la = a->Length, lb = b->Length;
			HypertubeJoin::Join(r0 ? &a->End0 : &a->End1, r1 ? &b->End1 : &b->End0);
			auto* n = Newest();
			bool ok = Alive() == 1 && n->Points.Num() == 4 && std::abs(n->Length - la - lb - 300) < .5;
			for (int i = 0; i <= 20 && ok; ++i)
			{
				ok = Near(n->At(i / 20.), want[i]) && Near(n->At(2 + i / 20.), want[21 + i]);
			}
			for (int i = 0; i <= 10 && ok; ++i)
			{
				ok = Near(n->At(1 + i / 10.), {800 + 30. * i, 0, 0});
			}
			Check((std::string("curve, reversed ") + char('0' + r0) + char('0' + r1) + ": follows the first line, straight in the gap")
					  .c_str(),
				ok);
		}
	}
	{
		FBuildables::All.clear();
		auto* n = Make(Line({0, 0, 0}, {3000, 0, 500}));
		FVector d = FVector{3000, 0, 500}.GetSafeNormal();
		for (int k = 0; k < 30; ++k)
		{
			double at = 500 + 60 * k;
			auto *a = Make(Line(n->At(0), d * (at - 150))), *b = Make(Line(d * (at + 150), n->At(1)));
			n->Destroy();
			HypertubeJoin::Join(&a->End1, &b->End0);
			n = Newest();
		}
		Check("30 times build and dismantle: still the same tube",
			Alive() == 1 && n->Points.Num() == 2 && Near(n->At(1), {3000, 0, 500}, .01));
	}
	// Only one of the tubes can change, so it gets longer and the other stays.
	auto Extend = [](const char* name, bool left, auto change)
	{
		FBuildables::All.clear();
		auto *a = Make(Line({0, 0, 0}, {1000, 0, 0})), *b = Make(Line({1300, 0, 0}, {2000, 0, 0}));
		FOtherBuilding o0, o1;
		a->End0.SetConnection(&o0.End0);
		b->End1.SetConnection(&o1.End0);
		change(a, b);
		HypertubeJoin::Join(&a->End1, &b->End0);
		auto* n = Newest();
		Check(name,
			Alive() == 2 && n->Points.Num() == 2
				&& (left ? !a->Alive && n->End0.Other == &o0.End0 && n->End1.Other == &b->End0 && std::abs(n->Length - 1300) < .1
						 : !b->Alive && n->End0.Other == &a->End1 && n->End1.Other == &o1.End0 && std::abs(n->Length - 1000) < .1));
	};
	AFGBlueprintProxy proxy;
	AFGBuildablePassthrough hole;
	Extend("tubes from different blueprints: the left one becomes longer", true, [&](FTube* a, FTube*) { a->Proxy = &proxy; });
	{
		FBuildables::All.clear();
		auto *a = Make(Line({0, 0, 0}, {1000, 0, 0})), *b = Make(Line({1300, 0, 0}, {2000, 0, 0}));
		a->Proxy = b->Proxy = &proxy;
		HypertubeJoin::Join(&a->End1, &b->End0);
		Check("two tubes of one blueprint: one tube in the same blueprint", Alive() == 1 && Newest()->Proxy == &proxy);
	}
	Extend("right tube has a floor hole: the left one becomes longer", true, [&](FTube*, FTube* b) { b->Holes.Add(&hole); });
	Extend("different tube types: the left one becomes longer", true, [&](FTube*, FTube* b) { b->Class = &OtherClass; });
	Extend("together longer than 100 m: the right one becomes longer", false, [&](FTube* a, FTube*) { a->Length = 9950; });
	{
		FBuildables::All.clear();
		auto *a = Make(Line({0, 0, 0}, {1000, 0, 0})), *b = Make(Line({1300, 0, 0}, {2000, 0, 0}));
		a->End0.SetConnection(&b->End1);
		HypertubeJoin::Join(&a->End1, &b->End0);
		auto* n = Newest();
		Check("ring: stays a ring of two tubes", Alive() == 2 && n->End0.Other == &b->End1 && n->End1.Other == &b->End0);
	}
	auto Fill = [](const char* name, auto change)
	{
		FBuildables::All.clear();
		auto *a = Make(Line({0, 0, 0}, {1000, 0, 0})), *b = Make(Line({1300, 0, 0}, {2000, 0, 0}));
		change(a, b);
		HypertubeJoin::Join(&a->End1, &b->End0);
		auto* n = Newest();
		Check(name,
			Alive() == 3 && n->End0.Other == &a->End1 && n->End1.Other == &b->End0 && Near(n->End0.Location, {1000, 0, 0})
				&& Near(n->End1.Location, {1300, 0, 0}) && n->Customization.Color == 3);
	};
	Fill("the two tubes have floor holes: a short tube fills the gap", [&](FTube* a, FTube* b)
	{
		a->Holes.Add(&hole);
		b->Holes.Add(&hole);
	});
	Fill("the two tubes are at the length limit: a short tube fills the gap", [&](FTube* a, FTube* b) { a->Length = b->Length = 9900; });
	for (bool rev : {false, true})
	{
		for (bool swap : {false, true})
		{
			FBuildables::All.clear();
			FOtherBuilding in, far;
			in.End0.Location = {0, 0, 0};
			auto* b = Make({{{300, 0, 0}, {500, 0, 0}, {500, 0, 0}}, {{900, 300, 0}, {300, 500, 0}, {300, 500, 0}}}, rev, .4);
			FEnd* near = rev ? &b->End1 : &b->End0;
			(rev ? b->End0 : b->End1).SetConnection(&far.End0);
			double l = b->Length;
			swap ? HypertubeJoin::Join(near, &in.End0) : HypertubeJoin::Join(&in.End0, near);
			auto* n = Newest();
			FEnd *e0 = swap ? &n->End1 : &n->End0, *e1 = swap ? &n->End0 : &n->End1;
			Check((std::string("entrance and curved tube, ") + char('0' + rev) + char('0' + swap) + ": one tube from the entrance").c_str(),
				Alive() == 1 && e0->Other == &in.End0 && e1->Other == &far.End0 && Near(e0->Location, {0, 0, 0})
					&& Near(e1->Location, {900, 300, 0}) && std::abs(n->Length - l - 300) < .5);
		}
	}
	{
		FBuildables::All.clear();
		FOtherBuilding in, reg;
		AFGBuildableBlueprintDesigner d;
		in.Designer = reg.Designer = &d;
		in.End0.Location = {0, 0, 0};
		reg.End0.Location = {300, 0, 0};
		HypertubeJoin::Join(&in.End0, &reg.End0);
		bool ok = FBuildables::All.size() == 1;
		auto* n = ok ? Newest() : nullptr;
		Check("entrance and a different regulator: a short tube fills the gap",
			ok && n->Class == &TubeClass && n->Designer == &d && d.Known == 1 && n->End0.Other == &in.End0 && n->End1.Other == &reg.End0
				&& std::abs(n->Length - 300) < .1);
	}
	auto None = [](const char* name, auto change)
	{
		FBuildables::All.clear();
		auto *a = Make(Line({0, 0, 0}, {1000, 0, 0})), *b = Make(Line({1300, 0, 0}, {2000, 0, 0}));
		FOtherBuilding x;
		change(a, b, x);
		HypertubeJoin::Join(&a->End1, &b->End0);
		int n = Alive();
		Check(name, FBuildables::All.size() == 2 && a->Alive == (n == 2 || a->Alive));
		a->End1.Other = nullptr;
	};
	None("a tube is dismantled too: nothing comes back", [](FTube* a, FTube*, FOtherBuilding&) { a->bDismantled = true; });
	None("a tube is marked to dismantle: nothing comes back", [](FTube*, FTube* b, FOtherBuilding&) { b->bAboutToBeDismantled = true; });
	None("a tube is gone: nothing comes back", [](FTube* a, FTube*, FOtherBuilding&) { a->Destroy(); });
	None("the player used the end already: no change", [](FTube* a, FTube*, FOtherBuilding& x) { a->End1.SetConnection(&x.End0); });
	{
		FBuildables::All.clear();
		auto *a = Make(Line({0, 0, 0}, {1000, 0, 0})), *b = Make(Line({1300, 0, 0}, {2000, 0, 0}));
		FOtherBuilding o;
		a->End0.SetConnection(&o.End0);
		FBuildables::bFailToSpawn = true;
		HypertubeJoin::Join(&a->End1, &b->End0);
		FBuildables::bFailToSpawn = false;
		Check("the game refuses to create a tube: the old tubes stay", Alive() == 2 && a->End0.Other == &o.End0);
	}

	// Building on an entrance that has a tube. The entrance is at the origin facing X, and the building is 300 long.
	using ECutResult = HypertubeJoin::ECutResult;
	const FVector S{300, 0, 0};
	auto MinRadius = [](FTube* n)
	{
		double m = 1e9;
		for (int i = 0; i + 1 < n->Points.Num(); ++i)
		{
			for (int k = 1; k < 100; ++k)
			{
				FVector a = n->At(i + (k - 1) / 100.), b = n->At(i + k / 100.), c = n->At(i + std::min((k + 1) / 100., .99999));
				double x = (b - a).Size(), y = (c - b).Size();
				FVector u = (b - a).GetSafeNormal(), v = (c - b).GetSafeNormal();
				double an = (v - u).Size();
				if (an > 1e-6 && y > 1e-3)
				{
					m = std::min(m, (x + y) / 2 / an);
				}
			}
		}
		return m;
	};

	struct Shape
	{
		const char* n;
		std::vector<FSplinePointData> w;
		ECutResult want;
		bool exact;
	};

	std::vector<Shape> shapes{{"straight", Line({0, 0, 0}, {2000, 0, 0}), ECutResult::Possible, true},
		{"straight, then a curve",
			{{{0, 0, 0}, {600, 0, 0}, {600, 0, 0}}, {{600, 0, 0}, {600, 0, 0}, {900, 0, 0}}, {{1200, 600, 0}, {0, 900, 0}, {0, 900, 0}}},
			ECutResult::Possible, true},
		{"wide curve from the start", {{{0, 0, 0}, {2000, 0, 0}, {2000, 0, 0}}, {{1500, 1500, 0}, {0, 2000, 0}, {0, 2000, 0}}},
			ECutResult::Possible, false},
		{"S curve from the start", {{{0, 0, 0}, {1800, 0, 0}, {1800, 0, 0}}, {{1500, 500, 200}, {1800, 0, 0}, {1800, 0, 0}}},
			ECutResult::Possible, false},
		{"goes up from the start",
			{{{0, 0, 0}, {1500, 0, 0}, {1500, 0, 0}}, {{1200, 0, 900}, {800, 0, 1200}, {800, 0, 1200}},
				{{1500, 0, 2500}, {0, 0, 1500}, {0, 0, 1500}}},
			ECutResult::Possible, false},
		{"tight turn", {{{0, 0, 0}, {400, 0, 0}, {400, 0, 0}}, {{200, 250, 0}, {0, 400, 0}, {0, 400, 0}}}, ECutResult::TooShort, false},
		{"tight turn, then long",
			{{{0, 0, 0}, {400, 0, 0}, {400, 0, 0}}, {{250, 250, 0}, {0, 400, 0}, {0, 900, 0}}, {{250, 1200, 0}, {0, 900, 0}, {0, 900, 0}}},
			ECutResult::TooSharp, false},
		{"350 long", Line({0, 0, 0}, {350, 0, 0}), ECutResult::TooShort, false},
		{"200 long", Line({0, 0, 0}, {200, 0, 0}), ECutResult::TooShort, false},
		{"400 long", Line({0, 0, 0}, {401, 0, 0}), ECutResult::Possible, true}};
	for (auto& sh : shapes)
	{
		for (bool rev : {false, true})
		{
			FBuildables::All.clear();
			FOtherBuilding in, far;
			in.End0.Normal = {1, 0, 0};
			auto* t = Make(sh.w, rev, rev ? 1.3 : 0);
			FEnd *near = rev ? &t->End1 : &t->End0, *end = rev ? &t->End0 : &t->End1;
			in.End0.SetConnection(near);
			far.End0.SetConnection(end);
			FVector endLoc = end->Location;
			t->Proxy = &proxy;
			hole.Top = end;
			hole.Bottom = nullptr;
			t->Holes.Add(&hole);
			double len = t->Length;
			int cost = t->GetDismantleRefundReturnsMultiplier();
			std::vector<FVector> old;
			for (int i = 0; i <= 4000; ++i)
			{
				old.push_back(t->At(i / 4000. * (t->Points.Num() - 1) * .999999));
			}
			ECutResult got = HypertubeJoin::CanCut(&in.End0, 300);
			FEnd* fr = nullptr;
			int c = HypertubeJoin::Cut(&in.End0, 300, fr);
			bool ok = got == sh.want;
			std::string more;
			if (sh.want != ECutResult::Possible)
			{
				ok = ok && Alive() == 1 && t->Alive && in.End0.Other == near && far.End0.Other == end;
			}
			else
			{
				auto* n = Newest();
				FEnd *nn = rev ? &n->End1 : &n->End0, *ne = rev ? &n->End0 : &n->End1;
				FVector a = rev ? -n->Points.Last().ArriveTangent : n->Points[0].LeaveTangent;
				ok = ok && Alive() == 1 && n->Begun && fr == nn && !in.End0.Other && !nn->Other && far.End0.Other == ne
					&& Near(nn->Location, S) && Near(ne->Location, endLoc) && (a.GetSafeNormal() | FVector{1, 0, 0}) > .9999
					&& n->Proxy == &proxy && n->Recipe == 7 && n->Customization.Color == 3 && n->Holes.Num() == 1 && hole.Top == ne
					&& !hole.Bottom && c == cost - n->GetDismantleRefundReturnsMultiplier();
				double dev = 0;
				for (int i = 0; i <= 200; ++i)
				{
					FVector q = n->At(i / 200. * (n->Points.Num() - 1) * .999999);
					double d = 1e9;
					for (auto& o : old)
					{
						d = std::min(d, (o - q).Size());
					}
					dev = std::max(dev, d);
				}
				double rad = MinRadius(n);
				char b[120];
				snprintf(b, 120, " (moves the line by %.0f cm at most, tightest bend %.0f cm)", dev, std::min(rad, 99999.));
				more = b;
				if (sh.exact)
				{
					ok = ok && dev < 1.5 && std::abs(n->Length - (len - 300)) < 1;
				}
				else
				{
					ok = ok && dev < 150 && rad > 350;
				}
			}
			Check((std::string("entrance with a tube, ") + sh.n + (rev ? ", reversed" : "") + more).c_str(), ok);
			hole.Top = nullptr;
		}
	}
	{
		FBuildables::All.clear();
		FOtherBuilding in, far;
		FEnd* fr = nullptr;
		in.End0.Normal = {1, 0, 0};
		auto* t = Make(Line({0, 0, 0}, {300, 0, 0}));
		in.End0.SetConnection(&t->End0);
		far.End0.SetConnection(&t->End1);
		bool ok =
			HypertubeJoin::CanCut(&in.End0, 300) == ECutResult::Possible && HypertubeJoin::Cut(&in.End0, 300, fr) == 1 && fr == &far.End0;
		Check("entrance with a tube of 3 m: the building replaces it", ok && Alive() == 0 && !in.End0.Other && !far.End0.Other);
		Check("entrance with no tube: nothing to cut",
			HypertubeJoin::CanCut(&in.End0, 300) == ECutResult::NoTube && HypertubeJoin::Cut(&in.End0, 300, fr) == 0 && !fr);
	}
	// Build and dismantle 20 times. The line must not drift after the first time.
	for (auto& sh : {shapes[0], shapes[1], shapes[2]})
	{
		FBuildables::All.clear();
		FOtherBuilding in, far;
		in.End0.Normal = {1, 0, 0};
		auto* t = Make(sh.w);
		in.End0.SetConnection(&t->End0);
		far.End0.SetConnection(&t->End1);
		std::vector<FVector> first;
		double drift = 0;
		bool ok = true;
		int points = 0;
		for (int k = 0; k < 20; ++k)
		{
			FEnd* fr;
			HypertubeJoin::Cut(&in.End0, 300, fr);
			auto* n = Newest();
			ok = ok && !in.End0.Other;
			HypertubeJoin::Join(&in.End0, &n->End0);
			n = Newest();
			ok = ok && Alive() == 1 && in.End0.Other == &n->End0 && far.End0.Other == &n->End1;
			points = n->Points.Num();
			for (int i = 0; i <= 50; ++i)
			{
				double want = n->Length * i / 50 * .999, run = 0;
				FVector p = n->At(0);
				for (int q = 1; run < want; ++q)
				{
					FVector z = n->At(std::min(q / 2000., .9999) * (n->Points.Num() - 1));
					run += (z - p).Size();
					p = z;
					if (q > 2000)
					{
						break;
					}
				}
				if (k == 0)
				{
					first.push_back(p);
				}
				else
				{
					drift = std::max(drift, (p - first[i]).Size());
				}
			}
		}
		Check((std::string("entrance, 20 times build and dismantle, ") + sh.n + ": " + std::to_string(points) + " points, drift "
				  + std::to_string(drift) + " cm")
				  .c_str(),
			ok && drift < 4 && points <= 6);
	}
	{
		FBuildables::All.clear();
		Actors.clear();
		Components.clear();
		FOtherBuilding reg;
		reg.End0.Location = {500, 0, 0};
		reg.End0.Normal = {1, 0, 0};
		auto* t = Make(Line({510, 0, 0}, {2000, 0, 0}));
		auto* far = Make(Line({540, 0, 0}, {2000, 0, 0}));
		auto* back = Make(Line({-900, 0, 0}, {499, 0, 0}));
		bool ok = HypertubeJoin::FindFreeEndAt(&reg.End0) == &t->End0;
		FEnd x;
		t->End0.Other = &x;
		x.Owner = &reg;
		Check("free end: the tube that touches and points at the end", ok);
		Check("free end: not a tube that is used, too far, or that points the same way", !HypertubeJoin::FindFreeEndAt(&reg.End0));
		t->End0.Other = nullptr;
		t->bDismantled = true;
		Check("free end: not a dismantled tube", !HypertubeJoin::FindFreeEndAt(&reg.End0));
		AFGPipeHyperStart st;
		FEnd e;
		e.Owner = &st;
		e.Location = {500, 0, 0};
		e.Normal = {-1, 0, 0};
		Actors = {&st};
		Components = {{&st, &e}};
		Check("free end: an entrance", HypertubeJoin::FindFreeEndAt(&reg.End0) == &e);
		AFGBuildablePipeHyperAttachment ju;
		e.Owner = &ju;
		Actors = {&ju};
		Components = {{&ju, &e}};
		Check("free end: a junction or a different regulator", HypertubeJoin::FindFreeEndAt(&reg.End0) == &e);
		Actors.clear();
		Components.clear();
	}
	FBuildables::All.clear();
	HypertubeJoin::Join(nullptr, nullptr);
	{
		FOtherBuilding o1, o2;
		o2.bDismantled = true;
		HypertubeJoin::Join(&o1.End0, &o2.End0);
	}
	Check("nothing to connect: no change", FBuildables::All.empty());
	printf("%s\n", Failures ? "FAILED" : "ALL PASSED");
	return Failures;
}
