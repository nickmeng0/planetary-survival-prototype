#pragma once

#include "CoreMinimal.h"
#include "ObeliskTextComponent.h"
#include "Components/TextRenderComponent.h"
#include "ObeliskWorldTextComponent.generated.h"

class UFont;
class UMaterialInterface;
class UMaterialParameterCollection;

// Billboard faces the camera every Tick, FixedPlane keeps authored rotation.
UENUM(BlueprintType)
enum class EObeliskTextOrientation : uint8
{
	Billboard,
	FixedPlane
};

/**
 * World-space obelisk text. Owns a child UTextRenderComponent,
 * UObeliskTextComponent is the shared base.
 *
 * For Billboard, component's transform sets where the text draws, and its rotation is overwritten to face the camera.
 * For FixedPlane, the full transform is kept.
 */
UCLASS(ClassGroup = (Obelisk), meta = (BlueprintSpawnableComponent))
class UObeliskWorldTextComponent : public UObeliskTextComponent
{
	GENERATED_BODY()

public:
	UObeliskWorldTextComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, Category = "Obelisk Text")
	EObeliskTextOrientation Orientation = EObeliskTextOrientation::Billboard;

	UPROPERTY(EditAnywhere, Category = "Obelisk Text")
	TObjectPtr<UFont> Font;

	// Holds the text material, set by a Blueprint subclass.
	UPROPERTY(EditAnywhere, Category = "Obelisk Text")
	TObjectPtr<UMaterialInterface> TextMaterial;

	// Layout and appearance are forwarded to the internal text renderer.
	UPROPERTY(EditAnywhere, Category = "Obelisk Text")
	TEnumAsByte<EHorizTextAligment> HorizontalAlignment = EHTA_Center;

	UPROPERTY(EditAnywhere, Category = "Obelisk Text")
	TEnumAsByte<EVerticalTextAligment> VerticalAlignment = EVRTA_TextCenter;

	// Holds the world-space height of the font's largest glyph, in uu.
	UPROPERTY(EditAnywhere, Category = "Obelisk Text", meta = (ClampMin = "0.01"))
	float WorldSize = 26.0f;

	// Holds the vertex colour.
	// It only shows if TextMaterial multiplies by Vertex Color.
	UPROPERTY(EditAnywhere, Category = "Obelisk Text")
	FColor TextRenderColor = FColor::White;

	UPROPERTY(EditDefaultsOnly, Category = "Obelisk Text")
	TObjectPtr<UMaterialParameterCollection> PlanetMPC;

	UPROPERTY(EditDefaultsOnly, Category = "Obelisk Text")
	FName PlanetCenterParamName = "PlanetCenter";

protected:
	virtual void OnRegister() override;
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
	virtual void PushText(const FText& Text) override;

#if WITH_EDITOR
	// Reapplies the forwarded properties and tick state on any Details panel edit.
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	// Pushes the forwarded properties and the last text onto TextRender.
	void ApplyTextRenderSettings();

	// Sets CurrentText to DefaultText or a placeholder so the label is visible.
	void RefreshEditorPreviewText();

	// Faces the camera, using the planet up at this component's position as the roll reference.
	void TickBillboard();

	// Returns the direction from the planet center to this component's current position.
	FVector GetPlanetUp() const;

	// Holds the rendered text.
	UPROPERTY(Transient)
	TObjectPtr<UTextRenderComponent> TextRender;

	// Holds the last pushed text, so a new TextRender starts from it
	// instead of the placeholder.
	UPROPERTY(Transient)
	FText CurrentText;
};
