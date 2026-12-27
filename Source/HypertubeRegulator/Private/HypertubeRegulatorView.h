#pragma once

#include "CoreMinimal.h"

/** How a direction through a regulator looks to the player using the window. */
enum class EHypertubeRegulatorView : uint8
{
	Right,
	Left,
	Up,
	Down,
	Away,
	Closer,
};

/** CameraRight points to the right side of the screen. Both vectors must be normalized. Opposite directions give opposite results. */
inline EHypertubeRegulatorView GetHypertubeRegulatorView(const FVector& Direction, const FVector& CameraRight)
{
	if (FMath::Abs(Direction.Z) > 0.7)
	{
		return Direction.Z > 0.0 ? EHypertubeRegulatorView::Up : EHypertubeRegulatorView::Down;
	}
	// Compare only horizontal directions, so that looking up or down doesn't matter.
	const FVector CameraForward(CameraRight.Y, -CameraRight.X, 0.0);
	const double ToRight = Direction | CameraRight;
	const double ToFront = Direction | CameraForward;
	// Prefer right and left, which are easier to understand.
	if (FMath::Abs(ToRight) * 2.0 >= FMath::Abs(ToFront))
	{
		return ToRight > 0.0 ? EHypertubeRegulatorView::Right : EHypertubeRegulatorView::Left;
	}
	return ToFront > 0.0 ? EHypertubeRegulatorView::Away : EHypertubeRegulatorView::Closer;
}
