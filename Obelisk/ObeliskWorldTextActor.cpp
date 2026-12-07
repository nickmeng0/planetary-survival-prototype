#include "ObeliskWorldTextActor.h"
#include "ObeliskWorldTextComponent.h"

AObeliskWorldTextActor::AObeliskWorldTextActor()
{
	PrimaryActorTick.bCanEverTick = false;

	WorldText = CreateDefaultSubobject<UObeliskWorldTextComponent>(TEXT("WorldText"));
	RootComponent = WorldText;
}
