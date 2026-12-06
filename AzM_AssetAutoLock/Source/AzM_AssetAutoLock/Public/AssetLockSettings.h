#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AssetLockSettings.generated.h"

// 配置本地用户目录
UCLASS(Config = EditorPerProjectUserSettings, meta = (DisplayName = "AzM Asset Auto Lock"))
class UAssetLockSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	static const UAssetLockSettings* Get() { return GetDefault<UAssetLockSettings>(); }

	UPROPERTY(Config, EditAnywhere, Category = "Config", meta = (DisplayName = "Lock API URL", ToolTip = "替换 yourprojectid 为真实数字 ID"))
	FString ApiUrl = TEXT("https://git.code.tencent.com/api/v3/projects/yourprojectid/repository/filelocks");

	UPROPERTY(Config, EditAnywhere, Category = "Config", meta = (DisplayName = "Branch Name", ToolTip = "替换 branchName 为真实分支名称"))
	FString BranchName = TEXT("branchName");

	UPROPERTY(Config, EditAnywhere, Category = "Config", meta = (DisplayName = "Auth Token", PasswordField = true, ToolTip = "输入你的UGit私人令牌"))
	FString AuthToken = TEXT("");

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};