#pragma once

#include "CoreMinimal.h"
#include "HypertubeRegulatorSettings.h"
#include "HypertubeRegulatorStyle.h"
#include "HypertubeRegulatorView.h"
#include "InputCoreTypes.h"
#include "UI/FGInteractWidget.h"
#include "HypertubeRegulatorWidget.generated.h"

class AHypertubeRegulator;
class STextBlock;
class UNativeWidgetHost;

/**
 * The window for configuring a regulator. The frame is a Blueprint from the game, and the controls inside it are Slate. If a game update
 * moves the frame, the controls still show without it.
 *
 * Controls read from Edited every frame. To change something, they write to Edited and call Apply.
 */
UCLASS()
class UHypertubeRegulatorWidget : public UFGInteractWidget
{
	GENERATED_BODY()

public:
	UHypertubeRegulatorWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void OnEscapePressed_Implementation() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	using EDirection = EHypertubeRegulatorDirection;

	/** Can be null, since the regulator may be dismantled while the window is open. */
	AHypertubeRegulator* GetRegulator() const;
	bool HasPower() const;

	/** Sends the edited settings to the regulator. */
	void Apply();

	/** Also bound to the frame's close button. */
	UFUNCTION()
	void Close();

	/** Looks up the key bound to interacting, which also closes the window. */
	void UpdateInteractKey();

	FHypertubeRegulatorRule& EditRule(EDirection Direction);
	const FHypertubeRegulatorRule& GetEditedRule(EDirection Direction) const;

	/** Updates how each direction looks to the player, and which one is on top. */
	void UpdateDirections();

	FLinearColor GetAccentColor(EDirection Direction) const;

	const FSlateBrush* GetDirectionArrow(EDirection Direction) const;
	FText GetPowerText() const;
	FText GetRuleTitle(EDirection Direction) const;
	FText GetModeHelp(EDirection Direction) const;

	/** Adds the game's window background behind the content. */
	UWidget* AddBackground(UWidget* Content);

	/** Returns null if the game's frame can't be loaded. */
	UUserWidget* MakeFrame(UWidget* Content);

	TSharedRef<SWidget> MakeControls();
	TSharedRef<SWidget> MakePowerRow();
	TSharedRef<SWidget> MakeSameOrDifferentRow();
	TSharedRef<SWidget> MakeRuleSection(EDirection Direction);
	TSharedRef<SWidget> MakeRuleScreen(EDirection Direction);
	TSharedRef<SWidget> MakeModeRow(EDirection Direction);
	TSharedRef<SWidget> MakeSwapButton();
	/** Only visible while the selected mode uses its value. */
	TSharedRef<SWidget> MakeNumberBox(EDirection Direction, bool bMultiplier);
	TSharedRef<SWidget> MakeToggleButton(
		const FText& Label, TFunction<bool()> IsSelected, TFunction<FLinearColor()> GetColor, TFunction<void()> OnClicked);
	TSharedRef<STextBlock> MakeText(const TAttribute<FText>& Text, FName Typeface, int32 Size, const TAttribute<FSlateColor>& Color) const;

	/** What the window shows. Ahead of the regulator until the server answers. */
	FHypertubeRegulatorSettings Edited;

	/** The regulator's settings as last seen, to notice changes by other players. */
	FHypertubeRegulatorSettings LastKnown;

	/** The direction at the top. On an entrance, this is the way in. */
	EDirection FirstDirection = EDirection::Orange;

	bool bOnEntrance = false;

	EHypertubeRegulatorView OrangeView = EHypertubeRegulatorView::Right;
	EHypertubeRegulatorView BlueView = EHypertubeRegulatorView::Left;

	FKey InteractKey = EKeys::E;

	FHypertubeRegulatorStyle Style;

	/** Hosts the Slate controls inside the frame. */
	UPROPERTY(Transient)
	TObjectPtr<UNativeWidgetHost> ControlsHost;
};
