# RapidFire 3번 슬롯 쿨다운 UI

2026-12-23 · UE 5.8 · C++ 구현 및 정적 검토

## 확인한 구성

읽기 전용 Python 명령릿으로 /Game/Blueprints/UI/BP_HUD의 SkillBoxLeft를 조회했다. Saved/Logs/RapidFireHudRead.log에서 0번 자식은 Border_16 → Overlay_50 → Skill_1_CoolDownBar, 1번은 Border_59 → Overlay_137 → GrenadeGaugeBar, 2번은 Border → Overlay → Image와 TextBlock_1이다. 세 번째 슬롯에는 기존 쿨다운 위젯이 없었다. BP와 입력 애셋은 저장하거나 수정하지 않았다.

## 변경과 실행 흐름

- Source/LostArk/public/Player/LostArkHUD.h 및 private/Player/LostArkHUD.cpp에 약한 참조 RapidFireCooldownBar와 UpdateRapidFireCooldown을 추가했다. NativeConstruct에서 기존 GrenadeGaugeBar가 있어도 3번을 초기화한다. 기존 2번 대체 게이지 생성 코드를 CreateSkillCooldownBar로 분리했다. 1번은 그대로 두고 2번은 기존 디자이너 게이지 우선 순서와 대체 동작을 유지한다.
- 3번 오버레이의 마지막 자식으로 입력을 가로채지 않는 UProgressBar를 한 번만 추가한다. 1번 스타일, 채움 방향 및 방식, 색과 알파, 렌더 불투명도, 테두리 패딩을 복사한다. 기존 이미지의 색상 자체는 바꾸지 않는다.
- Source/LostArk/public/Player/LostArkCharacter.h 및 private/Player/LostArkCharacter.cpp에 GetRapidFireCooldownPercent와 ResetRapidFireCooldown을 추가했다. StopRapidFire의 기존 활성 검사 통과 후 양수인 유효 쿨다운만 시작한다. 키 해제, 취소, 최대 지속시간, 사망 모두 같은 경로다. 활성화 실패 또는 강제 종료 뒤 다시 해제하면 조기 반환한다.
- 기존 RapidFireCooldownTimer에 만료 콜백을 연결했다. 시작 즉시 음영을 표시하고 기존 Tick에서 활성 중에만 GetTimerRemaining / GetTimerRate를 0~1로 제한해 전달한다. 만료 콜백은 정확히 0을 전달한다. OnHUDAddedToViewport에서도 동일한 비율을 전달한다. 타이머와 UI 애니메이션을 추가하지 않았다.
- BP_LostArkCharacter의 RapidFire → Cooldown 또는 레벨 인스턴스의 기존 설정을 사용한다. C++ 기본 8초는 변경하지 않았다. 진행 중에는 이미 등록된 타이머 길이를 유지하고 다음 종료부터 변경값을 사용한다.

## 검증과 남은 확인

UE 5.8 타이머·진행바 API 및 저장된 위젯 계층을 확인했고 변경한 네 파일의 git diff --check가 통과했다. 요청에 따라 빌드, PIE, 자동화 테스트는 미실행이다. 화면 일치와 실행 결과는 미확인이다. 수동 BP 설정은 필요 없다. 에디터 종료 후 LostArkEditor Win64 Development 정식 빌드 및 PIE에서 짧게 누른 뒤 해제, 최대 시간 만료 뒤 해제, MP 부족, 재사용 중 입력, HUD 재부착, 쿨다운 0초 및 변경값, 1·2번과의 음영 일치를 확인한다. SkillBoxLeft의 자식 순서나 Border → Overlay 구조가 변경되면 슬롯 위치를 다시 확인해야 한다.

## 조회용 임시 파일 Saved/RapidFireHudRead.py
~~~python
import unreal as u
# 저장된 HUD 디자이너 트리에서 슬롯의 실제 부모와 자식만 읽는다.
bp=u.load_asset('/Game/Blueprints/UI/BP_HUD')
for panel in u.ObjectIterator(u.PanelWidget):
    if panel.get_name()=='SkillBoxLeft' and 'BP_HUD' in panel.get_path_name():
        for i in range(panel.get_children_count()):
            w=panel.get_child_at(i)
            u.log('SLOTINFO '+str(i)+' '+str(w))
            if isinstance(w,u.PanelWidget):
                for child in w.get_all_children():
                    u.log('SLOTINFO '+str(child))
                    if isinstance(child,u.PanelWidget):
                        u.log('SLOTINFO '+str([x.get_name() for x in child.get_all_children()]))

~~~
