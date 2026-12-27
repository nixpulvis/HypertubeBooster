#pragma once

#include "CoreMinimal.h"

class AFGBuildablePipeHyper;
class AFGBuildablePipeHyperAttachment;
class UFGConstructDisqualifier;
class UFGPipeConnectionComponentBase;

/**
 * Cuts and joins hypertubes when a regulator is built or dismantled.
 *
 * Tubes can't change shape once they are built, so both operations replace a tube with a new one that looks the same.
 */
namespace HypertubeJoin
{
/** Call once, before a world loads. */
void LoadContent();

/** Returns the tube connected to this end, or null. */
AFGBuildablePipeHyper* GetTubeAt(const UFGPipeConnectionComponentBase* End);

/** Does nothing if either end is null or already connected. */
void Connect(UFGPipeConnectionComponentBase* End0, UFGPipeConnectionComponentBase* End1);

/**
 * Finds a free end that touches this one and faces it, or returns null. The game's own search relies on collision, so it misses tubes made
 * in the same tick.
 */
UFGPipeConnectionComponentBase* FindFreeEndAt(const UFGPipeConnectionComponentBase* End);

/** Returns false if either end is null or its building is being dismantled. */
bool CanJoin(const UFGPipeConnectionComponentBase* End0, const UFGPipeConnectionComponentBase* End1);

/**
 * Closes the gap between two free ends. Server only.
 *
 * Tubes at the ends are merged or extended if possible. Otherwise a short tube fills the gap. Tubes that go through a floor or wall hole
 * are left alone.
 */
void Join(UFGPipeConnectionComponentBase* End0, UFGPipeConnectionComponentBase* End1);

enum class ECutResult : uint8
{
	Possible,
	NoTube,
	/** Too little of the tube would be left. */
	TooShort,
	/** The tube curves too much near its start. */
	TooSharp,
};

/**
 * Checks if a building of this length can replace the start of the tube at NeighborEnd, which is the connection of the building before the
 * tube.
 */
ECutResult CanCut(const UFGPipeConnectionComponentBase* NeighborEnd, float Length);

/**
 * Removes the start of the tube at NeighborEnd to make space for a building of this length. Server only.
 *
 * OutFarEnd is the new start of the tube. If the whole tube was replaced, it is whatever the tube was connected to, or null. Returns the
 * cost of the removed part, in units of the tube recipe.
 */
int32 Cut(UFGPipeConnectionComponentBase* NeighborEnd, float Length, UFGPipeConnectionComponentBase*& OutFarEnd);

// For the build gun. These do nothing if there is no tube at NeighborEnd.

/** Returns the reason to show if the tube can't be cut, or null. */
TSubclassOf<UFGConstructDisqualifier> GetCutProblem(const UFGPipeConnectionComponentBase* NeighborEnd, float Length);

/** Cuts the tube and adds the cost of the removed part to the building. Returns the new start of the tube, or null. */
UFGPipeConnectionComponentBase* MakeSpace(
	AFGBuildablePipeHyperAttachment* Building, UFGPipeConnectionComponentBase* NeighborEnd, float Length);

/** Connects the other end of the building to the result of MakeSpace. */
void ConnectFarEnd(const AFGBuildablePipeHyperAttachment* Building, const UFGPipeConnectionComponentBase* NeighborEnd,
	UFGPipeConnectionComponentBase* FarEnd);
}
