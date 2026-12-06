# LostArk HUD 최종 레거시 및 아키텍처 감사

2026-12-06 KST · 읽기 전용 · 기준 커밋 `0c5b59a`와 A1·B1·B2·A2가 반영된 현재 작업 트리

## 결론

**A. 현 프로토타입의 HUD 리팩터링을 완료한다. 추가 변경은 필요 없다.** 메인 HUD는 Pawn이 소유하고 결과 위젯은 프로젝트 Controller가 소유한다. WaveManager는 던전의 권위 상태를 브로드캐스트하며, HUD는 부착 기간에 값을 받아 표시한다. 현재 디자인은 Blueprint에 배치돼 있고, 네이티브 대체 경로는 지정 위젯을 제공한 생산 HUD에서 실행되지 않는다. 이번 감사에서 현재 지원 경로의 추가 결함은 확인되지 않았다. 호환 API의 이중 참조와 대체 UI의 고정 시각값은 각각 조건이 충족될 때만 다시 검토할 후보다.

## 근거와 범위

- 최신 `AGENTS.md`, 현재 C++·프로젝트 설정, A2 감사와 구현 보고서, 기존 PIE 로그·Blueprint 내보내기, 기존 Asset Registry 조회 결과, Git 이력을 대조했다. 조사 대상은 `ALostArkCharacter`, `ALostArkPlayerController`, `ULostArkHUD`, `AWaveManager`, `UIdentityGaugeSubsystem`, 생산 `BP_HUD`와 `BP_GameOver` 및 연결된 Character·Controller·GameMode·WaveManager Blueprint다. Crystal, BaseMonster, Bomb, Grenade, 미니맵은 경계와 소비자 확인에 필요한 범위로 읽었다. [A2 감사](2026-12-06_HUD_A2_Lifecycle_Subscription_Audit.md) · [A2 구현](2026-12-06_HUD_A2_Lifecycle_Subscription_Implementation.md)
- 과거 `2026-12-06_HUD_GameOver_Restart_Verification.md`와 `2026-12-06_HUD_B2_GameOver_Restart_Implementation.md`는 현재 보고서 디렉터리에서 찾지 못했다. B2의 저장 그래프와 두 재시작 및 QUIT 관측은 현존 A2 산출물에서 확인했다. [저장 그래프](../../Saved/HUDA2/Implementation_20261206_174411/BP_GameOver_Saved.t3d#L142) · [기존 검증 로그](../../Saved/HUDA2/Implementation_20261206_174411/PIE.log)
- 기존 로그의 빌드, Blueprint 6종 메모리 컴파일, PIE 결과를 근거로 사용했다. 이번에는 빌드·UHT·Blueprint 컴파일·에디터·PIE·런타임 테스트·자동화·패키징·쿠킹·성능 테스트를 모두 **미실행**했다. 불꽃은 HUD 브러시의 저장된 에셋 연결만 확인했다. ShaderMap과 머티리얼 내부, 렌더링, 그래픽 설정은 조사 범위 밖이다.

## 현재 실행 경로 및 A2 계약

| 대상 | 상태 및 조치 | 확인한 책임 |
|---|---|---|
| `ALostArkCharacter::LostArkHUDClass`, `LostArkHUD` | ACTIVE · NO CHANGE REQUIRED | `EditDefaultsOnly` 클래스가 생산 `BP_HUD`를 가리킨다. `BlueprintReadOnly` 강한 인스턴스 참조는 Pawn의 명시적 소유권이다. 로컬 Controller를 위젯 소유자로 지정한다. |
| `InitializeHUD`, `NotifyControllerChanged`, `PawnClientRestart`, `OnHUDAddedToViewport`, `OnHUDRemovedFromViewport`, `RemoveHUD`, `EndPlay` | ACTIVE · NO CHANGE REQUIRED | Pawn이 엔진 뷰포트의 추가·제거 이벤트를 자신의 위젯에 한정하여 처리한다. 최초 및 명시적 재부착에서 HP·MP, 아덴, Bomb·Grenade, 현재 월드의 WaveManager 스냅샷을 적용한다. 외부 분리는 같은 객체를 보관할 수 있으며 제거는 참조와 델리게이트를 정리한다. |
| `CanApplyPresentation`, `OwningHUDPawn`, `bPresentationConstructed`, `NativeConstruct`, `NativeDestruct` | ACTIVE · NO CHANGE REQUIRED | Slate 구성, 뷰포트, 실제 소유 Pawn, 로컬 Controller와 World를 검사한다. `Hidden`·`Collapsed`에서도 연결이 유지된다. Pawn 약참조는 재소유 알림과 Controller의 Pawn 갱신 순서 차이를 처리한다. 제거 이벤트와 `NativeDestruct`의 정리 경로는 서로 다른 수명 훅을 방어한다. |
| `AWaveManager::BeginPlay`, `OnMonsterKilled`, `BroadcastDungeonProgress`, `OnDungeonProgressChanged`, `GetDungeonProgress` | ACTIVE · NO CHANGE REQUIRED | 총수와 처치 수의 권위 소유자는 WaveManager다. 초기화·처치 시 네이티브 multicast를 호출한다. 총수가 0인 경우 0을 보내고 HUD도 0을 적용한다. |
| `BindWaveProgress`, `UnbindWaveProgress`, `ApplyDungeonProgress`, `WaveProgressHandle`, `WaveProgressSource` | ACTIVE · NO CHANGE REQUIRED | 동일 월드의 유효한 소스만 구독한다. 동일 소스 핸들은 재사용하고, 해제는 핸들과 약참조를 초기화한다. 이벤트와 스냅샷을 하나의 적용 함수로 처리하며 분리 상태는 표시를 건너뛴다. |
| `GameOverWidgetClass`, `AWaveManager::GameOver`, `bGameOverShown`, `ALostArkPlayerController::ShowGameOver`, `GameOverWidget`, `EndPlay` | ACTIVE · NO CHANGE REQUIRED | 사망과 최종 웨이브 완료가 같은 요청 경로로 합류한다. WaveManager 인스턴스의 클래스 설정을 사용해 Controller가 결과 화면, UI 입력 포커스와 종료 정리를 처리한다. WaveManager의 결과 요청 가드와 Controller의 위젯 가드는 각자 다른 수명을 보호한다. |
| `AWaveManager::GameOver`의 일반 `APlayerController` 분기 | FALLBACK · NO CHANGE REQUIRED | 다른 Controller에 대한 별도 생성과 포커스 설정이다. 생산 B2 경로와 상호 배타적이다. 폴백 레이어 100은 코드값이고 프로젝트 Controller의 `GameOverZOrder`는 편집 가능한 기본값 100이다. 폴백을 실제로 사용하는 현재 레벨의 실행 여부는 NOT VERIFIED다. |
| `BP_GameOver`의 `RestartLevel`, RESTART, QUIT | ACTIVE · NO CHANGE REQUIRED | 에셋이 `World` Soft Object Reference와 버튼 동작을 소유한다. `OpenLevelBySoftObjectPtr`는 Absolute=true, Options 빈 값이다. 기존 실제 버튼 실행이 `/Game/Blueprints/Map/Chaos`에 도달했고 QUIT으로 PIE가 종료됐다. |
| `/Game/UI/BP_GameOver` | LEGACY · NO CHANGE REQUIRED | 저장된 Registry 자료의 `ObjectRedirector`다. `/Game/Blueprints/UI/BP_GameOver`로 해석되며 TopDownMap 외부 액터의 참조가 기록돼 있다. 동일 화면의 두 번째 구현으로 취급할 근거가 없다. |

진입 기본맵은 `/Game/TopDown/Maps/TopDownMap`, GameMode는 `BP_LostArkGameMode`다. 생산 기본 클래스는 `BP_LostArkCharacter`와 `BP_LostArkPlayerController`다. WaveManager의 결과 클래스는 `BP_GameOver`다. 기존 검증은 단일 활성 HUD, 숨김 상태 갱신, 분리 중 표시 보호, 재부착, 재소유, 재시작을 포함한다. HUD와 Pawn의 타이머 소유권 분리, A2 이전 문제의 재발 방지, 아덴 `bInitial` 처리와 수명 훅을 이후 변경에서도 보존해야 한다. [설정](../../Config/DefaultEngine.ini#L2) · [Pawn](../../Source/LostArk/private/Player/LostArkCharacter.cpp#L250) · [HUD](../../Source/LostArk/private/Player/LostArkHUD.cpp#L26) · [WaveManager](../../Source/LostArk/private/Level/WaveManager.cpp#L215) · [Controller](../../Source/LostArk/private/Player/LostArkPlayerController.cpp#L155) · [맵 조회](../../Saved/HUDAudit/maps.json) · [에셋 의존성 조회](../../Saved/HUDAudit/assets.json)

## WaveManager 레거시 및 참조 안전성

| 후보 | 분류 | 소비자·위험·조치 |
|---|---|---|
| `AWaveManager::SetLostArkHUD(ULostArkHUD*)` | LEGACY · NO CHANGE REQUIRED | 선언은 `WaveManager.h`의 `BlueprintCallable`, 정의는 `WaveManager.cpp`다. 프로젝트 C++ 호출자를 찾지 못했으며 최신 내보내기 6종에서 호출 노드나 멤버 참조를 찾지 못했다. 초기 커밋 `615c920`에서는 `Init`·`UpdateMonsterCount` 호출 및 직접 갱신의 진입점이었다. 현재 Setter는 이전 위젯 구독을 해제하고 새 위젯을 동일한 `BindWaveProgress`로 넘긴다. Pawn 없이 만들어 붙인 HUD는 A2 소유권 검사에서 이를 통과할 수 없다. 수류탄·해골·일반 Controller 결과 화면 폴백의 선행 조건에도 이 호출은 없다. |
| `AWaveManager::LostArkHUD` | DUPLICATED · NO CHANGE REQUIRED | `UPROPERTY()` 강한 참조로 Setter만 읽고 쓴다. `BlueprintReadOnly`, `BlueprintReadWrite`, 편집 지정자가 없다. 활성 진행 방송, 구독과 정리에는 필요 없다. 호환 호출 시 이전 대상을 기억하는 용도는 있다. 호출한 적이 있는 경우 Pawn이 HUD를 제거해도 이 필드는 별도로 남을 수 있고, 후속 Setter 교체·해제 호출이 기존 구독을 끊을 수 있다. 현 생산 사용이나 잘못된 갱신, GC 누수는 확인되지 않았다. |
| `ALostArkCharacter::LostArkHUD`와 `ULostArkHUD::OwningHUDPawn` | ACTIVE · NO CHANGE REQUIRED | 강한 소유 참조와 약한 역참조다. 양쪽의 역할을 제거하면 A2의 재부착과 소유 검증에 영향이 있다. WaveManager의 `WaveProgressSource` 약참조와 핸들도 구독 소스 추적과 해제에 필요하다. |
| `ULostArkHUD::OnVitalsChanged`, `OnIdentityGaugeChanged`, `OnDungeonProgressChanged` | ACTIVE 호출 / NOT VERIFIED 전체 Blueprint 구현 · NO CHANGE REQUIRED | 헤더의 `BlueprintImplementableEvent`이며 C++의 각 표시 함수가 호출한다. 현재 생산 HUD 저장 그래프에서는 구현을 찾지 못했다. 디자이너가 경고나 완료 연출을 연결할 수 있는 기존 확장점이다. `OnDungeonProgressChanged`의 이름은 WaveManager 네이티브 multicast와 같지만 수명과 소비자가 다르다. |
| `MonsterCount`, `Skill_1_CoolDownBar` / `HPBar`, `MPBar`, `GrenadeGaugeBar` / `TotalMonsterCount` | ACTIVE · NO CHANGE REQUIRED | 앞 두 바는 `BindWidget`, 후속 세 바는 `BindWidgetOptional`이다. 생산 HUD 트리에서 각각 찾을 수 있고 표시 업데이트의 직접 대상이다. `TotalMonsterCount`는 HUD의 Blueprint 읽기용 스냅샷이며 권위 데이터는 WaveManager에 있다. 이 스냅샷을 사용하는 생산 그래프는 발견하지 못했으나 C++ 적용 경로는 활성이다. |
| `BP_HUD.Get_MonsterCount_Percent`, `Get_MonsterCount_FillColorAndOpacity`와 두 UI의 기본 비활성 이벤트 노드 | LEGACY · OPTIONAL 보류 | 저장 그래프에는 두 함수가 남아 있고 `Bindings(` 항목, 연결된 호출, 활성 `PreConstruct/Construct/Tick` 표시 로직은 확인되지 않았다. 현재 퍼센트는 C++ `SetPercent`가 소유한다. 기존 함수가 다른 Blueprint에서 호출되는지와 바인딩 메타데이터가 완전히 비었는지는 NOT VERIFIED다. 제거의 이익은 그래프 정리 정도다. |

저장 내보내기에서 확인한 직접 소비자 범위는 `BP_HUD`, `BP_GameOver`, `BP_LostArkCharacter`, `BP_LostArkPlayerController`, `BP_WaveManager`, `BP_LostArkGameMode`다. 애셋 패키지 의존성 정보는 참조 후보 범위를 좁히지만 멤버 그래프 호출을 증명하지 않는다. 프로젝트 외부 Blueprint, 런타임 문자열 호출, 아직 로드·내보내기하지 않은 그래프의 완전한 참조 검사는 NOT VERIFIED다. API 제거에는 해당 노드의 Blueprint 컴파일 실패, 저장된 참조 손실 가능성이 있다. [Wave 선언](../../Source/LostArk/public/Level/WaveManager.h#L62) · [호환 함수](../../Source/LostArk/private/Level/WaveManager.cpp#L273) · [HUD 리플렉션](../../Source/LostArk/public/Player/LostArkHUD.h#L44) · [HUD 그래프](../../Saved/HUDA2/Implementation_20261206_174411/BP_HUD_Saved.t3d#L842)

추가로 현재 작업 트리의 `Content`와 `Plugins`에 있는 바이너리 패키지 4,861개(애셋 4,847개, 맵 14개)에서 ANSI 및 UTF-16LE 문자열을 읽기 전용으로 검색했다. `SetLostArkHUD`와 세 HUD Blueprint 이벤트 이름은 일치 0건이었다. 대조군으로 `GrenadeGaugeBar`와 `ProgressBar_102`는 `BP_HUD.uasset`에서, 새 HUD 경로는 Pawn 에셋에서, 옛 GameOver 경로는 리다이렉터와 TopDownMap 외부 액터 패키지에서 탐지됐다. 최신 내보내기에 대응하는 현재 Blueprint 여섯 파일의 SHA-256은 A2 종료 당시 기록과 모두 일치했다. 문자열 검색은 Unreal import/export 테이블 전체를 해석하는 방식이 아니므로 호출 노드가 없다는 전역 보증에는 사용하지 않았다. [A2 종료 해시](../../Saved/HUDA2/Implementation_20261206_174411/after.csv)

## Grenade 및 Bomb 쿨다운 표시

- **ACTIVE · NO CHANGE REQUIRED**. `CanGrenade`, `GrenadeAttack`, `ActiveGrenadeCooldown`, `GrenadeCooldownTimer`와 `ResetGrenadeCooldown`의 소유자는 Pawn이다. 구성된 `GrenadeCooldown`과 릴리스 지연+비행 시간 중 큰 값이 실제 쿨다운 기준이고, `GetGrenadeCooldownPercent`는 남은 시간/적용 시간 비율을 0~1로 제한한다. 시작 1, 활성 중 Tick의 비율, 만료 0, A2 부착 스냅샷이 같은 `UpdateGrenadeCooldown`으로 들어간다. Bomb은 `BombCoolTimeTimerHandle`, `bCanBomb`, `GetBombCooldownPercent`, `UpdateBombCooldown`과 `Skill_1_CoolDownBar`를 별도로 사용한다. 피해·릴리스·비행·`DetonateGrenade`·효과는 UMG 바인딩에 의존하지 않는다. [Pawn 쿨다운](../../Source/LostArk/private/Player/LostArkCharacter.cpp#L363) · [Grenade 시작](../../Source/LostArk/private/Player/LostArkCharacter.cpp#L674)
- **ACTIVE · NO CHANGE REQUIRED**. 생산 `BP_HUD.GrenadeGaugeBar`는 `Overlay_137` 아래의 디자이너 바다. BottomToTop, 검정 알파 0.5, HitTestInvisible이다. Bomb 바도 동일 채움 방향과 색을 저장하지만 별도 슬롯과 상태를 갖는다. 네이티브 경로는 해당 바의 Percent만 변경한다. [저장된 바 설정](../../Saved/HUDA2/Implementation_20261206_174411/BP_HUD_Saved.t3d#L795) · [기존 부착·분리·재부착 로그](../../Saved/HUDA2/Implementation_20261206_174411/Grenade-rendered.log#L2093)
- **FALLBACK · NO CHANGE REQUIRED**. `ULostArkHUD::NativeConstruct`는 `GrenadeGaugeBar`가 없고 `SkillBoxLeft`의 두 번째 자식이 `UBorder`, 그 콘텐츠가 `UOverlay`이며 `WidgetTree`와 Bomb 바가 유효할 때만 `UProgressBar` 하나를 만든다. Bomb 스타일·채움 방향/방식·색을 복사하고 가시성은 HitTestInvisible, 슬롯 정렬은 가로·세로 Fill이다. `GrenadeCooldownBar` 약참조로 같은 트리에서 중복 생성을 방지한다. 생산 경로는 기존 바를 선택한 뒤 반환하므로 이 구성은 대체 레이아웃의 조건부 호환 기능이다. 실제로 그 조건을 충족하는 다른 HUD의 운용 여부는 NOT VERIFIED다. 폴백 제거 시 호환 레이아웃에 수류탄 표시가 사라질 수 있다. [네이티브 구성](../../Source/LostArk/private/Player/LostArkHUD.cpp#L112)

## 아덴 및 네이티브 대체 UI

| 대상 | 분류 | 근거 및 적절한 책임 |
|---|---|---|
| `SetIdentityGauge`, `AddIdentityGauge`, `ChargeIdentityFromMonster`, `ResetIdentityGauge`, `IsIdentityGaugeFull`, `Skill_Character_Personal` | ACTIVE · NO CHANGE REQUIRED | Pawn이 충전·최댓값·완충 판정·소비를 처리한다. 기존 몬스터 사망과 Controller 입력이 권위 경로에 연결된다. BlueprintCallable/BlueprintPure 멤버는 기존 계약이다. 데모 입력의 완충 도움 함수도 개발 입력 경로에서 참조된다. |
| `UIdentityGaugeSubsystem::ChargeRatio`, `GetChargeRatio`, `SetChargeRatio` | ACTIVE · NO CHANGE REQUIRED | GameInstance 범위에서 레벨 간 비율을 유지한다. Pawn이 시작 시 현재 최대치로 복원하고 값 변경 시 저장한다. Widget이나 타이머를 보유하지 않는다. 두 RESTART에서 비율 복원이 관측됐다. |
| `NativeOnInitialized`, `IdentityGaugeBar`, `ProgressBar_102`, `IdentityProgressBar` | ACTIVE 생산 이름 / FALLBACK 호환 선택 · NO CHANGE REQUIRED | `BindWidgetOptional IdentityGaugeBar`를 우선 선택하고, 없으면 이름으로 `ProgressBar_102`를 찾는다. 현재 생산 위젯은 후자이며 BottomToTop의 저장된 FillImage 브러시에 `M_IdentityGauge_Fire`를 연결한다. 기존 조회에 `T_IdentityGauge_Fire` 의존성이 있다. 불꽃 관련 C++은 비율 적용과 대상 바 선택이며 브러시는 UMG 소유다. 기존 이름을 변경하면 이름 조회와 관련 바인딩을 함께 확인해야 한다. |
| `ConstructIdentityGauge`, `IdentityFrameTexture`, `IdentitySkullTexture`, `IdentityEyeGlowTexture`, `IdentityKeyFontSize` | FALLBACK · NO CHANGE REQUIRED | 두 바가 없고 비어 있는 `SkillBoxCenterBorder`와 유효한 `WidgetTree`, 프레임·해골 텍스처가 있으면 Overlay, ProgressBar, Image, TextBlock을 만든다. 눈 텍스처는 선택 사항이다. 텍스처 3개와 글꼴 크기 기본 20은 `EditDefaultsOnly`다. 제공된 생산 트리는 이미 바가 있어 이 분기에 진입하지 않는다. 대체 설정의 실제 소비 Blueprint 및 시각 검증은 NOT VERIFIED다. |
| `UpdateIdentityGauge`, `OnIdentityGaugeChanged`, `bIdentityFull` | ACTIVE 전달 / FALLBACK 해골 전환 · NO CHANGE REQUIRED | 비율을 정규화해 유효한 바에 적용하고 Blueprint 이벤트에 완충 여부와 `bInitial`을 전달한다. 대체 아이콘이 있는 구성에서 상태 전환 시 두 해골의 가시성을 전환한다. 완충 스냅샷은 모양을 복원하고 펄스를 예약하지 않는다. 생산 그래프에는 별도 완충 이벤트나 위젯 애니메이션 구현을 찾지 못했다. |
| `IdentitySkullOverlay`, `IdentityPulseTimer`, `IdentityPulseStart`, `UpdateIdentityPulse`, `StopIdentityPulse` | FALLBACK · NO CHANGE REQUIRED | 실제 완충 전환에서만 펄스를 예약한다. 로직은 0.28초, 1/60초 타이머, 사인 진폭 0.16, 종료 스케일 1.0이다. 분리, 완전 제거, Slate 파괴에서 정리한다. 생산 HUD는 해골 오버레이를 생성하지 않으므로 두 연출이 동시에 실행된다는 근거가 없다. 기존 생산 타이머 샘플의 HUD 소유 타이머는 0개이며 대체 펄스의 화면 계측은 NOT VERIFIED다. |

대체 해골에서만 적용되는 값은 Canvas 최소 치수를 150으로 나눈 크기 배율(슬롯 미검출 시 1), 게이지 안쪽 여백 22×배율, 해골 여백 17×배율, 검정 배경, 바 RGBA (0.75, 0.012, 0.025, 1), BottomToTop, 피벗 (0.5, 0.5), 완충 해골 RGBA (1, 0.84, 0.84, 1), 눈 크기 (26, 15)×배율·오프셋 (±10.5, -1.5)×배율·RGBA (1, 0.065, 0.01, 0.95), 흰색 `Z` 텍스트와 하단 여백 4, Fill 정렬 및 눈의 중앙 정렬이다. Border는 콘텐츠 흰색·브러시 투명·패딩 0으로 설정된다. 이는 생성한 대체 레이아웃의 시각 기본값이다. 해당 대체 UI를 디자이너가 실제로 유지하게 되는 시점에 색·배치·키 라벨·펄스 표현은 위젯 트리와 UMG 애니메이션이 적절한 소유자다. 현재 생산 바에 재구성하거나 네이티브 값을 일괄 노출할 이익은 확인되지 않았다. [아덴 권위 로직](../../Source/LostArk/private/Player/LostArkCharacter.cpp#L1129) · [GameInstance 저장](../../Source/LostArk/public/Player/IdentityGaugeSubsystem.h) · [아덴 브러시](../../Saved/HUDA2/Implementation_20261206_174411/BP_HUD_Saved.t3d#L829) · [대체 해골](../../Source/LostArk/private/Player/LostArkHUD.cpp#L150) · [펄스](../../Source/LostArk/private/Player/LostArkHUD.cpp#L248)

바이너리 검색에서 `IdentitySkullTexture`와 `IdentityEyeGlowTexture` 이름은 생산 `BP_HUD` 패키지에 있었고 `IdentityFrameTexture` 이름은 검출되지 않았다. 이름 존재만으로 현재 CDO 값이나 폴백 사용 여부를 판정할 수 없다. 두 바가 모두 없을 때만 해골을 구성하는 소스와 현재 위젯 트리의 `ProgressBar_102`가 생산 경로를 결정한다.

## 디자이너 설정과 마무리 판단

| 설정 또는 책임 | 현 소유자와 판단 |
|---|---|
| 레이아웃, 위치·크기·정렬, 이미지·텍스처·색·알파, 표시·채움 방향 | 생산 `BP_HUD` 및 `BP_GameOver`의 WidgetTree와 Unreal UMG의 브러시·슬롯·Visibility 설정이다. 수치·레이아웃 편집에 C++ 수정이 필요 없다. `MonsterCount`는 저장값 0, BottomToTop/Mask이며 런타임 비율은 C++ 데이터 적용이 담당한다. |
| HP·MP 경고 기준과 UMG 애니메이션 | `UpdatePlayerVitals`는 값을 정규화하고 현재 바와 이벤트에 전달한다. 생산 그래프 및 HUD C++에서 별도 경고 임계값을 찾지 못했다. 추후 경고나 애니메이션 요구가 생기면 `OnVitalsChanged`나 `OnIdentityGaugeChanged`를 사용해 Widget Blueprint에서 지정할 수 있다. |
| 아덴 및 쿨다운 지속시간, 회복, 던전 계산 | C++ 게임플레이 규칙과 에디터에서 편집 가능한 밸런스 기본값이 소유한다. 슬롯 색과 퍼센트 표시는 별도다. 현재 설계에 추가 데이터 복제나 위젯 권위 타이머가 필요 없다. |
| 결과 화면 구성과 재시작 | GameOver 클래스는 WaveManager 설정, 레이어는 프로젝트 Controller 기본값, 버튼과 UI 배치는 Widget Blueprint, 목적지는 기존 World Soft Object Reference가 담당한다. |
| 미니맵 | Pawn의 `MinimapCapture`와 UMG `BD_Minimap`의 책임이 구분된다. 기존 검증에서 `RT_Minimap` 연결을 확인했다. 카메라 부착은 C++, 배치는 Widget Blueprint다. |

**NECESSARY 없음. RECOMMENDED 없음. OPTIONAL은 현재 단계에서 보류한다.** 추후 특정 요구가 생길 때만 다음 순서로 다룬다.

1. WaveManager 호환 API 제거가 필요한 경우, 먼저 해당 클래스와 함수의 에디터 Find in Blueprints 및 Asset Registry 참조를 외부 액터·레벨 스크립트까지 확인한다. 호출자가 있다면 현재 Pawn 부착 스냅샷과 네이티브 delegate 경로로 이동할 수 있는지 협의한다. 무참조를 확인한 뒤 별도 승인으로 Setter와 호환 필드만 제거할 수 있다. 강한 역참조 하나를 줄이는 이익은 작고, 구현 난이도는 낮지만 저장 그래프 파손 위험은 미확인이다. 그때 관련 Blueprint 재컴파일 및 최초 부착·분리·재부착·처치 갱신을 최소 확인한다. 약참조만 교체하는 중간 변경도 수명 요구가 확인될 때 검토한다.
2. 던전 바의 남은 그래프를 정리해야 한다면 먼저 두 함수의 Find References 및 바인딩을 확인하고, 호출이 없을 때 해당 함수 그래프만 대상으로 한다. 구현은 작고 게임플레이 위험은 낮지만 숨은 바인딩이 있다면 색 또는 진행률에 영향이 있다. 승인 후 HUD 컴파일과 초기 0→첫 처치 표시를 확인한다.
3. 대체 HUD를 실제 콘텐츠에서 사용하거나 폐기할 때만 레이아웃 의존성과 소유자를 확인한다. 에디터 배치 바 또는 기존 Blueprint 애니메이션으로 이전하는 경우 대체 설정에서 현재 모양과 작동을 검증하고, 완충·초기화·재부착·분리 중 타이머, 수류탄 활성/만료만 집중 확인한다. 복잡도와 시각 회귀 위험은 Setter 정리보다 크다. 생산 설정과 게임플레이 변경은 별도 요구가 필요하다.

네이티브 델리게이트의 실제 등록 수, Blueprint 이벤트 호출 횟수, 대체 UI 시각 동작과 모든 대체 구성의 레퍼런스 완결성은 **NOT VERIFIED**다. 이 결과를 GC 또는 누수 판정으로 사용하지 않는다. 현 상태로 종료하는 데 필요한 추가 에디터 작업은 없다.
