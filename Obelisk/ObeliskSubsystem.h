#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObeliskMode.h"
#include "ObeliskSubsystem.generated.h"

class AObelisk;
class UObeliskTextComponent;

// Fires when the mode changes at the start of the reversal blend.
// IsReversing() is already true inside handlers, poll to wait out the blend.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnObeliskModeChanged, EObeliskMode, NewMode);

/**
 * Manages the obelisk system and is how everything else finds the obelisk.
 *
 * If no obelisk registered, GetMode() still works,
 * GetBlendTAtLocation returns 0.5, and IsReversing() returns false.
 */
UCLASS(BlueprintType)
class UObeliskSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ---- Mode ----

	UFUNCTION(BlueprintPure, Category = "Obelisk")
	EObeliskMode GetMode() const { return Mode; }

	// Sets the world's obelisk mode.
	UFUNCTION(BlueprintCallable, Category = "Obelisk")
	void SetMode(EObeliskMode NewMode);

	// Toggles between Default and Translate, for the obelisk switch.
	UFUNCTION(BlueprintCallable, Category = "Obelisk")
	void ToggleMode();

	// Fires from SetMode when the mode changes.
	UPROPERTY(BlueprintAssignable, Category = "Obelisk")
	FOnObeliskModeChanged OnObeliskModeChanged;

	// Returns true while the obelisk is reversing, or false if no obelisk registered.
	UFUNCTION(BlueprintPure, Category = "Obelisk")
	bool IsReversing() const;

	// ---- BlendT ----

	// Returns BlendT (elevation scaled from 0 to 1) at a world location, 
	// based on the obelisk's current position.
	// Returns 0.5 with no obelisk registered.
	// See UPlanetMathLibrary for more info about BlendT.
	UFUNCTION(BlueprintPure, Category = "Obelisk")
	float GetBlendTAtLocation(FVector WorldLocation) const;

	// ---- Registration ----
	// Duplicates, unknown entries, and stale entries are tolerated.

	// Supports one obelisk per world. A second registration logs an error and is ignored.
	void RegisterObelisk(AObelisk* InObelisk);
	void UnregisterObelisk(AObelisk* InObelisk);

	void RegisterTextComponent(UObeliskTextComponent* Component);
	void UnregisterTextComponent(UObeliskTextComponent* Component);

	// Only runs in Translate, or when a registered component has bDisplayBlendT set.
	void UpdateTextComponents();

protected:
	virtual void Deinitialize() override;

private:
	void EvaluateAllTextComponents();
	void EvaluateTextComponent(UObeliskTextComponent& Component);

	EObeliskMode Mode = EObeliskMode::Default;

	TWeakObjectPtr<AObelisk> Obelisk;

	TArray<TWeakObjectPtr<UObeliskTextComponent>> TextComponents;

	// Counts registered components with bDisplayBlendT set, for the UpdateTextComponents gate.
	int32 NumDisplayBlendTRegistrations = 0;
};
