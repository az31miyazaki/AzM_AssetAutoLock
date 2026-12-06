#include "AzM_AssetAutoLock.h"
#include "AssetLockCoordinator.h"
#include "UObject/Package.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/IConsoleManager.h"

void FAzM_AssetAutoLockModule::StartupModule()
{
	Coordinator = MakeShared<FAssetLockCoordinator>();
	
	Coordinator->TestConnection();
	Coordinator->RequestMyLocks();

	DirtyStateChangedHandle = UPackage::PackageDirtyStateChangedEvent.AddRaw(this, &FAzM_AssetAutoLockModule::OnPackageDirtyStateChanged);

	IConsoleManager::Get().RegisterConsoleCommand(
		TEXT("AzM.ReleaseLock"),
		TEXT("Release a lock."),
		FConsoleCommandWithArgsDelegate::CreateLambda([this](const TArray<FString>& Args)
		{
			if (Args.Num() > 0 && Coordinator.IsValid()) Coordinator->ReleaseLockRequest(Args[0]);
		})
	);
	
	UE_LOG(LogTemp, Warning, TEXT("[AzM] [AssetAutoLock] 插件已加载。"));
}

void FAzM_AssetAutoLockModule::ShutdownModule()
{
	if (DirtyStateChangedHandle.IsValid())
	{
		UPackage::PackageDirtyStateChangedEvent.Remove(DirtyStateChangedHandle);
	}

	if (Coordinator.IsValid())
	{
		Coordinator.Reset();
	}

	IConsoleManager::Get().UnregisterConsoleObject(TEXT("AzM.ReleaseLock"));
}

void FAzM_AssetAutoLockModule::OnPackageDirtyStateChanged(UPackage* Package)
{
	if (!Package || !Package->IsDirty()) return; 
	if (Package->HasAnyPackageFlags(PKG_PlayInEditor | PKG_ContainsScript)) return;
	if (Package == GetTransientPackage()) return;

	FString PackageName = Package->GetName();
	if (!PackageName.StartsWith(TEXT("/Game/"))) return;


	FString RelativeToGame = PackageName.RightChop(6); 
	FString Extension = Package->ContainsMap() ? TEXT(".umap") : TEXT(".uasset");
	FString ContentPath = TEXT("Content/") + RelativeToGame + Extension; 
	
	FString ProjectDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	ProjectDir.RemoveFromEnd(TEXT("/")); 
	
	FString FinalPath = ContentPath;
	
	if (!FPaths::DirectoryExists(FPaths::Combine(ProjectDir, TEXT(".git"))))
	{
		FinalPath = FString(FApp::GetProjectName()) + TEXT("/") + ContentPath;
	}
	
	if (Coordinator.IsValid())
	{
		Coordinator->EnqueueLockRequest(FinalPath);
	}
}

IMPLEMENT_MODULE(FAzM_AssetAutoLockModule, AzM_AssetAutoLock)