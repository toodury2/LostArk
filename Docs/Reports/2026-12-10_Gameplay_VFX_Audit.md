# 게임플레이 이펙트 누락 조사

UE 5.8의 최신 Chaos PIE 로그와 캐릭터 블루프린트 기본값을 확인했다. 소스와 애셋은 조사만 했다.

| 대상 | 확인한 상태 | 영향 |
| --- | --- | --- |
| BombGun 총구 | `BP_LostArkCharacter.BombMuzzleEffect`가 None으로 로드된다. `P_Murdock_Spreadshot` 패키지가 디스크에 없다. | `LostArkCharacter.cpp`의 `SpawnEmitterAttached` 조건이 성립하지 않는다. |
| BombGun 구름 | `BP_LostArkCharacter.bEnableBombExplosionCloud`가 False다. `BombCloudEffectClass`는 `BP_BombExplosionCloud`로 로드된다. | 폭발 구름 생성 분기가 기본 설정에서 실행되지 않는다. |
| 수류탄 | `GrenadeEffect`가 None이어서 `BP_BombExplosionCloud` 경로를 사용한다. `CloudSystem`은 `NS_BombExplosionCloud`, `CloudMaterial`은 `M_BombExplosionCloud`다. | 머티리얼이 누락된 `T_Inky_Smoke_Tile`을 참조한다. DX12 SM6에서 TextureSampleParameter2D 입력이 Null이라 컴파일에 실패하며 기본 머티리얼로 대체된다. |
| 수류탄 소품 | `M_GrenadeProp`의 Abs 노드 입력이 비어 있다. | 별도 머티리얼 컴파일 오류가 확인된다. |
| 기본 공격 | `AttackEffect`는 `/Game/Blueprints/SimpleAttack`으로 로드된다. `UCombatComponent::ExecuteBasicAttack`에서 생성한다. | 참조는 유효하다. 화면 표시 여부는 별도 확인이 필요하다. |
| 아이덴티티 | `IdentitySkillEffect`는 `/Game/Effects/NS_GroundSmash`로 로드된다. 이전 Chaos PIE에서 Z 입력 후 목표 위치 근처에 활성화되었다. | 발동과 컴포넌트 생성은 확인했다. 화면 모양과 밝기는 별도 확인이 필요하다. |

최신 에디터 로그에서 D3D12 SM6이 활성이고, 저장된 뷰포트의 Niagara·Particles·Translucency는 활성 상태다. Niagara 품질은 3으로 기록된다. 최신 커밋에서 변경된 게임 애셋은 NS_GroundSmash와 관련 마스크 두 개다. BombCloud와 GrenadeProp 컴파일 경고는 전날 로그에도 존재한다.

## 복구 시 확인할 항목

- 기존 디자인을 유지하려면 누락된 Paragon Murdock 원본 콘텐츠를 먼저 복구한다. 대체가 필요한 경우 `M_BombExplosionCloud`에서 연기 텍스처 슬롯을 유효한 프로젝트 애셋으로 연결하고 SM6 컴파일을 확인한다.
- BombGun 총구용 파티클은 `BP_LostArkCharacter`의 `BombMuzzleEffect`에 연결한다. BombGun 구름 표시를 원하는 경우 같은 BP에서 `bEnableBombExplosionCloud`의 의도된 값을 확인한다.
- 로그 근거는 `Saved/Logs/LostArk.log` 2216~2266행 및 `Saved/Logs/AuditMissingEffects.log` 1601~1609행에 있다. 이번 조사에서 빌드와 화면 재현 검증은 미실행이다.
