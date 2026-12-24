using UnrealBuildTool;

// 에디터 전용 검사 도구의 비공개 의존성이다.
public class AssetAuditToolkit : ModuleRules
{
    public AssetAuditToolkit(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "Slate", "SlateCore", "AssetRegistry",
            "WorkspaceMenuStructure", "AssetManagerEditor", "DesktopPlatform", "InputCore",
            "ContentBrowser", "UnrealEd", "AssetTools", "Projects", "Json"
        });
    }
}
