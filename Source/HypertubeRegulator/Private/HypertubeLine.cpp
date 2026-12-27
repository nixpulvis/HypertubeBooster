#include "HypertubeLine.h"

namespace
{
/** Straight segments used to measure each curve. */
constexpr int32 CurveSteps = 32;

/** Cuts closer than this to a point move to it, to avoid very short curves. */
constexpr float SamePointDistance = 1.0f;

/** Tolerances for rounding: the sine of an angle, and centimeters. */
constexpr float StraightAngle = 0.001f;
constexpr float StraightDistance = 0.5f;

FVector GetCurveLocation(const FSplinePointData& From, const FSplinePointData& To, float Alpha)
{
	const float A2 = Alpha * Alpha;
	const float A3 = A2 * Alpha;
	return From.Location * (2.0f * A3 - 3.0f * A2 + 1.0f) + From.LeaveTangent * (A3 - 2.0f * A2 + Alpha)
		+ To.Location * (3.0f * A2 - 2.0f * A3) + To.ArriveTangent * (A3 - A2);
}

FVector GetCurveTangent(const FSplinePointData& From, const FSplinePointData& To, float Alpha)
{
	const float A2 = Alpha * Alpha;
	return (From.Location - To.Location) * (6.0f * A2 - 6.0f * Alpha) + From.LeaveTangent * (3.0f * A2 - 4.0f * Alpha + 1.0f)
		+ To.ArriveTangent * (3.0f * A2 - 2.0f * Alpha);
}

FHypertubeLine GetPointsFrom(const FHypertubeLine& Line, int32 FirstIndex)
{
	FHypertubeLine Result;
	for (int32 Index = FirstIndex; Index < Line.Num(); ++Index)
	{
		Result.Add(Line[Index]);
	}
	return Result;
}

/** Returns the rest of the line, starting on the curve after this point. Alpha is the position on that curve, from 0 to 1. */
FHypertubeLine CutCurve(const FHypertubeLine& Line, int32 Index, float Alpha)
{
	const FSplinePointData& From = Line[Index];
	const FSplinePointData& To = Line[Index + 1];
	const FVector Start = GetCurveLocation(From, To, Alpha);
	const bool bIsLastCurve = Index + 2 == Line.Num();
	if ((Start - To.Location).Size() < SamePointDistance && !bIsLastCurve)
	{
		return GetPointsFrom(Line, Index + 1);
	}

	// Scaling the tangents by what is left of the curve keeps its shape.
	const float Rest = 1.0f - Alpha;
	FHypertubeLine Result({HypertubeLine::MakePoint(Start, GetCurveTangent(From, To, Alpha) * Rest)});
	Result.Append(GetPointsFrom(Line, Index + 1));
	Result[1].ArriveTangent = To.ArriveTangent * Rest;
	return Result;
}

/** Returns true if the line through these points is straight and doesn't double back. */
bool IsStraight(const FSplinePointData& First, const FSplinePointData& Middle, const FSplinePointData& Last)
{
	const FVector Direction = (Last.Location - First.Location).GetSafeNormal();
	for (const FVector& Part : {First.LeaveTangent, Middle.Location - First.Location, Middle.ArriveTangent, Middle.LeaveTangent,
			 Last.Location - Middle.Location, Last.ArriveTangent})
	{
		const bool bTurns = (Part ^ Direction).Size() > StraightAngle * Part.Size();
		const bool bGoesBack = (Part | Direction) < 0.0f;
		if (bTurns || bGoesBack)
		{
			return false;
		}
	}
	return ((Middle.Location - First.Location) ^ Direction).Size() <= StraightDistance;
}
}

FSplinePointData HypertubeLine::MakePoint(const FVector& Location, const FVector& Tangent)
{
	FSplinePointData Point;
	Point.Location = Location;
	Point.ArriveTangent = Tangent;
	Point.LeaveTangent = Tangent;
	return Point;
}

FHypertubeLine HypertubeLine::Reverse(const FHypertubeLine& Line)
{
	FHypertubeLine Result;
	for (int32 Index = Line.Num() - 1; Index >= 0; --Index)
	{
		FSplinePointData Point = Line[Index];
		Point.ArriveTangent = -Line[Index].LeaveTangent;
		Point.LeaveTangent = -Line[Index].ArriveTangent;
		Result.Add(Point);
	}
	return Result;
}

float HypertubeLine::GetLength(const FHypertubeLine& Line)
{
	float Length = 0.0f;
	for (int32 Index = 0; Index + 1 < Line.Num(); ++Index)
	{
		FVector Last = Line[Index].Location;
		for (int32 Step = 1; Step <= CurveSteps; ++Step)
		{
			const FVector Next = GetCurveLocation(Line[Index], Line[Index + 1], float(Step) / CurveSteps);
			Length += (Next - Last).Size();
			Last = Next;
		}
	}
	return Length;
}

FHypertubeLine HypertubeLine::RemoveStart(const FHypertubeLine& Line, float Distance)
{
	for (int32 Index = 0; Index + 1 < Line.Num(); ++Index)
	{
		FVector Last = Line[Index].Location;
		for (int32 Step = 1; Step <= CurveSteps; ++Step)
		{
			const FVector Next = GetCurveLocation(Line[Index], Line[Index + 1], float(Step) / CurveSteps);
			const float StepLength = (Next - Last).Size();
			if (StepLength >= Distance)
			{
				// The curve is almost straight within a step, so interpolate.
				const float StepAlpha = Distance / FMath::Max(StepLength, 0.001f);
				return CutCurve(Line, Index, FMath::Min((Step - 1 + StepAlpha) / CurveSteps, 0.999f));
			}
			Distance -= StepLength;
			Last = Next;
		}
	}
	return {};
}

bool HypertubeLine::IsGentle(const FSplinePointData& From, const FSplinePointData& To, float MinRadius)
{
	for (int32 Step = 0; Step < CurveSteps; ++Step)
	{
		const FVector Tangent0 = GetCurveTangent(From, To, float(Step) / CurveSteps);
		const FVector Tangent1 = GetCurveTangent(From, To, float(Step + 1) / CurveSteps);
		const FVector Direction0 = Tangent0.GetSafeNormal();
		const FVector Direction1 = Tangent1.GetSafeNormal();
		// Arc length is angle times radius, and for small angles the difference between directions is the angle.
		const float StepLength = (Tangent0 + Tangent1).Size() / (2.0f * CurveSteps);
		const float Angle = (Direction1 - Direction0).Size();
		const bool bTurnsBack = (Direction0 | Direction1) <= 0.0f;
		if (bTurnsBack || Angle * MinRadius > StepLength)
		{
			return false;
		}
	}
	return true;
}

FHypertubeLine HypertubeLine::Simplify(const FHypertubeLine& Line)
{
	FHypertubeLine Result;
	bool bRemovedPoint = false;
	for (int32 Index = 0; Index < Line.Num(); ++Index)
	{
		FSplinePointData Point = Line[Index];
		const bool bIsBetweenPoints = Result.Num() > 0 && Index + 1 < Line.Num();
		if (bIsBetweenPoints && IsStraight(Result.Last(), Point, Line[Index + 1]))
		{
			bRemovedPoint = true;
			continue;
		}
		if (bRemovedPoint)
		{
			// This section replaces several curves, so it needs longer tangents.
			const FVector Section = Point.Location - Result.Last().Location;
			Result.Last().LeaveTangent = Section;
			Point.ArriveTangent = Section;
			bRemovedPoint = false;
		}
		Result.Add(Point);
	}
	return Result;
}
