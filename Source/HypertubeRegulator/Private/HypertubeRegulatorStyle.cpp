#include "HypertubeRegulatorStyle.h"

#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "HypertubeRegulatorAssets.h"
#include "Styling/CoreStyle.h"

const FLinearColor FHypertubeRegulatorStyle::PanelTextColor(0.5f, 0.5f, 0.5f);
const FLinearColor FHypertubeRegulatorStyle::ScreenTextColor(0.03f, 0.03f, 0.03f);
const FLinearColor FHypertubeRegulatorStyle::ScreenHelpColor(0.13f, 0.13f, 0.13f);
const FLinearColor FHypertubeRegulatorStyle::FirstSectionColor(1.0f, 0.32f, 0.0f);
const FLinearColor FHypertubeRegulatorStyle::SecondSectionColor(0.0f, 0.15f, 1.0f);
const FLinearColor FHypertubeRegulatorStyle::NeutralColor(0.79f, 0.78f, 0.77f);

namespace
{
const FLinearColor NumberBoxColor(0.7f, 0.7f, 0.7f);
const FLinearColor NumberBoxHoverColor(0.8f, 0.8f, 0.8f);
/** Above 1 to brighten the button image. */
const FLinearColor ButtonHoverColor(1.6f, 1.6f, 1.6f);

FSlateBrush MakeImageBrush(const TCHAR* Path)
{
	FSlateBrush Brush;
	if (UTexture2D* Texture = HypertubeRegulatorAssets::LoadAsset<UTexture2D>(Path))
	{
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2f(Texture->GetSizeX(), Texture->GetSizeY());
	}
	return Brush;
}

/** Makes a brush that stretches only its center. Border is a fraction of the image size, up to 0.5. */
FSlateBrush MakeBoxBrush(const TCHAR* Path, float Border)
{
	FSlateBrush Brush = MakeImageBrush(Path);
	Brush.DrawAs = ESlateBrushDrawType::Box;
	Brush.Margin = FMargin(Border);
	return Brush;
}

FSlateBrush WithColor(FSlateBrush Brush, const FLinearColor& Color)
{
	Brush.TintColor = Color;
	return Brush;
}
}

void FHypertubeRegulatorStyle::Load()
{
	Font = HypertubeRegulatorAssets::LoadAsset<UFont>(TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText"));

	// Borders are in pixels, divided by the image size.
	Panel = MakeBoxBrush(TEXT("/Game/FactoryGame/Interface/UI/Assets/Shared/TXUI_ButtonPanel.TXUI_ButtonPanel"), 24.0f / 256.0f);
	Screen = MakeBoxBrush(TEXT("/Game/FactoryGame/Interface/UI/Assets/Shared/TXUI_Screen.TXUI_Screen"), 20.0f / 64.0f);
	RoundBox = MakeBoxBrush(
		TEXT("/Game/FactoryGame/Interface/UI/Assets/Shared/WindowWidget/RectangleBackground_Rounded.RectangleBackground_Rounded"),
		5.0f / 16.0f);
	PowerLightOn = MakeImageBrush(TEXT("/Game/FactoryGame/Interface/UI/Assets/Shared/LED_on.LED_on"));
	PowerLightOff = MakeImageBrush(TEXT("/Game/FactoryGame/Interface/UI/Assets/Shared/LED_off.LED_off"));
	ArrowRight =
		MakeImageBrush(TEXT("/Game/FactoryGame/Interface/UI/Assets/MonochromeIcons/TXUI_MIcon_Arrow_Right.TXUI_MIcon_Arrow_Right"));
	ArrowLeft = MakeImageBrush(TEXT("/Game/FactoryGame/Interface/UI/Assets/MonochromeIcons/TXUI_MIcon_Arrow_Left.TXUI_MIcon_Arrow_Left"));
	ArrowUp = MakeImageBrush(TEXT("/Game/FactoryGame/Interface/UI/Assets/MonochromeIcons/TXUI_MIcon_Arrow_Up.TXUI_MIcon_Arrow_Up"));
	ArrowDown = MakeImageBrush(TEXT("/Game/FactoryGame/Interface/UI/Assets/MonochromeIcons/TXUI_MIcon_Arrow_Down.TXUI_MIcon_Arrow_Down"));
	Empty.DrawAs = ESlateBrushDrawType::NoDrawType;
	// Empty brushes still take up space, which would push the number off center.
	Empty.ImageSize = FVector2f::ZeroVector;

	const FSlateBrush ButtonUp =
		MakeBoxBrush(TEXT("/Game/FactoryGame/Interface/UI/Assets/Shared/TXUI_DarkButton.TXUI_DarkButton"), 8.0f / 64.0f);
	const FSlateBrush ButtonDown =
		MakeBoxBrush(TEXT("/Game/FactoryGame/Interface/UI/Assets/Shared/TXUI_DarkButton_Selected.TXUI_DarkButton_Selected"), 8.0f / 64.0f);
	Button.SetNormal(ButtonUp);
	Button.SetHovered(WithColor(ButtonUp, ButtonHoverColor));
	Button.SetPressed(ButtonDown);
	Button.SetDisabled(ButtonUp);
	Button.SetNormalPadding(FMargin(0.0f));
	Button.SetPressedPadding(FMargin(0.0f));

	OrangeNumberBox = FCoreStyle::Get().GetWidgetStyle<FSpinBoxStyle>("SpinBox");
	OrangeNumberBox.BackgroundBrush = WithColor(RoundBox, NumberBoxColor);
	OrangeNumberBox.ActiveBackgroundBrush = OrangeNumberBox.BackgroundBrush;
	OrangeNumberBox.HoveredBackgroundBrush = WithColor(RoundBox, NumberBoxHoverColor);
	OrangeNumberBox.ActiveFillBrush = RoundBox;
	OrangeNumberBox.HoveredFillBrush = RoundBox;
	OrangeNumberBox.InactiveFillBrush = RoundBox;
	OrangeNumberBox.ArrowsImage = Empty;
	OrangeNumberBox.ForegroundColor = ScreenTextColor;
	OrangeNumberBox.TextPadding = FMargin(6.0f, 8.0f);
	BlueNumberBox = OrangeNumberBox;
}

FSlateFontInfo FHypertubeRegulatorStyle::GetFont(FName Typeface, int32 Size) const
{
	return Font != nullptr ? FSlateFontInfo(Font, Size, Typeface) : FCoreStyle::GetDefaultFontStyle(Typeface, Size);
}

const FSlateBrush& FHypertubeRegulatorStyle::GetArrow(EHypertubeRegulatorView View) const
{
	switch (View)
	{
	case EHypertubeRegulatorView::Right:
		return ArrowRight;
	case EHypertubeRegulatorView::Left:
		return ArrowLeft;
	case EHypertubeRegulatorView::Up:
	case EHypertubeRegulatorView::Away:
		return ArrowUp;
	default:
		return ArrowDown;
	}
}

const FSpinBoxStyle& FHypertubeRegulatorStyle::GetNumberBox(EHypertubeRegulatorDirection Direction) const
{
	return Direction == EHypertubeRegulatorDirection::Orange ? OrangeNumberBox : BlueNumberBox;
}

void FHypertubeRegulatorStyle::SetNumberBoxFill(EHypertubeRegulatorDirection Direction, const FLinearColor& Color)
{
	FSpinBoxStyle& NumberBox = Direction == EHypertubeRegulatorDirection::Orange ? OrangeNumberBox : BlueNumberBox;
	NumberBox.ActiveFillBrush.TintColor = Color;
	NumberBox.HoveredFillBrush.TintColor = Color;
	NumberBox.InactiveFillBrush.TintColor = Color;
}

FLinearColor FHypertubeRegulatorStyle::GetReadableTextColor(const FLinearColor& Background)
{
	return Background.GetLuminance() > 0.3f ? ScreenTextColor : FLinearColor::White;
}
