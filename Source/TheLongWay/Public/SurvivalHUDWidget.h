#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SurvivalHUDWidget.generated.h"

class UProgressBar;
class UTextBlock;

/** Compact bottom-left survival display, with a speed readout while driving. */
UCLASS()
class THELONGWAY_API USurvivalHUDWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

private:
    void BuildLayout();
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> FoodLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> WaterLabel;
    void Refresh();
    FTimerHandle RefreshTimer;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> RouteText;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CargoText;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> FuelText;

    UPROPERTY(Transient)
    TObjectPtr<UProgressBar> HealthBar;

    UPROPERTY(Transient)
    TObjectPtr<UProgressBar> FoodBar;

    UPROPERTY(Transient)
    TObjectPtr<UProgressBar> WaterBar;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> SpeedText;

    UPROPERTY(Transient)
    TObjectPtr<UWidget> SpeedPanel;
};
