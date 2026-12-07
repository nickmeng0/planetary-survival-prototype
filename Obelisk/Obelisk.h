#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObeliskMode.h"
#include "Obelisk.generated.h"

class UStaticMeshComponent;
class UMaterialParameterCollection;
class UObeliskSubsystem;

DECLARE_LOG_CATEGORY_EXTERN(LogObelisk, Log, All);

/**
 * Orbits the planet at a fixed radius.
 *
 * The orbit basis is built only in OnConstruction, BeginPlay, and PostEditChangeProperty.
 * Tick only advances Phase and rebuilds position from Phase and the basis.
 */
UCLASS()
class AObelisk : public AActor
{
	GENERATED_BODY()

public:
	AObelisk();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaTime) override;

#if WITH_EDITOR
	// Rebuilds the orbit basis on Details panel edit
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	// Returns true from a mode change until the reversal blend completes.
	// Read it through UObeliskSubsystem::IsReversing().
	bool IsReversing() const { return bIsReversing; }

	FVector GetPlanetCenter() const { return PlanetCenter; }

	// Starts or retargets the reversal blend rather than flipping direction instantly.
	void NotifyModeChanged(EObeliskMode NewMode);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	// ---- Tunables ----

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Obelisk")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// Holds the orbit plane's normal.
	UPROPERTY(EditAnywhere, Category = "Obelisk|Orbit")
	FVector OrbitAxis = FVector::ZeroVector;

	// Holds the time for one full orbit, in seconds.
	UPROPERTY(EditAnywhere, Category = "Obelisk|Orbit")
	double OrbitPeriodSeconds = 120.0;

	// Holds how long a mode change takes to ease to the new angular velocity, in seconds.
	UPROPERTY(EditAnywhere, Category = "Obelisk|Orbit")
	double ReversalBlendDuration = 1.0;

	// Sets where on the ring the obelisk starts, in degrees from OrbitBasisX.
	UPROPERTY(EditAnywhere, Category = "Obelisk|Orbit", meta = (UIMin = "0.0", UIMax = "360.0"))
	double InitialPhaseDegrees = 0.0;

	// Draws the orbit ring, persistently in the editor and every Tick in game.
	UPROPERTY(EditAnywhere, Category = "Obelisk|Debug")
	bool bDrawOrbitDebug = true;

	// Sets the debug ring's line thickness in pixels.
	UPROPERTY(EditAnywhere, Category = "Obelisk|Debug")
	float OrbitDebugThickness = 8.0f;

	// Holds MPC_Planet, read for the planet center and written every Tick
	// with the obelisk's position, mode, and reversal blend.
	UPROPERTY(EditDefaultsOnly, Category = "Obelisk|Planet")
	TObjectPtr<UMaterialParameterCollection> PlanetMPC;

	UPROPERTY(EditDefaultsOnly, Category = "Obelisk|Planet")
	FName PlanetCenterParamName = "PlanetCenter";

	// ---- MPC output parameter names ----
	// MPC_Planet needs these params.

	// Vector for the obelisk's world-space location.
	UPROPERTY(EditDefaultsOnly, Category = "Obelisk|Planet")
	FName ObeliskPositionParamName = "ObeliskPosition";

	// Scalar for the current EObeliskMode's numeric value.
	UPROPERTY(EditDefaultsOnly, Category = "Obelisk|Planet")
	FName ObeliskModeParamName = "ObeliskMode";

	// Scalar for reversal blend progress.
	UPROPERTY(EditDefaultsOnly, Category = "Obelisk|Planet")
	FName ObeliskReversalBlendParamName = "ObeliskReversalBlend";

	// ---- Computed state ----

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Obelisk|Debug")
	double OrbitRadius = 0.0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Obelisk|Debug")
	FVector OrbitBasisX = FVector::ZeroVector;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Obelisk|Debug")
	FVector OrbitBasisTangent = FVector::ZeroVector;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Obelisk|Debug")
	FVector OrbitNormal = FVector::ZeroVector;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Obelisk|Debug")
	double Phase = 0.0;

private:
	// Builds the orbit radius, basis, and planet center from the current placement and OrbitAxis,
	// then moves the actor to its start point.
	void BuildOrbitBasis();

	// Advances the reversal blend and Phase, then sets the actor's location and rotation from them.
	void IntegrateOrbit(double DeltaTime);

	// Writes ObeliskPosition/ObeliskMode/ObeliskReversalBlend to PlanetMPC.
	void UpdateMaterialParameters() const;

	// Draws the orbit ring.
	void DrawOrbitDebug() const;

	// Returns the planet center from PlanetMPC.
	FVector ReadPlanetCenterFromMPC() const;

	// Returns the signed angular velocity for a mode.
	double ComputeSignedAngularVelocity(EObeliskMode ForMode) const;

	TWeakObjectPtr<UObeliskSubsystem> Subsystem;

	FVector PlanetCenter = FVector::ZeroVector;

	EObeliskMode CurrentMode = EObeliskMode::Default;

	double CurrentAngularVelocity = 0.0;
	double TargetAngularVelocity = 0.0;
	double PreviousAngularVelocity = 0.0;


	bool bIsReversing = false;
	double BlendElapsed = 0.0;

	// Holds progress through the reversal blend, from 0 to 1, and stays at 1 when not reversing.
	double ReversalBlendProgress = 1.0;
};
