#include "Modules/ModuleManager.h"

#if WITH_EDITOR
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UnrealEdMisc.h"

namespace
{
FAutoConsoleCommand VerifyAndroidCookCommand(TEXT("Childlike.VerifyAndroidCook"),
    TEXT("Cook Android content into a separate directory for local verification."), FConsoleCommandDelegate::CreateLambda([]
    {
        const FString Project = FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath());
        const FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("AndroidCookVerification"));
        const FString Program = FUnrealEdMisc::Get().GetExecutableForCommandlets();
        const FString Args = FString::Printf(TEXT("\"%s\" -run=Cook -TargetPlatform=Android_ASTC -skipzenstore "
            "-DDC=ChildlikeProject -unattended -nosplash -stdout -OutputDir=\"%s\" -abslog=\"%s.log\""),
            *Project, *Output, *Output);
        FProcHandle Process = FPlatformProcess::CreateProc(*Program, *Args, true, false, false, nullptr, 0, nullptr, nullptr);
        if (Process.IsValid())
        {
            FPlatformProcess::CloseProc(Process);
            UE_LOG(LogTemp, Display, TEXT("Android content verification log: %s.log"), *Output);
        }
        else
        {
            UE_LOG(LogTemp, Error, TEXT("Could not start Android content verification."));
        }
    }));

FAutoConsoleCommand ProfileEditorStartupCommand(TEXT("Childlike.ProfileEditorStartup"),
    TEXT("Capture a memory report in a fresh Mac editor process."), FConsoleCommandDelegate::CreateLambda([]
    {
        const FString Project = FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath());
        const FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("EditorMemoryVerification"));
        const FString Args = FString::Printf(TEXT("\"%s\" -nohighdpi -nosplash -unattended -DDC=ChildlikeProject "
            "-UserDir=\"%s\" -abslog=\"%s.log\" "
            "-ExecCmds=\"MemReportDeferred -full name=WorkshopFreshEditor,QUIT_EDITOR\""), *Project, *Output, *Output);
        FProcHandle Process = FPlatformProcess::CreateProc(FPlatformProcess::ExecutablePath(), *Args,
            true, false, false, nullptr, 0, nullptr, nullptr);
        if (Process.IsValid())
        {
            FPlatformProcess::CloseProc(Process);
            UE_LOG(LogTemp, Display, TEXT("Editor startup profile log: %s.log"), *Output);
        }
    }));
}
#endif

class FChildlikeFunModule final : public FDefaultGameModuleImpl
{
public:
#if WITH_EDITOR
    void StartupModule() override
    {
        if (!IsRunningCookCommandlet())
        {
            return;
        }

        // The host editor does not load the Android-only PICO modules.
        const TSharedPtr<IPlugin> Pico = IPluginManager::Get().FindPlugin(TEXT("PICOOpenXR"));
        if (Pico && !Pico->IsEnabled())
        {
            FPackageName::RegisterMountPoint(Pico->GetMountedAssetPath(), Pico->GetContentDir());
        }
    }
#endif
};

IMPLEMENT_PRIMARY_GAME_MODULE(FChildlikeFunModule, ChildlikeFun, "ChildlikeFun");
