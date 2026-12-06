# LostArk Chaos 몬스터 시스템 안정화 검증

2026-12-06 KST · 기준 커밋 `606f2c8` 및 작업 트리의 몬스터 안정화 변경 4개 파일 · UE 5.8

## 대상 및 실행 환경

최신 `AGENTS.md`와 현재 `WaveManager.cpp/.h`, `BaseMonster.cpp/.h`의 작업 트리 diff를 기준으로 검증했다. 시작 시점에 몬스터 AI 감사와 안정화 구현 보고서는 작업 트리에 없었다. HUD 최종 감사 보고서는 시작 시점에 이미 삭제 상태였으며 HEAD에 저장된 내용을 참조했다. 기존 A2 PIE 스크립트의 레벨 로드·피해·버튼 호출 방식을 참고하되, 이전 실행의 PASS는 이번 결과에 포함하지 않았다.

- **PASS** `LostArkEditor Win64 Development` 정식 빌드. UE 5.8 설치 경로의 `Build.bat`에서 `-WaitMutex -NoHotReloadFromIDE`를 사용했다. UHT 실행과 `WaveManager.cpp`, `BaseMonster.cpp`, 생성 코드 컴파일 및 `UnrealEditor-LostArk.dll` 링크를 확인했다. 종료 결과 `Succeeded`, 약 39.20초. [빌드 로그](../../Saved/ChaosStabilityVerification_20261206/Build.log)
- 검증은 새 Editor DLL과 Unreal Python, Standalone Chaos PIE의 생산 실행 경로를 사용한다. 예외 입력은 세션 내 인스턴스에서만 주입한다. 패키징·쿠킹은 미실행.
- 테스트 산출물은 `Saved/ChaosStabilityVerification_20261206/`에 저장했다. [PIE 스크립트](../../Saved/ChaosStabilityVerification_20261206/verify.py) · [PIE 기록](../../Saved/ChaosStabilityVerification_20261206/PIE.log)

## 첫 실행과 예외 검증

- **PASS** `BP_NormalMonster`, `BP_RareMonster`, `BP_Crystal`, `BP_WaveManager`, `BP_HUD`, `BP_GameOver`를 메모리에서 컴파일했다. 상태는 모두 `BS_UP_TO_DATE`였다. [컴파일 로그](../../Saved/ChaosStabilityVerification_20261206/PIE.log#L1891)
- **PASS** 최종 웨이브에서 PIE 인스턴스의 NamedClass를 비운 부분 실패 시 일반 5마리만 생성됐다. 기존 계획 총수는 16, 실제 최종 처치는 15, HUD는 0.9375였고 결과 위젯 1개와 시체 제거를 확인했다. [부분 실패 로그](../../Saved/ChaosStabilityVerification_20261206/PIE.log#L2209)
- **PASS** 일반 몬스터의 추적 중 위치 변화와 공격 몽타주 재생, HP 50 감소를 관측했다. 생성 연출 도중 양수 피해를 요청하니 반환 0 및 최대 HP 유지였다. 사망 직후 카운트 0→1, DeathMontage 재생 중 액터 유지, 사체에 대한 재피해 반환 0과 카운트 불변, 캡슐 `NoCollision`, 이동 모드 `MOVE_None`을 확인했다. `ListTimers`에서 대상 `ABaseMonster::ResetAttack` 타이머가 사망 직전 활성, 직후 목록에서 제거됨을 확인했다. [일반 몬스터 공격·사망 로그](../../Saved/ChaosStabilityVerification_20261206/PIE.log#L1982)
- **PASS** Negative(-3), NaN, +Inf가 모두 반환 0이고 HP 100을 유지했다. 정상 양수 1은 반환 1, HP 100→99였다. 0 역시 공개 `ApplyDamage` 경로에서 반환 0을 관측했으나 UE가 0을 `TakeDamage`에 전달하기 전에 걸러내므로 모듈의 직접 0 가드는 **STATIC VERIFIED**다. [피해 로그](../../Saved/ChaosStabilityVerification_20261206/PIE.log#L2285)
- **FAIL (첫 계측)** 희귀 몬스터의 추적과 몽타주는 관측했으나, 접촉 전 측정부터 실제 적중까지 회복이 포함되어 순감소량 148.33을 공격력 150과 비교한 판정이 실패했다. 후속 실행에서는 치유량을 바꾸거나 허용 오차를 완화하지 않고 적중 직전 프레임의 HP를 기준으로 사용했다.
- **FAIL (첫 테스트 주입)** `DeathMontage`는 EditDefaultsOnly여서 Python이 PIE 액터의 인스턴스 쓰기를 거부했다. 후속 실행은 설정값을 메모리의 클래스 기본 객체에서 스폰 순간에만 임시 덮어쓰고 `finally`에서 원복하는 별도 테스트를 사용했다. 생산 코드와 에셋을 수정해 테스트를 통과시키는 방식은 사용하지 않았다. [첫 실패 기록](../../Saved/ChaosStabilityVerification_20261206/PIE.log#L2076) · [주입 거부 기록](../../Saved/ChaosStabilityVerification_20261206/PIE.log#L2290)

## 내부 집계 경계

| 항목 | 판정 및 근거 |
|---|---|
| `AliveMonsterCount` 사망 처리 시 값 | **PASS**. 기존 `Monster killed / Alive in wave` 네이티브 로그에서 각 처치마다 감소하고, 부분 실패 웨이브는 4→3→2→1→0인 것을 확인했다. 빈 웨이브에서 외부 사망 통지를 강제로 실행하는 테스트는 **STATIC VERIFIED**로 제한했다. 생존 수 0의 네이티브 방어문, `bIsDead`의 동일 액터 재진입 가드와 정상 피해로 같은 사체를 다시 때려도 카운트가 올라가지 않는 PIE 결과를 확인했다. |
| `LastSpawnedWave`, `bCanFinishWave`, `CurrentWave` | **STATIC VERIFIED**. 같은 웨이브 재호출 차단, 스폰 완료 전 전환 차단, 완료 소비 후 게이트 해제와 인덱스 증가를 소스에서 확인했다. 정상 Wave 순서 및 부분 실패 뒤 전환은 실제 PIE에서 관측했다. 스폰 루프 한가운데의 재진입이나 중복 스폰 함수를 호출하는 주입 및 private 필드 직접 계측은 **NOT VERIFIED**다. |
| 적중 제한 및 임의 취소 후 Notify | **DEFERRED**. 요청에 따라 별도 리팩터링이나 회귀 범위 확대를 하지 않았다. |

## 플레이어 사망과 후속 계측

- **PASS** 몬스터 공격으로 플레이어가 사망했다. 1.55초 후 모든 생존 몬스터가 사망 시점 위치에서 1cm 이내, 속도 1cm/s 미만, 공격 몽타주 종료 상태였고 플레이어 HP 0과 결과 위젯 1개를 확인했다. [플레이어 사망](../../Saved/ChaosStabilityVerification_20261206/PIE-followup.log#L2095)
- 두 번째 실행의 일반 몬스터 피해 계측도 동일 프레임에 합산된 HP 회복 때문에 순감소 48.33을 관측했다. 마지막 실행에서는 일반/Named의 설정은 유지하면서 테스트용 PIE 플레이어의 HP 회복만 0으로 격리했다. `DeathMontage`의 클래스 기본값을 스폰 직후 원복했을 때는 원복 값이 테스트 인스턴스에도 적용돼 무몽타주 입력 검증이 실패했다. 마지막 실행은 테스트 액터를 판정할 때까지 임시 값을 유지하고 판정 뒤 즉시 원복하는 방식으로 바꿨다. [후속 계측 로그](../../Saved/ChaosStabilityVerification_20261206/PIE-followup.log#L1966)

## 최종 PIE 결과

| 사례 | 결과와 실제 관측 |
|---|---|
| 1차·2차 Crystal 및 완료 | **PASS**. 각각 일반 5, Named 0. 기존 C++ 처치 로그의 생존 수 4→3→2→1→0. 누적 5/16과 10/16을 표시하고 다음 Crystal이 각각 하나 존재했다. |
| 3차 Crystal 및 완료 | **PASS**. 일반 5, Named 1. 생존 수 5→4→3→2→1→0. 최종 처치 16/16, HUD 1.0. 정상 완료 로그의 GameOver 요청 1건과 활성 위젯 1개를 확인했다. |
| 일반·Named 추적, 공격 및 피해 | **PASS**. 두 종류 모두 배치 위치에서 이동해 플레이어에 접근했고 공격 몽타주가 실제로 재생됐다. 테스트용 플레이어 HP 회복을 격리한 뒤 일반 50, Named 150으로 생산 `attackPoint`와 일치했다. 생산 `AttackHit`의 기존 호출 경로는 몽타주 Notify다. Notify 엔트리의 정확한 실행 횟수와 몬스터 이동 속도 초당 실측은 별도 계측하지 않았다. |
| 정상 사망과 제거 | **PASS**. Normal·Named의 DeathMontage 재생 중 액터가 존재하는 순간 처치와 생존 수 감소를 확인했다. 이후 시체가 모두 사라졌다. 일반·Named에서 공격 중 사망 직전 `ResetAttack` 타이머가 존재했고, 사망 직후 타이머 목록에서 대상 핸들의 콜백이 사라졌다. 사체에 다시 피해를 주면 반환 0, 카운트 불변이었다. |
| 사망 몽타주 중단, 없음, 재생 실패 | **PASS**. Normal과 Rare의 Montage를 재생 확인 직후 중단했고 제거를 확인했다. 두 클래스에서 `DeathMontage=None`과 비어 있는 임시 `AnimMontage`를 각각 검증했다. 빈 몽타주의 `Montage_Play` 반환 0 확인 후 치명타로 즉시 제거됐다. 실패·무몽타주·별도 Rare 중단은 WaveManager가 등록하지 않은 개체에서 실행했으며 Wave 처치 수는 0으로 유지됐다. |
| 충돌·이동·아덴 | **PASS**. 사망 직전 진행 중이던 공격 대상에서 캡슐 NoCollision과 이동 None, 첫 웨이브 처치 시 아덴 0→50, Z 피해 타입 처치 시 아덴 불변, RESTART 후 완충 비율 1.0 유지를 확인했다. |
| RESTART 및 재시작 이후 진행 | **PASS**. 정상 최종 결과 위젯의 실제 RESTART 클릭 콜백으로 Chaos에 진입했다. 새 Pawn, 이전 결과 위젯 분리, 처치 0을 확인했다. 새 세션 첫 Crystal에서 일반 5마리를 생성·처치해 처치 수 5와 두 번째 Crystal 생성까지 확인했다. |
| 전체 스폰 실패 및 QUIT | **PASS**. 재시작한 세션의 두 번째 Wave에서 NormalClass를 비웠다. 5개 슬롯이 모두 실패했고 기존 처치 5, HUD 0.3125를 유지했다. 추가 Crystal과 생존 몬스터는 없었고 실패 로그 1건과 결과 위젯 1개를 관측했다. 같은 위젯의 QUIT 클릭 콜백으로 PIE가 종료됐다. |

최종 실행에는 앞선 원인이 정리된 정상·전체 실패·독립 몬스터만 포함했다. 이미 통과한 부분 실패·플레이어 사망·Blueprint 컴파일은 반복하지 않았다. [최종 스크립트](../../Saved/ChaosStabilityVerification_20261206/verify_final.py) · [세 번째 웨이브·Named](../../Saved/ChaosStabilityVerification_20261206/PIE-final.log#L2057) · [재시작·전체 실패·QUIT](../../Saved/ChaosStabilityVerification_20261206/PIE-final.log#L2124) · [독립 몬스터 및 원복](../../Saved/ChaosStabilityVerification_20261206/PIE-final.log#L2228)

## 임시 입력 및 보존 확인

PIE에서 몬스터 위치, 플레이어 회복률, 실패 테스트의 WaveManager 클래스 슬롯을 사용하고 PIE 종료로 정리했다. 독립 몬스터의 임시 Montage와 None 주입은 메모리 CDO에서만 시행했다. 각 사례 뒤 저장값 원복 5건을 로그에서 확인했다. 생산 Blueprint 저장 및 맵 저장은 실행하지 않았다. Chaos, Normal/Rare BP, Left/Right 공격 몽타주, WaveManager·Crystal BP, HUD·GameOver BP 9개 파일의 SHA-256이 HEAD의 Git LFS 객체 해시와 일치했다. Git 상태에서 기존 4개 C++ 수정과 시작 전 보고서 삭제 상태가 유지됐으며 이번 검증에서 생산 코드를 수정하지 않았다. `git diff --check` 통과. 별도 지속 자동화 프레임워크는 추가하지 않았다.

## 종료 판단과 남은 확인

실행한 정상 Chaos 경로, 부분·전체 생성 실패, 정상·중단·누락·재생 실패 사망 경로에서 추가로 반드시 수정해야 할 제품 문제는 확인되지 않았다. 해당 동작 기준으로 안정화 구현 단계는 종료할 수 있다. private 필드의 직접 계측과 의도적인 스폰 중 재진입 주입까지 포함한 **전체 검증 완료 판정은 보류**한다.

직접 확인이 필요한 경우 Debugger로 Chaos PIE에서 `SpawnMonsterWave`의 스폰 직후·종료 직전, `OnMonsterKilled`의 감소 전후, `AllMonsterKilled`의 가드에 중단점을 둔다. `AliveMonsterCount`는 등록 성공 수와 사망 수의 차이, `LastSpawnedWave`는 현재 스폰 웨이브, `bCanFinishWave`는 전체 스폰 종료 전 false와 전환 직전 재해제, `CurrentWave`는 마지막 사망 뒤 한 번 증가가 기대값이다. 중복 호출 및 스폰 도중 통지는 향후 디버거 또는 승인된 임시 네이티브 테스트의 주입 항목이다. 0 이하 가드를 직접 호출하는 시험에는 `UGameplayStatics::ApplyDamage` 대신 C++ `TakeDamage` 진입점을 사용한다. 현재 필요한 에디터 설정 변경은 없다.
