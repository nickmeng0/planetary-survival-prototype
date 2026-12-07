#include "HoverMovementComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "DrawDebugHelpers.h"
#include "Curves/CurveFloat.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Kismet/KismetMathLibrary.h"
#include "UObject/ConstructorHelpers.h"


UHoverMovementComponent::UHoverMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	// Load the default steer authority curve.
	static ConstructorHelpers::FObjectFinder<UCurveFloat> SteerAuthorityCurveFinder(
		TEXT("/Game/GameComponents/KinematicHover/C_SteerAuthority.C_SteerAuthority"));
	if (SteerAuthorityCurveFinder.Succeeded())
	{
		SteerAuthorityCurve = SteerAuthorityCurveFinder.Object;
	}
}

void UHoverMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Run a fixed timestep. Frame time is capped at 0.25s so a hitch
	// doesn't trigger a long burst of catch-up steps.
	Accumulator += FMath::Min(static_cast<double>(DeltaTime), 0.25);

	const double FixedDt = 1.0 / Tuning.FixedHz;

	while (Accumulator >= FixedDt)
	{
		FixedStep(FixedDt);
		Accumulator -= FixedDt;
	}
}

void UHoverMovementComponent::FixedStep(double FixedDt)
{
	StepProbe();
	StepOrient(FixedDt);
	StepHeight(FixedDt);
	StepHorizontal(FixedDt);
	StepMove(FixedDt);
	StepGround(FixedDt);
	StepBounce(FixedDt);
}

void UHoverMovementComponent::StepProbe()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	FVector NormalSum = FVector::ZeroVector;
	double HeightSum = 0.0;
	double HitCount = 0.0;

	const FTransform OwnerTransform = Owner->GetActorTransform();

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(HoverMovementProbe), /*bTraceComplex=*/false);
	QueryParams.AddIgnoredActor(Owner);

	for (const FVector& ProbeOffset : ProbeOffsets)
	{
		const FVector BodyUp = GetBodyUp();

		// Probes rotate with the chassis.
		const FVector StartWorld = OwnerTransform.TransformPosition(ProbeOffset);
		const FVector TraceEnd = StartWorld - BodyUp * Tuning.ProbeLength;

		FHitResult Hit;
		const bool bHit = GetWorld()->SweepSingleByChannel(
			Hit,
			StartWorld,
			TraceEnd,
			FQuat::Identity,
			ECC_Visibility,
			FCollisionShape::MakeSphere(Tuning.ProbeRadius),
			QueryParams);

		if (bDrawProbeDebug)
		{
			// The lifetime is short enough not to pile up at the fixed rate,
			// but long enough to outlive a render frame.
			constexpr float DebugLifetime = 0.1f;
			const FColor DebugColor = bHit ? FColor::Green : FColor::Red;
			DrawDebugLine(GetWorld(), StartWorld, TraceEnd, DebugColor, false, DebugLifetime);
			DrawDebugSphere(GetWorld(), StartWorld, Tuning.ProbeRadius, 12, DebugColor, false, DebugLifetime);
			DrawDebugSphere(GetWorld(), bHit ? Hit.Location : TraceEnd, Tuning.ProbeRadius, 12, DebugColor, false, DebugLifetime);
		}

		// Ignore hits angled too far from body up
		if (bHit && FVector::DotProduct(Hit.ImpactNormal, BodyUp) >= Tuning.MinProbeNormalAlignment)
		{
			NormalSum += Hit.ImpactNormal;
			HeightSum += FVector::DotProduct(StartWorld - Hit.ImpactPoint, BodyUp);
			HitCount += 1.0;
		}
	}

	bGrounded = HitCount > 0.0;
	if (bGrounded)
	{
		SurfaceNormal = NormalSum.GetSafeNormal(0.0001);
		MeasuredHeight = HeightSum / HitCount;
	}
}

void UHoverMovementComponent::StepOrient(double FixedDt)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Last step's orientation is read back from the actor's transform.
	const FVector TargetUp = GetTargetUp();

	// Look up steering authority at the current speed.
	double Authority = 1.0;
	if (IsValid(SteerAuthorityCurve))
	{
		const double SpeedFraction = FMath::Clamp(Velocity.Size() / Tuning.MaxSpeed, 0.0, 1.0);
		Authority = SteerAuthorityCurve->GetFloatValue(SpeedFraction);
	}

	const double YawDelta = Tuning.SteerRate * SteeringInput * FixedDt * Authority;

	const FVector PrevForward = Owner->GetActorForwardVector();
	const FVector OldUp = Owner->GetActorUpVector();

	// Smooth up toward TargetUp. This is the same formula as FMath::VInterpTo, without
	// snap-to-target early-out.
	const FVector UpDist = TargetUp - OldUp;
	const double UpAlpha = FMath::Clamp(FixedDt * Tuning.OrientInterpSpeed, 0.0, 1.0);
	const FVector InterpolatedUp = OldUp + UpDist * UpAlpha;
	const FVector SmoothedUp = InterpolatedUp.GetSafeNormal(0.0001);

	const FVector DesiredForward = UKismetMathLibrary::RotateAngleAxis(PrevForward, YawDelta, SmoothedUp);

	// CorneringAccel is yaw rate (rad/s) x forward speed, a lateral-acceleration proxy for cosmetic lean.
	CorneringAccel = FMath::DegreesToRadians(Tuning.SteerRate * Authority * SteeringInput)
		* FVector::DotProduct(PrevForward, Velocity);

	const FRotator NewRotation = UKismetMathLibrary::MakeRotFromZX(SmoothedUp, DesiredForward);

	Owner->SetActorRotation(NewRotation);
}

void UHoverMovementComponent::StepHeight(double FixedDt)
{
	double HeightError = 0.0;

	// This uses the grace period so a single missed probe doesn't cause
	// a free-fall kick that the spring then has to absorb.
	if (IsGraceGrounded())
	{
		HeightError = Tuning.RideHeight - MeasuredHeight;

		// The spring is asymmetric so the vehicle carries over bumps.
		if (HeightError < 0.0)
		{
			HeightError *= Tuning.DownforceScale;
		}

		const double SpringForce = HeightError * Tuning.HeightStiffness;
		const double DampingForce = VertVel * Tuning.HeightDamping;
		VertVel += (SpringForce - DampingForce) * FixedDt;
	}
	else
	{
		// When airborne, freefall.
		VertVel -= Tuning.GravityStrength * FixedDt;
	}
}

void UHoverMovementComponent::StepHorizontal(double FixedDt)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const FVector TargetUp = GetTargetUp();

	// Fuel runs before thrust so an empty tank cuts throttle this step.
	// A small deadzone keeps stick drift from using fuel.
	if (FMath::Abs(ThrottleInput) > 0.05)
	{
		FuelCurrent = FMath::Max(FuelCurrent - static_cast<float>(FuelBurnRate * FMath::Abs(ThrottleInput) * FixedDt), 0.0f);
		OnFuelChanged.Broadcast(FuelCurrent, FuelMax);
	}
	if (FuelCurrent <= 0.0f)
	{
		ThrottleInput = 0.0;
	}

	// Apply thrust.
	Velocity += Owner->GetActorForwardVector() * ThrottleInput * Tuning.Thrust * FixedDt;

	// Apply drag.
	Velocity -= Velocity * Tuning.LinearDrag * FixedDt;

	// Grip removes any velocity along TargetUp.
	Velocity = UKismetMathLibrary::ProjectVectorOnToPlane(Velocity, TargetUp);

	// Traction turns velocity toward the new heading, keeping speed.
	// A TractionFraction of 1 fully aligns it, and 0 allows free sideways slide.
	// This uses raw bGrounded (no grace period) so jumps keep their trajectory.
	if (bGrounded && Tuning.TractionFraction > 0.0)
	{
		const double Speed = Velocity.Size();
		const FVector HeadingAligned = Owner->GetActorForwardVector() * Speed;
		Velocity = FMath::Lerp(Velocity, HeadingAligned, FMath::Clamp(Tuning.TractionFraction, 0.0, 1.0));
	}

	// Clamp speed.
	Velocity = Velocity.GetClampedToSize(0.0, Tuning.MaxSpeed);
}

void UHoverMovementComponent::StepMove(double FixedDt)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const FVector TargetUp = GetTargetUp();

	const FVector FullDelta = (Velocity + TargetUp * VertVel) * FixedDt;

	FHitResult SweepHit;
	Owner->AddActorWorldOffset(FullDelta, /*bSweep=*/true, &SweepHit);

	if (SweepHit.bBlockingHit)
	{
		// Slide the rest of the move along the hit surface.
		const double RemainingFraction = 1.0 - SweepHit.Time;
		const FVector RemainingDelta = FullDelta * RemainingFraction;
		const FVector SlideDelta = UKismetMathLibrary::ProjectVectorOnToPlane(RemainingDelta, SweepHit.Normal);

		FHitResult SlideHit;
		Owner->AddActorWorldOffset(SlideDelta, /*bSweep=*/true, &SlideHit);
	}
}

void UHoverMovementComponent::StepGround(double FixedDt)
{
	// Apply the settle impulse after the grace period.
	if (bGrounded)
	{
		if (!bWasGroundedLastStep && AirborneTime >= Tuning.AirborneGraceTime)
		{
			VertVel += Tuning.SettleImpulse;
		}
		AirborneTime = 0.0;
	}
	else
	{
		AirborneTime += FixedDt;
	}

	bWasGroundedLastStep = bGrounded;
}

void UHoverMovementComponent::StepBounce(double FixedDt)
{
	// The phase wraps to 0..2pi.
	BouncePhase = FMath::Fmod(BouncePhase + 2.0 * PI * Tuning.BounceFrequency * FixedDt, 2.0 * PI);
}

double UHoverMovementComponent::EstimateMaxCorneringAccel(int32 NumSamples) const
{
	// Evaluate StepOrient's CorneringAccel formula at full steering lock,
	// sampled across the speed range.
	NumSamples = FMath::Max(NumSamples, 1);

	double MaxAbsAccel = 0.0;
	for (int32 i = 0; i <= NumSamples; ++i)
	{
		const double SpeedFraction = static_cast<double>(i) / static_cast<double>(NumSamples);
		const double Speed = SpeedFraction * Tuning.MaxSpeed;

		double Authority = 1.0;
		if (IsValid(SteerAuthorityCurve))
		{
			Authority = SteerAuthorityCurve->GetFloatValue(SpeedFraction);
		}

		const double CandidateAccel = FMath::Abs(FMath::DegreesToRadians(Tuning.SteerRate * Authority) * Speed);
		MaxAbsAccel = FMath::Max(MaxAbsAccel, CandidateAccel);
	}

	return MaxAbsAccel;
}

void UHoverMovementComponent::ApplySettleImpulse()
{
	VertVel += Tuning.MountSettleImpulse;
}

float UHoverMovementComponent::AddFuel(float Amount)
{
	const float OldFuelCurrent = FuelCurrent;
	FuelCurrent = FMath::Clamp(FuelCurrent + Amount, 0.0f, FuelMax);
	const float Accepted = FuelCurrent - OldFuelCurrent;
	OnFuelChanged.Broadcast(FuelCurrent, FuelMax);
	return Accepted;
}

FVector UHoverMovementComponent::GetBodyUp() const
{
	if (const AActor* Owner = GetOwner())
	{
		return Owner->GetActorUpVector();
	}
	return FVector::ZeroVector;
}

FVector UHoverMovementComponent::GetPlanetUp() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}

	FVector PlanetCenter = FVector::ZeroVector;
	if (PlanetMPC)
	{
		if (const UWorld* World = GetWorld())
		{
			if (UMaterialParameterCollectionInstance* MPCI = World->GetParameterCollectionInstance(PlanetMPC))
			{
				FLinearColor ParamValue;
				if (MPCI->GetVectorParameterValue(PlanetCenterParamName, ParamValue))
				{
					PlanetCenter = FVector(ParamValue);
				}
			}
		}
	}

	const FVector ToPlanetUp = Owner->GetActorLocation() - PlanetCenter;
	return ToPlanetUp.IsNearlyZero() ? FVector::ZeroVector : ToPlanetUp.GetSafeNormal();
}
