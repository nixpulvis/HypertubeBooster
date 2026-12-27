#include "HypertubeRegulatorWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/NativeWidgetHost.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "FGHUD.h"
#include "FGInputSettings.h"
#include "FGPlayerController.h"
#include "FGPlayerInput.h"
#include "GameplayTagContainer.h"
#include "HypertubeRegulator.h"
#include "HypertubeRegulatorAssets.h"
#include "InputAction.h"
#include "UI/FGGameUI.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HypertubeRegulator"

namespace
{
// Typefaces of the game's font.
const FName Regular(TEXT("Regular"));
const FName SemiBold(TEXT("SemiBold"));
const FName Bold(TEXT("Bold"));

/** Does nothing if a game update removed the property. */
template <typename PropertyType, typename ValueType>
void SetPropertyByName(UObject* Object, const TCHAR* Name, const ValueType& Value)
{
	if (const PropertyType* Property = FindFProperty<PropertyType>(Object->GetClass(), Name))
	{
		Property->SetPropertyValue_InContainer(Object, Value);
	}
}

TAttribute<EVisibility> VisibleIf(TFunction<bool()> Condition)
{
	return TAttribute<EVisibility>::CreateLambda([Condition]() { return Condition() ? EVisibility::Visible : EVisibility::Collapsed; });
}
}

UHypertubeRegulatorWidget::UHypertubeRegulatorWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	mUseKeyboard = true;
	mUseMouse = true;
	mUseGamepadCursor = true;
	// Otherwise the window can take focus from the number box while typing.
	mRestoreFocusWhenLost = false;
	SetIsFocusable(true);
}

void UHypertubeRegulatorWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Style.Load();

	// This widget covers the screen so it keeps keyboard focus when the player clicks outside the frame.
	SetVisibility(ESlateVisibility::Visible);
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Root;

	ControlsHost = WidgetTree->ConstructWidget<UNativeWidgetHost>();
	UWidget* Window = MakeFrame(ControlsHost);
	if (Window == nullptr)
	{
		Window = ControlsHost;
	}
	UOverlaySlot* WindowSlot = Root->AddChildToOverlay(Window);
	WindowSlot->SetHorizontalAlignment(HAlign_Center);
	WindowSlot->SetVerticalAlignment(VAlign_Center);
}

void UHypertubeRegulatorWidget::NativeConstruct()
{
	Super::NativeConstruct();
	UpdateInteractKey();
	if (AHypertubeRegulator* Regulator = GetRegulator())
	{
		LastKnown = Edited = Regulator->GetSettings();
	}
	UpdateDirections();
	// Slate can release the controls when the window closes, so make them again each time.
	ControlsHost->SetContent(MakeControls());
}

void UHypertubeRegulatorWidget::NativeDestruct()
{
	if (AHypertubeRegulator* Regulator = GetRegulator())
	{
		Regulator->OnWindowClosed();
	}
	Super::NativeDestruct();
}

void UHypertubeRegulatorWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const AHypertubeRegulator* Regulator = GetRegulator();
	if (Regulator != nullptr && !(Regulator->GetSettings() == LastKnown))
	{
		LastKnown = Edited = Regulator->GetSettings();
	}

	for (const EDirection Direction : {EDirection::Orange, EDirection::Blue})
	{
		// Lighten the fill so the number on top stays readable.
		const FLinearColor Light = FMath::Lerp(FLinearColor::White, GetAccentColor(Direction), 0.55f);
		Style.SetNumberBoxFill(Direction, Edited.bSameInBothDirections ? FLinearColor(0.25f, 0.25f, 0.25f) : Light);
	}
}

void UHypertubeRegulatorWidget::Close()
{
	// Taking focus from the number box commits the number being typed.
	SetKeyboardFocus();

	const APlayerController* Player = GetOwningPlayer();
	const AFGHUD* Hud = Player != nullptr ? Cast<AFGHUD>(Player->GetHUD()) : nullptr;
	if (Hud != nullptr && Hud->GetGameUI() != nullptr)
	{
		Hud->GetGameUI()->PopWidget(this);
	}
}

void UHypertubeRegulatorWidget::OnEscapePressed_Implementation()
{
	Close();
}

void UHypertubeRegulatorWidget::UpdateInteractKey()
{
	const APlayerController* Player = GetOwningPlayer();
	const UFGPlayerInput* Input = Player != nullptr ? Cast<UFGPlayerInput>(Player->PlayerInput) : nullptr;
	const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Input.PlayerActions.Use"), false);
	const UInputAction* Action = Tag.IsValid() ? UFGInputSettings::Get()->GetInputActionForTag(Tag).LoadSynchronous() : nullptr;
	FKey Key;
	TArray<FKey> ModifierKeys;
	if (Input != nullptr && Action != nullptr && Input->GetCurrentMappingForInputAction(Action, Key, &ModifierKeys, NAME_None, nullptr)
		&& Key.IsValid())
	{
		InteractKey = Key;
	}
}

FReply UHypertubeRegulatorWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// The number box swallows typed keys, so check for the interact key here first. Keys that can be part of a number must still reach the
	// box.
	const TCHAR Character = static_cast<TCHAR>(InKeyEvent.GetCharacter());
	const bool bTypesNumber = FChar::IsDigit(Character) || Character == TEXT('.') || Character == TEXT(',') || Character == TEXT('-');
	const bool bInteract = InKeyEvent.GetKey() == InteractKey && !bTypesNumber;
	if (!bInteract && InKeyEvent.GetKey() != EKeys::Escape)
	{
		return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
	}

	// Holding the key that opened the window must not close it.
	if (!InKeyEvent.IsRepeat())
	{
		Close();
	}
	return FReply::Handled();
}

FReply UHypertubeRegulatorWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
}

AHypertubeRegulator* UHypertubeRegulatorWidget::GetRegulator() const
{
	AHypertubeRegulator* Regulator = Cast<AHypertubeRegulator>(mInteractObject);
	return IsValid(Regulator) ? Regulator : nullptr;
}

bool UHypertubeRegulatorWidget::HasPower() const
{
	const AHypertubeRegulator* Regulator = GetRegulator();
	return Regulator != nullptr && Regulator->HasPower();
}

void UHypertubeRegulatorWidget::Apply()
{
	// The server does the same, so the window shows the right values immediately.
	Edited = Edited.GetSanitized();
	if (AHypertubeRegulator* Regulator = GetRegulator())
	{
		Regulator->RequestSettings(Cast<AFGPlayerController>(GetOwningPlayer()), Edited);
	}
}

FHypertubeRegulatorRule& UHypertubeRegulatorWidget::EditRule(EDirection Direction)
{
	return Direction == EDirection::Orange ? Edited.Orange : Edited.Blue;
}

const FHypertubeRegulatorRule& UHypertubeRegulatorWidget::GetEditedRule(EDirection Direction) const
{
	return Direction == EDirection::Orange ? Edited.Orange : Edited.Blue;
}

FLinearColor UHypertubeRegulatorWidget::GetAccentColor(EDirection Direction) const
{
	if (Edited.bSameInBothDirections)
	{
		return FHypertubeRegulatorStyle::NeutralColor;
	}
	return Direction == FirstDirection ? FHypertubeRegulatorStyle::FirstSectionColor : FHypertubeRegulatorStyle::SecondSectionColor;
}

void UHypertubeRegulatorWidget::UpdateDirections()
{
	const AHypertubeRegulator* Regulator = GetRegulator();
	const APlayerController* Player = GetOwningPlayer();
	if (Regulator == nullptr || Player == nullptr || Player->PlayerCameraManager == nullptr)
	{
		return;
	}
	const TOptional<EDirection> Entering = Regulator->GetEnteringDirection();
	bOnEntrance = Entering.IsSet();
	FirstDirection = Entering.Get(EDirection::Orange);

	// Orange goes along the building's X axis.
	const FVector Orange = Regulator->GetActorForwardVector();
	const FVector CameraRight = FRotationMatrix(Player->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
	OrangeView = GetHypertubeRegulatorView(Orange, CameraRight);
	BlueView = GetHypertubeRegulatorView(-Orange, CameraRight);
}

const FSlateBrush* UHypertubeRegulatorWidget::GetDirectionArrow(EDirection Direction) const
{
	return &Style.GetArrow(Direction == EDirection::Orange ? OrangeView : BlueView);
}

FText UHypertubeRegulatorWidget::GetPowerText() const
{
	const AHypertubeRegulator* Regulator = GetRegulator();
	if (Regulator == nullptr)
	{
		return FText::GetEmpty();
	}
	const FText Megawatts = FText::AsNumber(Regulator->GetProducingPowerConsumptionBase());
	if (Regulator->IsPoweredByEntrance())
	{
		return FText::Format(HasPower() ? LOCTEXT("EntrancePowerOn", "Power Consumption: {0} MW (via Hypertube Entrance)")
										: LOCTEXT("EntrancePowerOff", "Hypertube Entrance has no power ({0} MW required)"),
			Megawatts);
	}
	return FText::Format(
		HasPower() ? LOCTEXT("PowerOn", "Power Consumption: {0} MW") : LOCTEXT("PowerOff", "No Power ({0} MW required)"), Megawatts);
}

FText UHypertubeRegulatorWidget::GetRuleTitle(EDirection Direction) const
{
	if (Edited.bSameInBothDirections)
	{
		return LOCTEXT("SameTitle", "Speed");
	}
	if (bOnEntrance)
	{
		return Direction == FirstDirection ? LOCTEXT("EnteringTitle", "Entering") : LOCTEXT("ExitingTitle", "Exiting");
	}
	switch (Direction == EDirection::Orange ? OrangeView : BlueView)
	{
	case EHypertubeRegulatorView::Right:
		return LOCTEXT("RightTitle", "Moving Right");
	case EHypertubeRegulatorView::Left:
		return LOCTEXT("LeftTitle", "Moving Left");
	case EHypertubeRegulatorView::Up:
		return LOCTEXT("UpTitle", "Moving Up");
	case EHypertubeRegulatorView::Down:
		return LOCTEXT("DownTitle", "Moving Down");
	case EHypertubeRegulatorView::Away:
		return LOCTEXT("AwayTitle", "Moving Away");
	default:
		return LOCTEXT("CloserTitle", "Moving Closer");
	}
}

FText UHypertubeRegulatorWidget::GetModeHelp(EDirection Direction) const
{
	switch (GetEditedRule(Direction).Mode)
	{
	case EHypertubeRegulatorMode::AtLeast:
		return LOCTEXT("AtLeastHelp", "Boosts slower pioneers to this speed. Faster pioneers are not affected.");
	case EHypertubeRegulatorMode::AtMost:
		return LOCTEXT("AtMostHelp", "Slows faster pioneers down to this speed. Slower pioneers are not affected.");
	case EHypertubeRegulatorMode::Exactly:
		return LOCTEXT("ExactlyHelp", "Sets all pioneers to this speed.");
	default:
		return FText::Format(
			LOCTEXT("MultiplierHelp", "Multiplies the current speed. Values below 1 slow pioneers down, to a minimum of {0} km/h."),
			FText::AsNumber(FHypertubeRegulatorRule::MinSpeedKmh));
	}
}

UUserWidget* UHypertubeRegulatorWidget::MakeFrame(UWidget* Content)
{
	UClass* FrameClass = HypertubeRegulatorAssets::LoadBlueprint<UUserWidget>(
		TEXT("/Game/FactoryGame/Interface/UI/Widget_Window_DarkMode.Widget_Window_DarkMode_C"));
	UUserWidget* Frame = FrameClass != nullptr ? WidgetTree->ConstructWidget<UUserWidget>(FrameClass) : nullptr;
	if (Frame == nullptr)
	{
		return nullptr;
	}

	// The frame reads these when it is first shown.
	SetPropertyByName<FTextProperty>(Frame, TEXT("mTitleText"), LOCTEXT("Title", "Hypertube Regulator"));
	SetPropertyByName<FBoolProperty>(Frame, TEXT("mShowInventory"), false);
	SetPropertyByName<FBoolProperty>(Frame, TEXT("mCanShowInventory"), false);
	SetPropertyByName<FBoolProperty>(Frame, TEXT("mCreateInventoryAddonOnConstruction"), false);
	if (const FMulticastDelegateProperty* OnClose = FindFProperty<FMulticastDelegateProperty>(FrameClass, TEXT("OnClose")))
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UHypertubeRegulatorWidget, Close));
		OnClose->AddDelegate(Delegate, Frame);
	}
	Frame->SetContentForSlot(TEXT("WindowBody"), AddBackground(Content));
	return Frame;
}

UWidget* UHypertubeRegulatorWidget::AddBackground(UWidget* Content)
{
	// The game's windows add this background themselves; it isn't part of the frame.
	UClass* BackgroundClass = HypertubeRegulatorAssets::LoadBlueprint<UUserWidget>(
		TEXT("/Game/FactoryGame/Interface/UI/InGame/Widget_Window_ContentBackground_DarkMode.Widget_Window_ContentBackground_DarkMode_C"));
	UUserWidget* Background = BackgroundClass != nullptr ? WidgetTree->ConstructWidget<UUserWidget>(BackgroundClass) : nullptr;
	if (Background == nullptr)
	{
		return Content;
	}

	UOverlay* Layers = WidgetTree->ConstructWidget<UOverlay>();
	for (UWidget* Layer : {static_cast<UWidget*>(Background), Content})
	{
		UOverlaySlot* LayerSlot = Layers->AddChildToOverlay(Layer);
		LayerSlot->SetHorizontalAlignment(HAlign_Fill);
		LayerSlot->SetVerticalAlignment(VAlign_Fill);
	}
	return Layers;
}

// clang-format off

TSharedRef<SWidget> UHypertubeRegulatorWidget::MakeControls()
{
	return SNew(SBox).WidthOverride(600.0f)
	[
		SNew(SBorder).BorderImage(&Style.Panel).Padding(FMargin(28.0f, 20.0f, 28.0f, 28.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[MakePowerRow()]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)[MakeSameOrDifferentRow()]
			+ SVerticalBox::Slot().AutoHeight()[MakeRuleSection(FirstDirection)]
			+ SVerticalBox::Slot().AutoHeight()[MakeRuleSection(FirstDirection == EDirection::Orange ? EDirection::Blue : EDirection::Orange)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 16.0f, 0.0f, 0.0f)[MakeSwapButton()]
		]
	];
}

TSharedRef<SWidget> UHypertubeRegulatorWidget::MakePowerRow()
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SImage)
			.Image_Lambda([this]() { return HasPower() ? &Style.PowerLightOn : &Style.PowerLightOff; })
			.DesiredSizeOverride(FVector2D(36.0f, 36.0f))
		]
		+ SHorizontalBox::Slot().VAlign(VAlign_Center)
		[
			MakeText(TAttribute<FText>::CreateLambda([this]() { return GetPowerText(); }), Regular, 11, FSlateColor(FHypertubeRegulatorStyle::PanelTextColor))
		];
}

TSharedRef<SWidget> UHypertubeRegulatorWidget::MakeSameOrDifferentRow()
{
	auto MakeButton = [this](const FText& Label, bool bSame)
	{
		return MakeToggleButton(Label,
			[this, bSame]() { return Edited.bSameInBothDirections == bSame; },
			[]() { return FHypertubeRegulatorStyle::NeutralColor; },
			[this, bSame]()
			{
				if (bSame && !Edited.bSameInBothDirections)
				{
					// Both directions use the orange rule, so keep the one shown at the top.
					Edited.Orange = GetEditedRule(FirstDirection);
				}
				Edited.bSameInBothDirections = bSame;
				Apply();
			});
	};
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().Padding(0.0f, 0.0f, 4.0f, 0.0f)[MakeButton(LOCTEXT("Same", "Both Directions"), true)]
		+ SHorizontalBox::Slot().Padding(4.0f, 0.0f, 0.0f, 0.0f)[MakeButton(LOCTEXT("Different", "Per Direction"), false)];
}

TSharedRef<SWidget> UHypertubeRegulatorWidget::MakeSwapButton()
{
	return SNew(SBox).WidthOverride(200.0f).Visibility(VisibleIf([this]() { return !Edited.bSameInBothDirections; }))
	[
		MakeToggleButton(LOCTEXT("Swap", "Swap Directions"),
			[]() { return false; },
			[]() { return FHypertubeRegulatorStyle::NeutralColor; },
			[this]()
			{
				Swap(Edited.Orange, Edited.Blue);
				Apply();
			})
	];
}

TSharedRef<SWidget> UHypertubeRegulatorWidget::MakeRuleSection(EDirection Direction)
{
	// The orange section doubles as the section for both directions.
	return SNew(SVerticalBox).Visibility(VisibleIf([this, Direction]() { return Direction == EDirection::Orange || !Edited.bSameInBothDirections; }))
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 18.0f, 0.0f, 0.0f)[MakeModeRow(Direction)]
		// The screen image has a soft edge. Widen it to line up with the buttons.
		+ SVerticalBox::Slot().AutoHeight().Padding(-6.0f, 3.0f, -6.0f, 0.0f)[MakeRuleScreen(Direction)];
}

TSharedRef<SWidget> UHypertubeRegulatorWidget::MakeRuleScreen(EDirection Direction)
{
	const TSharedRef<STextBlock> Title = MakeText(TAttribute<FText>::CreateLambda([this, Direction]() { return GetRuleTitle(Direction); }), Bold, 13, FSlateColor(FHypertubeRegulatorStyle::ScreenTextColor));
	const TSharedRef<STextBlock> Help = MakeText(TAttribute<FText>::CreateLambda([this, Direction]() { return GetModeHelp(Direction); }), Regular, 10, FSlateColor(FHypertubeRegulatorStyle::ScreenHelpColor));
	Help->SetAutoWrapText(true);
	const TSharedRef<SWidget> Arrow = SNew(SImage)
		.Image(GetDirectionArrow(Direction))
		.DesiredSizeOverride(FVector2D(22.0f, 22.0f))
		.ColorAndOpacity_Lambda([this, Direction]() { return FSlateColor(GetAccentColor(Direction)); })
		.Visibility(VisibleIf([this]() { return !Edited.bSameInBothDirections; }));

	return SNew(SBorder).BorderImage(&Style.Screen).Padding(FMargin(22.0f, 16.0f, 22.0f, 20.0f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 14.0f, 0.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)[Arrow]
				+ SHorizontalBox::Slot().VAlign(VAlign_Center)[Title]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)[Help]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MakeNumberBox(Direction, false)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MakeNumberBox(Direction, true)]
	];
}

TSharedRef<SWidget> UHypertubeRegulatorWidget::MakeModeRow(EDirection Direction)
{
	auto MakeButton = [this, Direction](const FText& Label, EHypertubeRegulatorMode Mode)
	{
		return MakeToggleButton(Label,
			[this, Direction, Mode]() { return GetEditedRule(Direction).Mode == Mode; },
			[this, Direction]() { return GetAccentColor(Direction); },
			[this, Direction, Mode]()
			{
				EditRule(Direction).Mode = Mode;
				Apply();
			});
	};
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().Padding(0.0f, 0.0f, 4.0f, 0.0f)[MakeButton(LOCTEXT("AtLeast", "At Least"), EHypertubeRegulatorMode::AtLeast)]
		+ SHorizontalBox::Slot().Padding(4.0f, 0.0f)[MakeButton(LOCTEXT("AtMost", "At Most"), EHypertubeRegulatorMode::AtMost)]
		+ SHorizontalBox::Slot().Padding(4.0f, 0.0f)[MakeButton(LOCTEXT("Exactly", "Exactly"), EHypertubeRegulatorMode::Exactly)]
		+ SHorizontalBox::Slot().Padding(4.0f, 0.0f, 0.0f, 0.0f)[MakeButton(LOCTEXT("Multiplier", "Multiply"), EHypertubeRegulatorMode::Multiplier)];
}

TSharedRef<SWidget> UHypertubeRegulatorWidget::MakeNumberBox(EDirection Direction, bool bMultiplier)
{
	using FRule = FHypertubeRegulatorRule;

	float FRule::* const Value = bMultiplier ? &FRule::Multiplier : &FRule::SpeedKmh;
	const float Min = bMultiplier ? FRule::MinMultiplier : FRule::MinSpeedKmh;
	const float Max = bMultiplier ? FRule::MaxMultiplier : FRule::MaxSpeedKmh;
	const FText Unit = bMultiplier ? LOCTEXT("Times", "x") : LOCTEXT("Kmh", "km/h");

	// Dragging and typing only change the window. The value is sent once it is committed.
	const TSharedRef<SWidget> Box = SNew(SSpinBox<float>)
		.Style(&Style.GetNumberBox(Direction))
		.Font(Style.GetFont(Bold, 17))
		.Justification(ETextJustify::Center)
		.MinValue(Min).MaxValue(Max).MinSliderValue(Min).MaxSliderValue(Max)
		.Delta(bMultiplier ? 0.05f : 5.0f)
		.MinFractionalDigits(0).MaxFractionalDigits(bMultiplier ? 2 : 1)
		.Value_Lambda([this, Direction, Value]() { return GetEditedRule(Direction).*Value; })
		.OnValueChanged_Lambda([this, Direction, Value](float NewValue) { EditRule(Direction).*Value = NewValue; })
		.OnValueCommitted_Lambda([this, Direction, Value](float NewValue, ETextCommit::Type)
		{
			EditRule(Direction).*Value = NewValue;
			Apply();
		})
		.OnEndSliderMovement_Lambda([this](float) { Apply(); });

	return SNew(SHorizontalBox)
		.Visibility(VisibleIf([this, Direction, bMultiplier]() { return (GetEditedRule(Direction).Mode == EHypertubeRegulatorMode::Multiplier) == bMultiplier; }))
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(150.0f).HeightOverride(46.0f)[Box]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(SBox).WidthOverride(42.0f)[MakeText(Unit, Regular, 11, FSlateColor(FHypertubeRegulatorStyle::ScreenHelpColor))]
		];
}

TSharedRef<SWidget> UHypertubeRegulatorWidget::MakeToggleButton(const FText& Label, TFunction<bool()> IsSelected, TFunction<FLinearColor()> GetColor, TFunction<void()> OnClicked)
{
	const TAttribute<FSlateColor> TextColor = TAttribute<FSlateColor>::CreateLambda([IsSelected, GetColor]()
	{
		return FSlateColor(IsSelected() ? FHypertubeRegulatorStyle::GetReadableTextColor(GetColor()) : FLinearColor::White);
	});
	return SNew(SButton).ButtonStyle(&Style.Button).ContentPadding(FMargin(3.0f)).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		.OnClicked_Lambda([OnClicked]()
		{
			OnClicked();
			return FReply::Handled();
		})
		[
			SNew(SBorder).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(6.0f, 9.0f))
			.BorderImage_Lambda([this, IsSelected]() { return IsSelected() ? &Style.RoundBox : &Style.Empty; })
			.BorderBackgroundColor_Lambda([GetColor]() { return FSlateColor(GetColor()); })
			[
				MakeText(Label, SemiBold, 12, TextColor)
			]
		];
}

TSharedRef<STextBlock> UHypertubeRegulatorWidget::MakeText(const TAttribute<FText>& Text, FName Typeface, int32 Size, const TAttribute<FSlateColor>& Color) const
{
	return SNew(STextBlock).Text(Text).Font(Style.GetFont(Typeface, Size)).ColorAndOpacity(Color);
}

// clang-format on

#undef LOCTEXT_NAMESPACE
