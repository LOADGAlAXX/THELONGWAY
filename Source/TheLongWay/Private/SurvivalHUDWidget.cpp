#include "SurvivalHUDWidget.h"

#include "TLWWorldSeed.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "TLWRouteSubsystem.h"
#include "TLWStopSubsystem.h"
#include "TLWBiomes.h"
#include "Blueprint/WidgetTree.h"
#include "LongWayVehiclePawn.h"
#include "TLWExplorer.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SWidget.h"

namespace
{
    const FLinearColor PanelColor(0.025f, 0.035f, 0.04f, 0.82f);
    const FLinearColor LabelColor(0.86f, 0.85f, 0.78f, 1.0f);
    const FLinearColor HealthColor(0.66f, 0.19f, 0.16f, 1.0f);
    const FLinearColor FoodColor(0.67f, 0.49f, 0.17f, 1.0f);
    const FLinearColor WaterColor(0.22f, 0.48f, 0.62f, 1.0f);
}

TSharedRef<SWidget> USurvivalHUDWidget::RebuildWidget()
{
    // Slate takes the root during RebuildWidget, before NativeConstruct.
    if (WidgetTree && !WidgetTree->RootWidget) BuildLayout();
    return Super::RebuildWidget();
}

void USurvivalHUDWidget::BuildLayout()
{
    if (!WidgetTree)
    {
        return;
    }

    // Native UUserWidget instances can already have a root from their CDO or
    // a previous rebuild. Reuse an existing canvas and rebuild its children;
    // only replace the root when it is missing or the wrong panel type.
    UCanvasPanel* Canvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
    if (Canvas)
    {
        Canvas->ClearChildren();
    }
    else
    {
        Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HUDCanvas"));
        WidgetTree->RootWidget = Canvas;
    }
    Canvas->SetVisibility(ESlateVisibility::HitTestInvisible);

    UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SurvivalPanel"));
    Panel->SetBrushColor(PanelColor);
    Panel->SetPadding(FMargin(14.0f, 10.0f));
    UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Panel);
    PanelSlot->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f));
    PanelSlot->SetAlignment(FVector2D(0.0f, 1.0f));
    PanelSlot->SetPosition(FVector2D(28.0f, -28.0f));
    PanelSlot->SetSize(FVector2D(324.0f, 304.0f));

    UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SurvivalStack"));
    Panel->SetContent(Stack);

    const FSlateFontInfo LabelFont = FCoreStyle::GetDefaultFontStyle("Bold", 12);
    const auto AddMeter = [this, Stack, LabelFont](const TCHAR* Label, const FLinearColor& Color, UProgressBar*& OutBar)
    {
        UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
        if (FCString::Strcmp(Label, TEXT("FOOD")) == 0) FoodLabel = Text;
        if (FCString::Strcmp(Label, TEXT("WATER")) == 0) WaterLabel = Text;
        Text->SetText(FText::FromString(Label));
        Text->SetColorAndOpacity(FSlateColor(LabelColor));
        Text->SetFont(LabelFont);
        UVerticalBoxSlot* TextSlot = Stack->AddChildToVerticalBox(Text);
        TextSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 2.0f));

        OutBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
        OutBar->SetPercent(1.0f);
        OutBar->SetFillColorAndOpacity(Color);
        USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
        BarSize->SetWidthOverride(252.0f);
        BarSize->SetHeightOverride(14.0f);
        BarSize->SetContent(OutBar);
        Stack->AddChildToVerticalBox(BarSize)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 5.0f));
    };

    UProgressBar* HealthRaw = nullptr;
    AddMeter(TEXT("HP"), HealthColor, HealthRaw);
    HealthBar = HealthRaw;
    UProgressBar* FoodRaw = nullptr;
    AddMeter(TEXT("FOOD"), FoodColor, FoodRaw);
    FoodBar = FoodRaw;
    UProgressBar* WaterRaw = nullptr;
    AddMeter(TEXT("WATER"), WaterColor, WaterRaw);
    WaterBar = WaterRaw;

    UBorder* SpeedBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Speedometer"));
    SpeedBox->SetBrushColor(FLinearColor(0.025f, 0.035f, 0.04f, 0.88f));
    SpeedBox->SetPadding(FMargin(9.0f, 4.0f));
    UVerticalBoxSlot* SpeedSlot = Stack->AddChildToVerticalBox(SpeedBox);
    SpeedSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));

    SpeedText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SpeedValue"));
    SpeedText->SetText(FText::FromString(TEXT("000 km/h")));
    SpeedText->SetJustification(ETextJustify::Center);
    SpeedText->SetColorAndOpacity(FSlateColor(LabelColor));
    SpeedText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 25));
    SpeedBox->SetContent(SpeedText);
    SpeedPanel = SpeedBox;

    auto AddLine = [this, Stack](const TCHAR* Name, int32 Size)
    {
        auto* Line = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(Name));
        Line->SetColorAndOpacity(FSlateColor(LabelColor));
        Line->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
        Stack->AddChildToVerticalBox(Line)->SetPadding(FMargin(0, 6, 0, 0));
        return Line;
    };
    FuelText = AddLine(TEXT("Fuel"), 12);
    CargoText = AddLine(TEXT("Cargo"), 10);
    RouteText = AddLine(TEXT("Route"), 11);
    RouteText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f,.72f,.32f)));
}

void USurvivalHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();
    Refresh();
    GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &USurvivalHUDWidget::Refresh, .1f, true);
}

void USurvivalHUDWidget::NativeDestruct()
{
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RefreshTimer);
    Super::NativeDestruct();
}

void USurvivalHUDWidget::Refresh()
{
    const auto* Walker = Cast<ATLWExplorer>(GetOwningPlayerPawn());
    const auto* V = Walker ? Walker->GetVehicle() : Cast<ALongWayVehiclePawn>(GetOwningPlayerPawn());
    if (!V || !RouteText) return;
    auto Status = [](UTextBlock* Label, const TCHAR* Name, float Value)
    {
        const TCHAR* Warning = Value <= 0 ? TEXT("   HEALTH LOSS") : Value <= .2f ? TEXT("   LOW") : TEXT("");
        Label->SetText(FText::FromString(FString::Printf(TEXT("%s   %.1f%%%s"), Name, Value*100.f, Warning)));
        Label->SetColorAndOpacity(FSlateColor(Value <= .2f ? FLinearColor(1.f,.32f,.15f) : LabelColor));
    };
    Status(FoodLabel, TEXT("FOOD"), V->GetFoodPercent());
    Status(WaterLabel, TEXT("WATER"), V->GetWaterPercent());
    HealthBar->SetPercent(V->GetHealthPercent());
    FoodBar->SetPercent(V->GetFoodPercent());
    WaterBar->SetPercent(V->GetWaterPercent());
    FString Action;
    if (Walker)
    {
        const auto* Item = V->ReachableSupply(Walker);
        if (Item)
        {
            const FString Kind = StaticEnum<ETLWWorldSupplyType>()->GetNameStringByValue(static_cast<int64>(Item->SupplyType));
            Action = TEXT("[F] Take ") + Kind;
        }
        else Action = V->CanEnter(Walker) ? TEXT("[G] Enter car") : TEXT("On foot");
    }
    else Action = FString::Printf(TEXT("%.0f km/h"), V->GetSpeedKmh());
    SpeedText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", Walker ? 18 : 25));
    SpeedText->SetText(FText::FromString(Action));
    FuelText->SetColorAndOpacity(FSlateColor(V->GetFuelPercent() < .2f ? HealthColor : LabelColor));
    FuelText->SetText(FText::FromString(FString::Printf(TEXT("FUEL  %.1f L       ENGINE  %s"), V->GetFuelLitres(),
        V->IsEngineRunning() ? TEXT("ON") : TEXT("OFF  [E]"))));
    using T = ETLWWorldSupplyType;
    const int32 A=V->SupplyCount(T::Food), B=V->SupplyCount(T::Water), C=V->SupplyCount(T::Medical), D=V->SupplyCount(T::Fuel);
    CargoText->SetText(FText::FromString(FString::Printf(TEXT("%s     CARGO  %d / %d\n1 Eat %d     2 Drink %d     3 Med %d     4 Fuel %d"),
        Walker ? (A+B+C+D >= V->GetCargoCapacity() ? TEXT("BAG FULL") : TEXT("[F] PICK UP")) :
            (V->GetSpeedKmh() <= 2.f ? TEXT("[G] EXIT") : TEXT("STOP TO EXIT")), A+B+C+D, V->GetCargoCapacity(), A,B,C,D)));
    const int32 Seed = TLWWorldSeed::Get(GetWorld());
    if (!Seed) return;
    const FVector P = GetOwningPlayerPawn()->GetActorLocation();
    const double Next = UTLWStopSubsystem::NextStopKm(P.X, GetWorld());
    const FString Stop = Next < 0 ? TEXT("Final stretch") : Next == 0 ? TEXT("Stop on right") : FString::Printf(TEXT("Stop in %.1f km"), Next);
    RouteText->SetText(FText::FromString(FString::Printf(TEXT("%.1f / 3000 km    %s\n%s    Seed %d"),
        UTLWRouteSubsystem::DistanceKm(P.X), *Stop, *TLWBiomes::NameAt(P.X,P.Y,P.Z-130,Seed), Seed)));
}
