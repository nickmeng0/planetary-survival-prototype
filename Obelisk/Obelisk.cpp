#include "Obelisk.h"
#include "ObeliskSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "Kismet/KismetMathLibrary.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY(LogObelisk);

AObelisk::AObelisk()
{
	PrimaryActorTick.bCanEverTick = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	// If shadow is needed later, remember to quantize.
	Mesh->bCastDynamicShadow = false;

	// Load the default MPC_Planet asset.
	static ConstructorHelpers::FObjectFinder<UMaterialParameterCollection> PlanetMPCFinder(
		TEXT("/Game/GameComponents/LandscapeMaterial/MPC_Planet.MPC_Planet"));
	if (PlanetMPCFinder.Succeeded())
	{
		PlanetMPC = PlanetMPCFinder.Object;
	}
}

void AObelisk::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	BuildOrbitBasis();
}

#if WITH_EDITOR
void AObelisk::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	BuildOrbitBasis();
}
#endif

void AObelisk::BeginPlay()
{
	Super::BeginPlay();

	BuildOrbitBasis();

	if (UWorld* World = GetWorld())
	{
		Subsystem = World->GetSubsystem<UObeliskSubsystem>();
	}

	if (UObeliskSubsystem* SubsystemPtr = Subsystem.Get())
	{
		SubsystemPtr->RegisterObelisk(this);
		CurrentMode = SubsystemPtr->GetMode();
	}
	else
	{
		CurrentMode = EObeliskMode::Default;
	}

	bIsReversing = false;
	BlendElapsed = 0.0;
	ReversalBlendProgress = 1.0;
}

void AObelisk::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UObeliskSubsystem* SubsystemPtr = Subsystem.Get())
	{
		SubsystemPtr->UnregisterObelisk(this);
	}

	Super::EndPlay(EndPlayReason);
}

void AObelisk::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Orbit before updating text, so text uses this frame's obelisk position.
	IntegrateOrbit(DeltaTime);
	UpdateMaterialParameters();
	DrawOrbitDebug();

	if (UObeliskSubsystem* SubsystemPtr = Subsystem.Get())
	{
		SubsystemPtr->UpdateTextComponents();
	}
}

void AObelisk::NotifyModeChanged(EObeliskMode NewMode)
{
	CurrentMode = NewMode;
	PreviousAngularVelocity = CurrentAngularVelocity;

	// TargetAngularVelocity isn't set here since IntegrateOrbit recomputes it every tick.
	// A mode change mid-blend starts from the current angular velocity.
	BlendElapsed = 0.0;
	bIsReversing = true;
}

void AObelisk::BuildOrbitBasis()
{
	PlanetCenter = ReadPlanetCenterFromMPC();

	const FVector ToActor = GetActorLocation() - PlanetCenter;
	const double Radius = ToActor.Size();

	if (Radius < UE_DOUBLE_KINDA_SMALL_NUMBER)
	{
		UE_LOG(LogObelisk, Error, TEXT("AObelisk '%s' is placed at (or extremely close to) PlanetCenter -- cannot build an orbit basis. Move it away from the planet's centre."), *GetName());
		ensureMsgf(false, TEXT("AObelisk '%s' placed at PlanetCenter"), *GetName());
		return;
	}

	const FVector Axis = OrbitAxis.GetSafeNormal();
	if (Axis.IsNearlyZero())
	{
		UE_LOG(LogObelisk, Error, TEXT("AObelisk '%s' has no OrbitAxis authored (zero vector) -- cannot build an orbit basis. Author an OrbitAxis in the details panel."), *GetName());
		ensureMsgf(false, TEXT("AObelisk '%s' has no OrbitAxis"), *GetName());
		return;
	}

	// The basis comes only from Axis.
	FVector BasisX;
	FVector BasisTangent;
	Axis.FindBestAxisVectors(BasisX, BasisTangent);

	OrbitNormal = Axis;
	OrbitBasisX = BasisX;
	OrbitBasisTangent = BasisTangent;
	OrbitRadius = Radius;
	Phase = FMath::DegreesToRadians(InitialPhaseDegrees);

	// Move the actor to its start point and log how far it moved.
	const double CosPhase = FMath::Cos(Phase);
	const double SinPhase = FMath::Sin(Phase);
	const FVector SnappedLocation = PlanetCenter + (BasisX * CosPhase + BasisTangent * SinPhase) * Radius;
	const double MovedDistance = FVector::Dist(GetActorLocation(), SnappedLocation);
	if (MovedDistance > UE_DOUBLE_KINDA_SMALL_NUMBER)
	{
		UE_LOG(LogObelisk, Log, TEXT("AObelisk '%s': snapped %.1f uu onto the orbit ring at its authored start angle."), *GetName(), MovedDistance);
	}

	SetActorLocation(SnappedLocation);
}

void AObelisk::IntegrateOrbit(double DeltaTime)
{
	// Recomputed every tick so changes to OrbitPeriodSeconds apply immediately.
	TargetAngularVelocity = ComputeSignedAngularVelocity(CurrentMode);

	if (bIsReversing)
	{
		BlendElapsed += DeltaTime;
		const double LinearAlpha = FMath::Clamp(BlendElapsed / FMath::Max(ReversalBlendDuration, UE_DOUBLE_KINDA_SMALL_NUMBER), 0.0, 1.0);

		// Blend eased.
		CurrentAngularVelocity = FMath::InterpEaseInOut(PreviousAngularVelocity, TargetAngularVelocity, static_cast<float>(LinearAlpha), 2.0f);
		ReversalBlendProgress = LinearAlpha;

		if (LinearAlpha >= 1.0)
		{
			CurrentAngularVelocity = TargetAngularVelocity;
			bIsReversing = false;
		}
	}
	else
	{
		CurrentAngularVelocity = TargetAngularVelocity;
		ReversalBlendProgress = 1.0;
	}

	Phase = FMath::Fmod(Phase + CurrentAngularVelocity * DeltaTime, 2.0 * UE_DOUBLE_PI);

	const double CosPhase = FMath::Cos(Phase);
	const double SinPhase = FMath::Sin(Phase);

	// Position is rebuilt from Phase and the basis every frame so that radius can't drift.
	const FVector RadialUnit = OrbitBasisX * CosPhase + OrbitBasisTangent * SinPhase;
	// This is d/dPhase of RadialUnit, which always points toward increasing Phase.
	const FVector UnsignedTangent = OrbitBasisTangent * CosPhase - OrbitBasisX * SinPhase;

	SetActorLocation(PlanetCenter + RadialUnit * OrbitRadius);

	// Forward is the unsigned tangent, so it doesn't flip 180 degrees when the direction reverses.
	SetActorRotation(UKismetMathLibrary::MakeRotFromZX(RadialUnit, UnsignedTangent));
}

void AObelisk::UpdateMaterialParameters() const
{
	if (!PlanetMPC)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UMaterialParameterCollectionInstance* MPCI = World->GetParameterCollectionInstance(PlanetMPC);
	if (!MPCI)
	{
		return;
	}

	MPCI->SetVectorParameterValue(ObeliskPositionParamName, GetActorLocation());
	MPCI->SetScalarParameterValue(ObeliskModeParamName, static_cast<float>(static_cast<uint8>(CurrentMode)));
	MPCI->SetScalarParameterValue(ObeliskReversalBlendParamName, static_cast<float>(ReversalBlendProgress));
}

void AObelisk::DrawOrbitDebug() const
{
	if (!bDrawOrbitDebug || OrbitRadius <= 0.0)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	constexpr int32 Segments = 64;

	if (World->IsGameWorld())
	{
		DrawDebugCircle(World, PlanetCenter, OrbitRadius, Segments, FColor::Cyan, false, 0.1f, 0, OrbitDebugThickness, OrbitBasisX, OrbitBasisTangent, false);
	}
	else
	{
		FlushPersistentDebugLines(World);
		DrawDebugCircle(World, PlanetCenter, OrbitRadius, Segments, FColor::Cyan, true, -1.0f, 0, OrbitDebugThickness, OrbitBasisX, OrbitBasisTangent, false);
	}
}

FVector AObelisk::ReadPlanetCenterFromMPC() const
{
	if (!PlanetMPC)
	{
		return FVector::ZeroVector;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return FVector::ZeroVector;
	}

	UMaterialParameterCollectionInstance* MPCI = World->GetParameterCollectionInstance(PlanetMPC);
	if (!MPCI)
	{
		return FVector::ZeroVector;
	}

	FLinearColor ParamValue;
	if (MPCI->GetVectorParameterValue(PlanetCenterParamName, ParamValue))
	{
		return FVector(ParamValue);
	}

	return FVector::ZeroVector;
}

double AObelisk::ComputeSignedAngularVelocity(EObeliskMode ForMode) const
{
	const double BaseAngularSpeed = 2.0 * UE_DOUBLE_PI / FMath::Max(OrbitPeriodSeconds, UE_DOUBLE_KINDA_SMALL_NUMBER);

	switch (ForMode)
	{
	case EObeliskMode::Default:
		return BaseAngularSpeed;
	case EObeliskMode::Translate:
		return -BaseAngularSpeed;
	default:
		UE_LOG(LogObelisk, Warning, TEXT("AObelisk::ComputeSignedAngularVelocity has no defined direction for mode %d -- add a case here when a new EObeliskMode value is introduced. Defaulting to the Default direction."), static_cast<int32>(ForMode));
		return BaseAngularSpeed;
	}
}
