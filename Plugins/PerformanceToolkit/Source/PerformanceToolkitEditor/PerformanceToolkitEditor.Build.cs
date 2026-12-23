using UnrealBuildTool;

// 에디터 탭과 클래스 선택기에 필요한 모듈을 연결한다.
public class PerformanceToolkitEditor : ModuleRules
{
    // 외부 헤더에서 사용하지 않는 의존성은 내부로 제한한다.
    public PerformanceToolkitEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "Slate", "SlateCore", "PerformanceToolkit" });
        PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "PropertyEditor", "WorkspaceMenuStructure" });
    }
}
