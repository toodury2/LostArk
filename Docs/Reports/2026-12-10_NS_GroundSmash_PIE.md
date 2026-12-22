# NS_GroundSmash 아이덴티티 이펙트 확인

## 발동과 표시

- `Source/LostArk/private/Player/LostArkPlayerController.cpp`의 `OnPersonalSkill`은 커서 아래 충돌 지점이 바닥으로 유효할 때 `Skill_Character_Personal`을 호출한다.
- `Source/LostArk/private/Player/LostArkCharacter.cpp`의 `Skill_Character_Personal`은 발동 조건을 검사하고 게이지를 소비한 뒤 `IdentitySkillEffect`를 충돌 지점에 생성한다. 피해 처리는 같은 함수의 별도 구간에 있다.
- `BP_LostArkCharacter`의 `IdentitySkillEffect` 참조는 `/Game/Effects/NS_GroundSmash`이다.
- `GoldGroundShockwave`는 `T_Shockwave` 링을 읽는다. 이 텍스처는 처음 조사에서 누락됐으며 기존 참조 경로에 원형 마스크를 복구했다.
- `OutwardGroundDust`의 `Texture` 파라미터는 기존 `t_Dust_Particle_D_01_01`에서 `/Game/Effects/T_GroundSmashDust`로 교체했다. 두 마스크의 바깥 모서리 알파는 0이다.

## 검증

- UE 5.8에서 저장 후 재로드하여 두 렌더러의 참조를 검증했다. 증거는 `Saved/Logs/VerifyGroundSmashCircle.log`에 있다.
- Chaos PIE에서 실제 캐릭터의 게이지를 충전하고 바닥을 조준한 다음 Z 입력을 보냈다. 게이지가 0으로 내려가고, `NS_GroundSmash` 컴포넌트가 목표 지점 근처에서 활성화됨을 확인했다. 증거는 `Saved/Logs/VerifyGroundSmashPIE.log`의 `IDENTITY PIE PASS`이다.
- 화면 캡처를 통한 형태 검증은 미실행이다. Niagara 에디터에서 `NS_GroundSmash` 프리뷰를 재생하거나 PIE에서 X로 게이지를 충전한 뒤 빈 바닥에 커서를 두고 Z를 눌러 확인할 수 있다.
- C++ 코드 변경이 없어 빌드는 미실행이다. 별도 에디터 설정은 필요 없다.
