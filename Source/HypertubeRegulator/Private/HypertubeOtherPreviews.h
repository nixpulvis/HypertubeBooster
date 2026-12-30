#pragma once

#include "CoreMinimal.h"

class AFGBuildable;
class AFGPipeAttachmentHologram;
class AFGPipeHyperAttachmentHologram;
class AFGPipePartHologram;
class UFGPipeConnectionComponentBase;
struct FHitResult;

/**
 * Fixes the build gun previews of junctions, branches and entrances next to a regulator.
 *
 * Their connections are inside their models, so the game would place them partly inside the regulator. The game also keeps 1 m of tube at
 * each end when it splits a tube, so a branch can't touch a regulator, and sometimes ends up with no connections at all.
 *
 * With these hooks the models touch, and the tube gets shorter to make space.
 */
class FHypertubeOtherPreviews
{
public:
	/** Call once, when the game starts. */
	static void InstallHooks();

private:
	/** Returns the regulator end that the preview is on, or null. */
	static UFGPipeConnectionComponentBase* GetRegulatorEnd(const AFGPipeAttachmentHologram* Preview);

	/** Returns null if the building isn't straight there. */
	static const UFGPipeConnectionComponentBase* GetOppositeEnd(
		const AFGPipeAttachmentHologram* Preview, const UFGPipeConnectionComponentBase* End);

	/**
	 * Returns the length of tube that the building replaces, measured from the regulator. Returns 0 if there is nothing to cut, and then
	 * the game's own rules apply.
	 */
	static float GetCutLength(const AFGPipeAttachmentHologram* Preview, const UFGPipeConnectionComponentBase* RegulatorEnd);

	/**
	 * If the player points at a regulator and its nearest end has a tube, moves the hit to the start of that tube. The game can only use
	 * free ends. Returns false if the hit doesn't need to change.
	 */
	static bool FindTubeHit(const AFGPipeAttachmentHologram* Preview, const FHitResult& Hit, FHitResult& OutTubeHit);

	/** If the preview is on a tube, too close to a regulator, snaps it to the regulator. */
	static void MoveFromTubeToRegulator(AFGPipeAttachmentHologram* Preview);

	/** If the preview is on a regulator, moves it out until the models touch. */
	static void MoveOutOfRegulator(AFGPipeAttachmentHologram* Preview);

	/** If this is the preview of an entrance on a regulator, moves it out until the models touch. */
	static void MoveEntranceOutOfRegulator(AFGPipePartHologram* Preview);

	/** Replaces the game's rule that a preview can't be on an end that has a tube. */
	static void CheckCut(AFGPipeHyperAttachmentHologram* Preview);
};
