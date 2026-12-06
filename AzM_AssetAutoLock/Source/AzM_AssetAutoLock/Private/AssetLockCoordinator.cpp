#include "AssetLockCoordinator.h"
#include "AssetLockSettings.h"

FAssetLockCoordinator* FAssetLockCoordinator::Instance = nullptr;

FAssetLockCoordinator* FAssetLockCoordinator::GetInstance()
{
	return Instance;
}

FAssetLockCoordinator::FAssetLockCoordinator()
{
	Instance = this;
	Backend = MakeShared<FAssetLockBackend>();
}

FAssetLockCoordinator::~FAssetLockCoordinator()
{
	if (Instance == this) Instance = nullptr;
}

void FAssetLockCoordinator::TestConnection()
{
	const UAssetLockSettings* Settings = UAssetLockSettings::Get();
	if (!Settings || Settings->ApiUrl.Contains(TEXT("yourprojectid")) || Settings->AuthToken.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[AzM] [Coordinator] 连接测试跳过：配置未完成"));
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[AzM] [Coordinator] 正在测试工蜂连接..."));
	
	Backend->ListMyLocks(FOnLockRequestComplete::CreateLambda([](const FAssetLockResult& Result, int32 Gen)
	{
		if (Result.Status == EAssetLockStatus::OwnedByMe)
		{
			UE_LOG(LogTemp, Warning, TEXT("[AzM] [Coordinator]  连接成功！Token 认证通过。"));
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("[AzM] [Coordinator]  连接失败！请检查配置。"));
		}
	}));
}

void FAssetLockCoordinator::EnqueueLockRequest(const FString& RepoRelativePath)
{
	FPathLockState& State = LockStates.FindOrAdd(RepoRelativePath);

	if (State.Status == EAssetLockStatus::Pending || State.Status == EAssetLockStatus::OwnedByMe)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[AzM] [Coordinator] 忽略请求: %s (当前状态: 已锁定或申请中)"), *RepoRelativePath);
		return;
	}

	State.Status = EAssetLockStatus::Pending;
	State.Generation = ++GlobalGeneration;

	UE_LOG(LogTemp, Log, TEXT("[AzM] [Coordinator] 尝试加锁: %s | 当前状态: Pending"), *RepoRelativePath);
	
	if (Backend.IsValid())
	{
		Backend->AcquireLock(RepoRelativePath, State.Generation, 
			FOnLockRequestComplete::CreateLambda([this, RepoRelativePath](const FAssetLockResult& Result, int32 Gen)
			{
				this->OnLockAcquireComplete(Result, Gen, RepoRelativePath);
			})
		);
	}
}

void FAssetLockCoordinator::OnLockAcquireComplete(const FAssetLockResult& Result, int32 Generation, const FString& RepoRelativePath)
{
	FPathLockState& State = LockStates.FindOrAdd(RepoRelativePath);
	if (Generation != State.Generation) return;

	State.Status = Result.Status;
	State.LockId = Result.LockId;
	State.HolderName = Result.HolderName; //  保存持有者名字
	State.LastError = Result.ErrorMessage;

	if (State.Status == EAssetLockStatus::OwnedByMe)
	{
		UE_LOG(LogTemp, Warning, TEXT("[AzM] [Coordinator]  加锁成功 (Success): %s | 当前状态: OwnedByMe"), *RepoRelativePath);
	}
	else if (State.Status == EAssetLockStatus::OwnedByOther)
	{
		//打印出是谁锁的
		FString HolderInfo = State.HolderName.IsEmpty() ? TEXT("未知用户") : State.HolderName;
		UE_LOG(LogTemp, Warning, TEXT("[AzM] [Coordinator]  冲突 (Conflict): %s | 当前状态: OwnedByOther | 持有者: %s"), *RepoRelativePath, *HolderInfo);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[AzM] [Coordinator]  加锁失败 (Failed): %s | 当前状态: Failed | 原因: %s"), *RepoRelativePath, *State.LastError);
	}
}

void FAssetLockCoordinator::ReleaseLockRequest(const FString& RepoRelativePath)
{
	FPathLockState* State = LockStates.Find(RepoRelativePath);
	if (!State || State->LockId.IsEmpty()) return;

	if (Backend.IsValid())
	{
		Backend->ReleaseLock(State->LockId, 
			FOnLockRequestComplete::CreateLambda([this, RepoRelativePath](const FAssetLockResult& Result, int32 Gen)
			{
				if (Result.Status == EAssetLockStatus::Unknown)
				{
					FPathLockState* S = LockStates.Find(RepoRelativePath);
					if (S)
					{
						S->Status = EAssetLockStatus::Unknown;
						S->LockId.Empty();
					}
					UE_LOG(LogTemp, Warning, TEXT("[AzM] [Coordinator] 解锁成功: %s | 当前状态: Unknown"), *RepoRelativePath);
				}
			})
		);
	}
}

void FAssetLockCoordinator::RequestMyLocks()
{
	if (Backend.IsValid())
	{
		Backend->ListMyLocks(
			FOnLockRequestComplete::CreateLambda([this](const FAssetLockResult& Result, int32 Gen)
			{
				if (Result.Status == EAssetLockStatus::OwnedByMe)
				{
					for (const auto& Pair : Result.LocksMap)
					{
						FPathLockState& State = LockStates.FindOrAdd(Pair.Key);
						State.Status = EAssetLockStatus::OwnedByMe;
						State.LockId = Pair.Value;
						UE_LOG(LogTemp, Warning, TEXT("[AzM] [Coordinator] 恢复锁状态: %s | 当前状态: OwnedByMe"), *Pair.Key);
					}
				}
			})
		);
	}
}

FPathLockState FAssetLockCoordinator::GetState(const FString& RepoRelativePath) const
{
	if (const FPathLockState* State = LockStates.Find(RepoRelativePath)) return *State;
	return FPathLockState();
}