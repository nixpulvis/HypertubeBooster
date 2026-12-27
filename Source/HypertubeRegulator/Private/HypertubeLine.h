#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildablePipeHyper.h"

/**
 * The center line of a hypertube, as the game stores it. Points are joined by cubic Hermite curves, which leave along LeaveTangent and
 * arrive along ArriveTangent.
 */
using FHypertubeLine = TArray<FSplinePointData>;

/** Geometry for hypertube center lines. All distances are in centimeters. */
namespace HypertubeLine
{
/** Uses the same tangent on both sides. */
FSplinePointData MakePoint(const FVector& Location, const FVector& Tangent);

FHypertubeLine Reverse(const FHypertubeLine& Line);

float GetLength(const FHypertubeLine& Line);

/** Removes this much from the start. The rest keeps its shape. Returns an empty line if it is too short. */
FHypertubeLine RemoveStart(const FHypertubeLine& Line, float Distance);

/** Returns true if the curve is never tighter than a circle with this radius. */
bool IsGentle(const FSplinePointData& From, const FSplinePointData& To, float MinRadius);

/** Removes points that a straight section doesn't need. Otherwise tubes gain points each time a regulator is built and dismantled. */
FHypertubeLine Simplify(const FHypertubeLine& Line);
}
