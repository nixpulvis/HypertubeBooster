#pragma once

#include "CoreMinimal.h"
#include "HypertubeRegulatorSettings.h"
#include "HypertubeRegulatorView.h"
#include "Styling/SlateTypes.h"

/**
 * Images, colors and fonts for the window, all taken from the game.
 *
 * Slate keeps pointers to these brushes and styles, so this must live as long as the window.
 */
struct FHypertubeRegulatorStyle
{
	static const FLinearColor PanelTextColor;
	static const FLinearColor ScreenTextColor;
	static const FLinearColor ScreenHelpColor;
	/** The top and bottom section. */
	static const FLinearColor FirstSectionColor;
	static const FLinearColor SecondSectionColor;
	/** For selected buttons that aren't tied to a direction. */
	static const FLinearColor NeutralColor;

	FSlateBrush Panel;
	/** The white background behind a value, including its dark frame. */
	FSlateBrush Screen;
	/** White, to be tinted. */
	FSlateBrush RoundBox;
	FSlateBrush PowerLightOn;
	FSlateBrush PowerLightOff;
	FSlateBrush Empty;
	FButtonStyle Button;

	void Load();

	/** Typeface is Regular, SemiBold or Bold. */
	FSlateFontInfo GetFont(FName Typeface, int32 Size) const;

	/** White, to be tinted. */
	const FSlateBrush& GetArrow(EHypertubeRegulatorView View) const;

	const FSpinBoxStyle& GetNumberBox(EHypertubeRegulatorDirection Direction) const;

	/** Sets the color of the part that shows how far the value is between its limits. */
	void SetNumberBoxFill(EHypertubeRegulatorDirection Direction, const FLinearColor& Color);

	static FLinearColor GetReadableTextColor(const FLinearColor& Background);

private:
	FSlateBrush ArrowRight;
	FSlateBrush ArrowLeft;
	FSlateBrush ArrowUp;
	FSlateBrush ArrowDown;

	/** Separate styles, since the fill colors can differ. */
	FSpinBoxStyle OrangeNumberBox;
	FSpinBoxStyle BlueNumberBox;

	/** Rooted by LoadAsset. */
	const UObject* Font = nullptr;
};
