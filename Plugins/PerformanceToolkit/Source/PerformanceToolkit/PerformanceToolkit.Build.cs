using UnrealBuildTool;

// 게임 월드 계측과 테스트 액터에 필요한 모듈을 연결한다.
public class PerformanceToolkit : ModuleRules
{
    // 외부 헤더에서 사용하지 않는 의존성은 내부로 제한한다.
    public PerformanceToolkit(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "NavigationSystem", "AIModule", "RenderCore", "RHI" });
    }
}
