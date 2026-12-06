#include "AssetLockSettings.h"
#include "AssetLockCoordinator.h"

#if WITH_EDITOR
void UAssetLockSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (FAssetLockCoordinator* Coordinator = FAssetLockCoordinator::GetInstance())
	{
		Coordinator->TestConnection();
	}
}
#endif