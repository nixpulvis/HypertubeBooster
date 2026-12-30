// Tests junction, branch and entrance previews next to a regulator. FBranch imitates the game's branch.
#include "HypertubeOtherPreviews.h"
#include "HypertubeRegulatorHologram.h"
#include "HypertubeJoin.h"
using FTube = AFGBuildablePipeHyper;
using FBuildables = AFGBuildableSubsystem;
using FRegulator = AHypertubeRegulator;
static int Failures = 0;

static void Check(std::string n, bool ok)
{
	printf("%-4s %s\n", ok ? "ok" : "FAIL", n.c_str());
	Failures += !ok;
}

static bool Near(FVector a, FVector b, double e = .05)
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

struct FBranch : AFGPipeHyperAttachmentHologram
{
	FPreviewEnd E2;
	bool Flip = false;
	int Calls = 0;

	FBranch()
	{
		mPipeSpliceLength = 500;
		E2.Actor = &Placement;
		E0.RelativeTransform = {{}, {229.8, 0, 0}};
		E1.RelativeTransform = {{{-1, 0, 0}, {0, -1, 0}, {0, 0, 1}}, {-252, 0, 0}};
		E2.RelativeTransform = {{{-.5, .866025, 0}, {-.866025, -.5, 0}, {0, 0, 1}}, {-116.13, 201.1, 0}};
		mPipeConnectionComponents = {&E0, &E1, &E2};
		Sync();
	}

	// The game's rule for hitting a tube: use that location and the tube's direction there.
	bool Game(const FHitResult& h)
	{
		++Calls;
		if (mBuildStep == EPipeAttachmentBuildStep::PABS_AdjustRotation)
		{
			if (mSnappedConnectionComponent)
			{
				auto* e = mPipeConnectionComponents[mSnapConnectionIndex].Get();
				SetActorLocation(Placement.L + mSnappedConnectionComponent->Location - e->Location);
			}
			return true;
		}
		mSnappedPipe = nullptr;
		mSnappedConnectionComponent = nullptr;
		mSnappedPipeOffset = 0;
		auto* t = dynamic_cast<FTube*>(h.GetActor());
		if (!t)
		{
			return false;
		}
		double L = t->Length, best = 1e9, at = 0;
		for (double d = 0; d <= L; d += 1)
		{
			FVector p = Pt(t, d);
			double q = (p - h.Location).Size();
			if (q < best)
			{
				best = q;
				at = d;
			}
		}
		mSnappedPipe = t;
		mSnappedPipeOffset = at;
		FVector p = Pt(t, at), dir = (Pt(t, std::min(at + 1, L)) - Pt(t, std::max(at - 1, 0.))).GetSafeNormal();
		if (Flip)
		{
			dir = -dir;
		}
		Placement = {FRotationMatrix::MakeFromXZ(dir, {0, 0, 1}).Q, p};
		Sync();
		return true;
	}

	static FVector Pt(FTube* t, double d)
	{
		double L = t->Length;
		auto& s = t->Points;
		auto a = s[0].Location, b = s.Last().Location;
		if (s.V.size() == 2)
		{
			return t->T.TransformPosition(a + (b - a) * (d / L));
		}
		int i = int(d / L * (s.V.size() - 1));
		i = std::min<int>(i, s.V.size() - 2);
		double u = d / L * (s.V.size() - 1) - i;
		return t->T.TransformPosition(s[i].Location + (s[i + 1].Location - s[i].Location) * u);
	}

	bool Aim(AActor* a, FVector at)
	{
		FHitResult h{a, at};
		TScope<bool, FPreview*, const FHitResult&> s{[&](FPreview*, const FHitResult& x)
		{
			return Game(x);
		}};
		Before_TrySnapToActor(s, this, h);
		if (!s.Done)
		{
			s.Out = Game(h);
		}
		After_TrySnapToActor(s.Out, this, h);
		// The game's own checks.
		Problems.clear();
		TSet<AActor*> ignored;
		After_GetIgnoredClearanceActors(this, ignored);
		Ignored = ignored.Items;
		if (mSnappedConnectionComponent)
		{
			if (mSnappedConnectionComponent->GetConnection())
			{
				Problems.push_back(9);
			}
		}
		else if (mSnappedPipe && (mSnappedPipeOffset - 350 <= 0 || mSnappedPipeOffset + 350 >= mSnappedPipe->Length))
		{
			Problems.push_back(9);
		}
		After_CheckValidPlacement(this);
		return s.Out;
	}

	std::set<AActor*> Ignored;

	bool Build(AFGBuildablePipeHyperAttachment* b)
	{
		TScope<int, const FPreview*, AFGBuildable*> s{[&](const FPreview*, AFGBuildable* x)
		{
			ConfigureComponents(x);
			return 0;
		}};
		Before_ConfigureComponents(s, this, b);
		if (!s.Done)
		{
			ConfigureComponents(b);
		}
		return s.Done;
	}
};

// A regulator on the left, with a tube to an entrance on the right.
struct FWorldSetup
{
	FRegulator R;
	AFGPipeHyperStart E;
	FEnd e;
	FTube* T;

	FWorldSetup(FVector far = {2000, 0, 0}, bool rev = false, std::vector<FSplinePointData> w = {})
	{
		Components.clear();
		FBuildables::All.clear();
		R.End0.Location = {-152, 0, 0};
		R.End0.Normal = {-1, 0, 0};
		R.End1.Location = {0, 0, 0};
		R.End1.Normal = {1, 0, 0};
		e.Owner = &E;
		e.Location = far;
		e.Normal = {-1, 0, 0};
		T = w.size() ? Tube(w) : rev ? Line(far, {0, 0, 0}) : Line({0, 0, 0}, far);
		R.End1.SetConnection(rev ? &T->End1 : &T->End0);
		e.SetConnection(rev ? &T->End0 : &T->End1);
	}

	~FWorldSetup() { R.End0.Other = R.End1.Other = e.Other = nullptr; }
};

int main()
{
	HypertubeJoin::LoadContent();
	FHypertubeOtherPreviews::InstallHooks();
	for (bool rev : {false, true})
	{
		for (bool flip : {false, true})
		{
			for (double at : {0., 60., 200., 300., 349.})
			{
				FWorldSetup w({2000, 0, 0}, rev);
				FBranch b;
				b.Flip = flip != rev;
				bool ok =
					b.Aim(w.T, {at, 0, 80}) && b.Problems.empty() && b.mSnappedConnectionComponent.Get() == &w.R.End1 && !b.mSnappedPipe;
				int i = b.mSnapConnectionIndex;
				FEnd *n = b.mPipeConnectionComponents[i].Get(), *o = b.mPipeConnectionComponents[1 - i].Get();
				ok = ok && i == (flip ? 0 : 1) && Near(n->Location, {30.6, 0, 0}) && Near(n->Normal, {-1, 0, 0}) && b.Ignored.count(w.T);
				double len = 30.6 + 229.8 + 252;
				ok = ok && Near(o->Location, {len, 0, 0});
				AFGBuildablePipeHyperAttachment B;
				ok = ok && b.Build(&B);
				FTube* nt = FBuildables::All.back().get();
				FEnd &bn = i ? B.End1 : B.End0, &bo = i ? B.End0 : B.End1;
				FEnd *start = rev ? &nt->End1 : &nt->End0, *stop = rev ? &nt->End0 : &nt->End1;
				bool joined = bn.Other == &w.R.End1 && bo.Other == start && stop->Other == &w.e && std::abs(nt->Length - (2000 - len)) < .1
					&& nt->Begun && B.PipelineRecipe == 7;
				if (at == 0 || at == 349 || !ok || !joined)
				{
					Check("tube at " + std::to_string(int(at)) + " cm" + (rev ? ", reversed" : "") + (flip ? ", turned around" : "")
							+ ": touches the regulator, all ends connected",
						ok && joined);
				}
				B.End0.Other = B.End1.Other = nullptr;
			}
		}
	}
	{
		FWorldSetup w;
		FBranch b;
		bool ok = b.Aim(w.T, {352, 0, 80}) && b.mSnappedPipe.Get() == w.T && b.Problems.empty() && Near(b.Placement.L, {352, 0, 0});
		AFGBuildablePipeHyperAttachment B;
		ok = ok && (b.mSnappedConnectionComponent.Get() == nullptr);
		Check("further away: the game decides", ok);
	}
	{
		FWorldSetup w;
		FBranch b;
		bool ok = b.Aim(&w.R, {-20, 0, 90}) && b.mSnappedConnectionComponent.Get() == &w.R.End1 && b.Problems.empty() && b.Calls == 1;
		Check("point at the regulator, near its tube: touches it", ok);
		FBranch c;
		Check("point at the regulator, near its free end: the game decides",
			!c.Aim(&w.R, {-150, 0, 90}) && c.Calls == 1 && !c.mSnappedConnectionComponent);
		FBranch d;
		d.mAllowSnapToPipeline = false;
		Check("a junction cannot go into a tube, so the hit does not change", !d.Aim(&w.R, {-20, 0, 90}));
	}
	{
		FWorldSetup w;
		FBranch b;
		b.Aim(w.T, {100, 0, 80});
		b.mBuildStep = EPipeAttachmentBuildStep::PABS_AdjustRotation;
		bool ok = true;
		for (int k = 0; k < 3; ++k)
		{
			b.Aim(w.T, {900, 0, 80});
			ok = ok && b.Problems.empty() && Near(b.mPipeConnectionComponents[b.mSnapConnectionIndex]->Location, {30.6, 0, 0})
				&& Near(b.mSnappedConnectionComponentForwardVector, {-1, 0, 0});
		}
		Check("second step: stays at the regulator", ok);
	}
	{
		FWorldSetup w;
		FBranch b;
		b.Aim(w.T, {100, 0, 80});
		bool ok = b.Problems.empty();
		for (int i : {-1, 3})
		{
			b.mSnapConnectionIndex = i;
			b.Problems.clear();
			b.Problems.push_back(9);
			After_CheckValidPlacement(&b);
			TScope<int, const FPreview*, AFGBuildable*> s{[](const FPreview*, AFGBuildable*)
			{
				return 0;
			}};
			AFGBuildablePipeHyperAttachment B;
			Before_ConfigureComponents(s, &b, &B);
			ok = ok && b.Problems.size() == 1 && b.Problems[0] == 9 && !s.Done && w.T->Alive;
		}
		Check("an index that is not possible: the game decides, and the tube does not change", ok);
	}
	{
		FWorldSetup w({560, 0, 0});
		FBranch b;
		b.Aim(w.T, {100, 0, 80});
		Check("tube too short: red, with the reason", b.Problems.size() == 1 && b.Problems[0] == 1);
	}
	{
		FWorldSetup w({512.4f, 0, 0});
		FBranch b;
		b.Aim(w.T, {100, 0, 80});
		AFGBuildablePipeHyperAttachment B;
		b.Build(&B);
		FEnd& o = b.mSnapConnectionIndex ? B.End0 : B.End1;
		Check("tube with the length of the branch: it takes the place of the tube", b.Problems.empty() && o.Other == &w.e);
		B.End0.Other = B.End1.Other = nullptr;
	}
	{
		FWorldSetup w({2000, 600, 0}, false,
			{{{0, 0, 0}, {900, 0, 0}, {900, 0, 0}}, {{900, 100, 0}, {900, 300, 0}, {900, 300, 0}},
				{{2000, 600, 0}, {1100, 300, 0}, {1100, 300, 0}}});
		FBranch b;
		b.Aim(w.T, {200, 22, 80});
		FEnd* n = b.mPipeConnectionComponents[b.mSnapConnectionIndex].Get();
		Check("tube that turns: the branch is in line with the regulator",
			Near(n->Normal, {-1, 0, 0}, 1e-3) && Near(n->Location, {30.6, 0, 0}, .1));
	}
	{
		FWorldSetup w;
		FBranch b;
		bool ok = true;
		b.mSnappedConnectionComponent = &w.R.End0;
		w.R.End0.Location = {-152, 40, 7};
		w.R.End0.Normal = {-.6, -.8, 0};
		for (int i : {0, 1, 2})
		{
			b.mSnapConnectionIndex = i;
			for (int k = 0; k < 3; ++k)
			{
				After_TrySnapToActor(true, &b, {});
				ok = ok && Near(b.mPipeConnectionComponents[i]->Location, w.R.End0.Location + w.R.End0.Normal * 30.6);
			}
		}
		Check("free end: the branch goes out by the length that is inside, one time", ok);
		AFGBuildablePipeHyperAttachment B;
		Check("  building there cuts nothing", !b.Build(&B) && w.T->Alive);
		B.End0.Other = B.End1.Other = nullptr;
		w.R.End0.Other = nullptr;
	}
	{
		FWorldSetup w;
		w.R.End1.ClearConnection();
		AFGPipeHyperStart s;
		FEnd x;
		x.Owner = &s;
		x.Normal = {1, 0, 0};
		x.SetConnection(&w.T->End0);
		FBranch b;
		b.Aim(w.T, {100, 0, 80});
		Check("next to an entrance: the game decides",
			b.mSnappedPipe.Get() == w.T && b.Problems.size() == 1 && b.Problems[0] == 9 && Near(b.Placement.L, {100, 0, 0}));
		x.Other = nullptr;
	}
	{
		FWorldSetup w;
		AHypertubeRegulatorHologram h;
		h.mSnappedConnectionComponent = &w.R.End1;
		h.Problems.push_back(9);
		auto at = h.Placement.L;
		After_TrySnapToActor(true, &h, {});
		After_CheckValidPlacement(&h);
		TSet<AActor*> ignored;
		After_GetIgnoredClearanceActors(&h, ignored);
		Check(
			"the preview of a regulator does not change here", Near(at, h.Placement.L) && h.Problems.size() == 1 && ignored.Items.empty());
	}
	for (int kind : {0, 1, 2})
	{
		// An entrance on the free end of a regulator, a support there, and an entrance on another building.
		FWorldSetup w;
		AFGPipeHyperStart other;
		if (kind == 2)
		{
			w.R.End0.Owner = &other;
		}
		AFGPipePartHologram h;
		h.BuildClass.bEntrance = kind != 1;
		h.Snap.RelativeTransform = {{}, {100, 0, 106}};
		h.mSnappedConnectionComponent = &w.R.End0;
		// The game puts the two ends in the same place.
		h.SetActorLocation(w.R.End0.Location - FVector{100, 0, 106});
		for (int k = 0; k < 3; ++k)
		{
			After_TrySnapToActor(true, &h, {});
		}
		const bool bMoves = kind == 0;
		Check(kind == 0		? "entrance on a regulator: touches it"
				: kind == 1 ? "support on a regulator: the game decides"
							: "entrance on another building: the game decides",
			Near(h.Snap.Location, w.R.End0.Location + FVector{bMoves ? -65. : 0., 0, 0}));

		AFGPipeHyperStart start;
		FEnd e;
		e.Owner = &start;
		start.mConnection0 = &e;
		FRegulator::DefaultsEnd = nullptr;
		After_ConfigureComponents(&h, &start);
		Check("  connects only to a regulator", (e.Other == &w.R.End0) == (kind != 2));
		Check("  sets the defaults only on a regulator, once connected", (FRegulator::DefaultsEnd == &w.R.End0) == (kind != 2));
		e.Other = w.R.End0.Other = nullptr;
	}
	printf("%s\n", Failures ? "FAILED" : "ALL PASSED");
	return Failures;
}
