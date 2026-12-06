#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class UPackage;
class FAssetLockCoordinator;

class FAzM_AssetAutoLockModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void OnPackageDirtyStateChanged(UPackage* Package);
	FDelegateHandle DirtyStateChangedHandle;
	TSharedPtr<FAssetLockCoordinator> Coordinator;
};