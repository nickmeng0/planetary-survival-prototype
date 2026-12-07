#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PawnMovementComponent.h"
#include "HoverMovementComponent.generated.h"

class UCurveFloat;
class UMaterialParameterCollection;

// Broadcasts whenever fuel is consumed.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFuelChanged, float, Current, float, Capacity);

/**
 * Holds the vehicle's physics constants.
 */
USTRUCT(BlueprintType)
struct FHoverTuning
{
	GENERATED_BODY()

	// The simulation steps at this fixed rate, in Hz.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double FixedHz = 60.0;

	// Each probe sweeps this far along -BodyUp from its origin.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double ProbeLength = 100.0;

	// Probe sweeps use a sphere of this radius.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double ProbeRadius = 15.0;

	// A probe hit only counts toward SurfaceNormal/MeasuredHeight if
	// Dot(ProbeHitNormal, BodyUp) is at least this value.
	// 0.5 means reject hits whose normal is more
	// than 60 deg from the vehicle's current up.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double MinProbeNormalAlignment = 0.5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double RideHeight = 90.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double HeightStiffness = 50.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double HeightDamping = 20.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double GravityStrength = 700.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double Thrust = 1000.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double MaxSpeed = 2000.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double LinearDrag = 0.16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double SteerRate = 90.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double OrientInterpSpeed = 2.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double TractionFraction = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double DownforceScale = 0.5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double SettleImpulse = -120.0;

	// How long (seconds) a loss of probe contact is treated as still-grounded
	// for orientation purposes before TargetUp falls back to GetPlanetUp().
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double AirborneGraceTime = 0.15;

	// ApplySettleImpulse() adds this downward nudge to VertVel. It is
	// BP-callable and meant to be called once on mount.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double MountSettleImpulse = -5.0;

	// These are cosmetic only, they don't affect movement, collision, or probes.

	// The bounce peaks at this offset, in uu.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double BounceAmplitude = 2.0;

	// The bounce oscillates at this rate, in Hz.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	double BounceFrequency = 0.6;
};

/**
 * Moves a kinematic hover vehicle without UE physics.
 *
 * TickComponent runs FixedStep() at a fixed rate of Tuning.FixedHz.
 * Each step runs Probe, Orient, Height, Horizontal, Move, Ground, and Bounce, in that order.
 */
UCLASS(ClassGroup = (Movement), meta = (BlueprintSpawnableComponent))
class UHoverMovementComponent : public UPawnMovementComponent
{
	GENERATED_BODY()

public:
	UHoverMovementComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	FHoverTuning Tuning;

	// Holds the local-space probe origins, one per chassis corner.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Tuning")
	TArray<FVector> ProbeOffsets = {
		FVector(100.0, 20.0, 90.0),
		FVector(100.0, -20.0, 90.0),
		FVector(-100.0, 20.0, 90.0),
		FVector(-100.0, -20.0, 90.0),
	};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Debug")
	bool bDrawProbeDebug = true;

	// ---- Steering ----

	// Maps normalized speed to a steering authority multiplier
	// Authority is 1.0 if unset.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hover|Tuning")
	TObjectPtr<UCurveFloat> SteerAuthorityCurve;

	// Ranges from -1 to 1 and is set externally
	UPROPERTY(BlueprintReadWrite, Category = "Hover|Input")
	double SteeringInput = 0.0;

	// Ranges from -1 to 1 and is set externally
	UPROPERTY(BlueprintReadWrite, Category = "Hover|Input")
	double ThrottleInput = 0.0;

	UFUNCTION(BlueprintPure, Category = "Hover|Input")
	double GetThrottleInput() const { return ThrottleInput; }

	UFUNCTION(BlueprintCallable, Category = "Hover|Input")
	void SetThrottleInput(double NewThrottleInput) { ThrottleInput = NewThrottleInput; }

	UFUNCTION(BlueprintPure, Category = "Hover|Input")
	double GetSteeringInput() const { return SteeringInput; }

	UFUNCTION(BlueprintCallable, Category = "Hover|Input")
	void SetSteeringInput(double NewSteeringInput) { SteeringInput = NewSteeringInput; }

	// Returns lateral-acceleration for a cosmetic lean/roll.
	UFUNCTION(BlueprintPure, Category = "Hover|Debug")
	double GetCorneringAccel() const { return CorneringAccel; }

	// Returns the peak CorneringAccel at full steering lock, found by sampling
	// SteerAuthorityCurve across the speed range
	// to be used as the reference max when normalizing a cosmetic roll.
	// It can be run from the Details panel without PIE.
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Hover|Debug")
	double EstimateMaxCorneringAccel(int32 NumSamples = 64) const;

	// Returns a cosmetic bob offset to apply to a visual mesh.
	UFUNCTION(BlueprintPure, Category = "Hover|Debug")
	double GetVisualBounceOffset() const { return Tuning.BounceAmplitude * FMath::Sin(BouncePhase); }

	// Adds Tuning.MountSettleImpulse to VertVel
	// to be called once when a rider mounts.
	UFUNCTION(BlueprintCallable, Category = "Hover")
	void ApplySettleImpulse();

	// Holds the planet center, which GetPlanetUp() reads.
	UPROPERTY(EditDefaultsOnly, Category = "Hover|Planet")
	TObjectPtr<UMaterialParameterCollection> PlanetMPC;

	// Names the vector parameter on PlanetMPC that holds the planet's world-space center.
	UPROPERTY(EditDefaultsOnly, Category = "Hover|Planet")
	FName PlanetCenterParamName = "PlanetCenter";

	// ---- Fuel ----

	// Fuel drains at this rate per second at full throttle.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Fuel")
	float FuelBurnRate = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Fuel")
	float FuelMax = 20.0f;

	// StepHorizontal drains this, and AddFuel() refills it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hover|Fuel")
	float FuelCurrent = 6.0f;

	// Adds Amount to FuelCurrent, between 0 and FuelMax.
	// Returns the amount actually added, which can be less than Amount.
	// A negative Amount drains fuel.
	UFUNCTION(BlueprintCallable, Category = "Hover|Fuel")
	float AddFuel(float Amount);

	// Fires whenever fuel is consumed or added.
	UPROPERTY(BlueprintAssignable, Category = "Hover|Fuel")
	FOnFuelChanged OnFuelChanged;

	// ---- Probe outputs ----

	// Is true if at least one probe hit this step.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hover|Debug")
	bool bGrounded = false;

	// Holds the normalized average of probe hit normals.
	// It keeps its last value while airborne and is zero until the first grounded step.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hover|Debug")
	FVector SurfaceNormal = FVector::ZeroVector;

	// Holds the average probe height above the surface.
	// It keeps its last value while airborne.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hover|Debug")
	double MeasuredHeight = 0.0;

protected:
	// Holds leftover real time not yet simulated by FixedStep().
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hover|Debug")
	double Accumulator = 0.0;

	// Horizontal velocity uses the inherited UMovementComponent::Velocity.

	// Equals yaw rate x forward speed and is computed in StepOrient.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hover|Debug")
	double CorneringAccel = 0.0;

	// Holds the speed along body up. StepHeight integrates it and StepMove applies it.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hover|Debug")
	double VertVel = 0.0;

	// Holds the time since ground contact was lost, for IsGraceGrounded().
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hover|Debug")
	double AirborneTime = 0.0;

	// Holds the previous step's bGrounded, for landing detection in StepGround.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hover|Debug")
	bool bWasGroundedLastStep = false;

	// Holds the phase for GetVisualBounceOffset(), advanced by StepBounce.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hover|Debug")
	double BouncePhase = 0.0;

private:
	// Runs one fixed-timestep simulation step.
	void FixedStep(double FixedDt);

	// Sweeps probes along -BodyUp and averages the hits into
	// SurfaceNormal, MeasuredHeight, and bGrounded.
	void StepProbe();

	// Smooths body up toward the target up, applies steering yaw,
	// and sets the actor rotation. Also computes CorneringAccel.
	void StepOrient(double FixedDt);

	// Integrates VertVel with a spring-damper toward Tuning.RideHeight.
	// Free-falls under Tuning.GravityStrength when airborne.
	void StepHeight(double FixedDt);

	// Updates Velocity with fuel, thrust, drag, grip, traction, and a speed clamp.
	void StepHorizontal(double FixedDt);

	// Moves the actor by Velocity and VertVel with a sweep,
	// sliding along whatever it hits.
	void StepMove(double FixedDt);

	// Tracks AirborneTime and applies Tuning.SettleImpulse on landing.
	void StepGround(double FixedDt);

	// Advances BouncePhase.
	void StepBounce(double FixedDt);

	// Returns the owning actor's up vector.
	FVector GetBodyUp() const;

	// Returns the direction from the planet center to the actor.
	FVector GetPlanetUp() const;

	// Returns true if grounded, or airborne for less than Tuning.AirborneGraceTime.
	bool IsGraceGrounded() const
	{
		return bGrounded || (AirborneTime < Tuning.AirborneGraceTime);
	}

	// Returns SurfaceNormal while grace-grounded, otherwise planet up.
	FVector GetTargetUp() const
	{
		return IsGraceGrounded() ? SurfaceNormal : GetPlanetUp();
	}
};
