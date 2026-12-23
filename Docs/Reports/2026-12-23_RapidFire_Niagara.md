# RapidFire 연사 효과 제작 절차 및 환경 조사

2026-12-23 · UE 5.8 · **애셋 미생성**. 아래는 수동 제작 사양이며 저장된 효과의 검증 결과가 아니다.

## 조사 결과

Content/Effects/NS_GroundSmash.uasset과 Content/Effects/BombCloud/NS_BombExplosionCloud.uasset이 존재한다. 독립 시스템이므로 목표는 /Game/Effects/RadipFire_Effect이며 요청한 철자를 유지한다. 기존 시스템과 전투 코드는 변경하지 않았다.

Source/LostArk/private/Combat/BombNiagaraAuthoringLibrary.cpp의 BuildBombCloudSystem은 구름 전용이다. 설치 엔진의 NiagaraExternalSystemEditorUtilities.h 및 NiagaraToolset_System.h를 확인했다. 실행 옵션으로만 NiagaraToolsets를 켜고 Python 명령릿에서 call_method로 스키마를 조회했다. NiagaraExt_StackInputValue와 NiagaraExt_VariableValue에 식과 숫자를 import_text한 뒤 각각 ()로 반환됐고 User.ConeAngle도 DefaultValue=()였다. 이 경로로 입력 연결과 기본값을 신뢰성 있게 작성하지 못했다. 로컬 DDC 쓰기 오류로 메모리 캐시를 사용했고 마지막 명령릿은 오류 종료했다. Saved/Logs/RapidFireApiInspect.log의 RAPID_STRUCT가 근거다. 빌드, PIE, 패키징, 자동화 테스트, 프리뷰 검증은 미실행이다. 아래 절차는 엔진 내장 기능만 사용한다.

## 1. 시스템과 공통 스택

1. 콘텐츠 브라우저에서 설정의 엔진 및 플러그인 콘텐츠 표시를 켠다. /Game/Effects에서 우클릭 → FX → Niagara System → 빈 시스템을 만들고 RadipFire_Effect로 저장한다. 시스템을 열고 System Overview에서 Empty 또는 Minimal 기반 표준 CPU 이미터 하나를 추가한다. 경량 이미터는 사용하지 않는다.
2. User Parameters의 +로 다음 항목을 만든다. UI가 User.를 자동으로 붙이면 뒤의 이름만 입력한다. 설명란에는 아래 한국어 의미를 넣는다.

|이름|형식|기본값|의미|
|---|---|---:|---|
|User.ConeAngle|Float|60|수평 전체 발사각(도)|
|User.FireRange|Float|800|탄도 중심 이동 거리(cm)|
|User.FireInterval|Float|0.1|일제 사격 간격(초)|
|User.BulletSpeed|Float|4000|탄속(cm/s)|
|User.TracerCountPerBurst|Int32|5|회당 예광탄 수|
|User.MuzzleFlashScale|Float|1|섬광 크기 배율|
|User.SmokeIntensity|Float|0.5|연기 농도|
|User.SparkIntensity|Float|0.5|불꽃 발생량|
|User.EffectScale|Float|1|전체 입자 크기 배율. 사거리와 속도는 유지|

3. System Update → System State에서 Loop Behavior = Infinite, Inactive Response = Complete로 지정한다. 시스템 루프는 1초로 두고 최대 지속 시간과 고정 종료 조건을 추가하지 않는다.
4. Emitter Properties에서 Sim Target = CPU Sim, Local Space = Off로 지정한다. Emitter Update → Emitter State는 Life Cycle Mode = Self, Loop Behavior = Infinite, Loop Delay = 0, Inactive Response = Complete로 둔다. Loop Duration은 한 발사 주기다. 입력 메뉴의 Dynamic Input → Max Float로 A에 User.FireInterval, B에 0.02를 지정한다. 주기 중 재계산 옵션이 있으면 매 루프 재계산한다.
5. Emitter Update에서 기존 Spawn Rate와 불필요한 스폰 모듈을 제거한다. Emitter State 다음에 Spawn Burst Instantaneous 하나를 추가하고 Spawn Time = 0, Spawn Group = 0으로 둔다. 매 루프 처음에 한 번 발생한다. Interpolated Spawning은 끈다.
6. Particle Spawn → Initialize Particle에서 Position은 시뮬레이션 원점 기본값, Mass = 1, 색은 Direct Set, 크기는 Non-Uniform으로 시작한다. Particle Update에는 Particle State(수명 종료 시 제거), Solve Forces and Velocity, 필요 시 Scale Color 순으로 배치한다. 중력, 드래그, 충돌, 라이트, 이벤트, 추가 힘은 넣지 않는다.
7. Sprite Renderer에서 Material = /Niagara/DefaultAssets/DefaultSpriteMaterial, Facing Mode = Face Camera로 둔다. 기존 엔진 파일의 존재를 확인했다. 연기에는 밝은 가산 표현을 피하기 위해 아래 반투명 재질을 사용한다. 이미터를 세 번 복제해 아래 네 이름과 값으로 구분한다. 모듈과 렌더러의 불필요한 중복을 제거한다.

## 2. 입력 연결 방법

아래 수식은 노드 연결 명세다. 입력에 식 전체를 문자열로 넣지 않는다. 속성 오른쪽 메뉴 → Link Inputs에서 User 값을 선택한다. 사칙연산은 Multiply, Divide, Max, Clamp, Random Range 등 형식에 맞는 Dynamic Input을 중첩한다. 복잡한 값은 해당 입력에서 New Scratch Dynamic Input을 만들고 Input Map → Map Get에서 User 변수를 읽어 계산한 뒤 Output의 Value로 연결한다. Float 두 개는 Make Vector2D로 묶는다. R(a,b)는 각 입자 생성 시 Random Range Float를 한 번 평가한다. S = Max(0, User.EffectScale)이며 별도 사용자 파라미터가 아니다. RGB와 알파는 Linear Color다. Scale Color는 RGB 배율 1, Alpha는 Float from Curve로 Particles.NormalizedAge에 연결한다.

### MuzzleFlash

- Spawn Count = 1. Lifetime = R(0.028, 0.048). Velocity = 0. 정렬은 Unaligned.
- Sprite Size는 Uniform으로 바꾸고 R(22,36) × S × Max(0,User.MuzzleFlashScale). 회전은 0~360도 무작위로 지정한다.
- Color는 Random Range Linear Color로 (1.4,0.32,0.025,0.65)~(3.2,1.8,0.42,0.95). 알파 곡선 (0,1), (0.3,0.8), (1,0).

### BulletTracer

- Spawn Count = Clamp(User.TracerCountPerBurst,0,64). Lifetime = Max(0,User.FireRange) / Max(1,User.BulletSpeed). 기본 0.2초. 난수 수명 및 추가 가속은 사용하지 않는다.
- Initialize Particle 다음에 Particle Spawn → New Scratch Pad Module을 추가하고 이름을 RapidFireDirection으로 지정한다. Map Get에서 User.ConeAngle, User.BulletSpeed를 읽는다. Random Range Float 두 개를 독립 생성해 YawSample과 PitchSample에 각각 -1~1을 출력한다. Custom HLSL 노드에 Float 입력 ConeAngle, BulletSpeed, YawSample, PitchSample과 Vector 출력 LocalVelocity를 추가하고 다음을 넣는다.

~~~hlsl
float yaw = YawSample * clamp(ConeAngle, 0.0, 180.0) * 0.00872664626;
float pitch = PitchSample * 0.01745329252;
LocalVelocity = max(1.0, BulletSpeed) * float3(cos(yaw)*cos(pitch), sin(yaw)*cos(pitch), sin(pitch));
~~~

- 출력 → Transform Vector(소스 Local, 대상 Simulation) → Normalize → Multiply Vector by Float에 Max(1,User.BulletSpeed)를 곱해 Map Set의 Particles.Velocity로 쓴다. Input Map을 Map Set으로 이어 Output Module에 연결하고 Apply한다. 스케일이 균일한 컴포넌트의 +X를 총구 정면, +Z를 위로 맞춘다. 발사 후 방향은 월드에 남는다. 기본 수평 ±30도, 수직 ±1도다.
- Sprite Renderer → Alignment = Velocity Aligned. Sprite Size = (R(2.2,3.6), R(48,78)) × S. 가로가 폭, 세로가 진행 방향이다. Color는 Random Range Linear Color (1.8,0.55,0.06,0.8)~(3,2.8,2.2,1). 알파 곡선 (0,0.85), (0.08,1), (0.9,1), (1,0).
- 기본 중심 이동 거리는 4000 × 0.2 = 800 cm다. 화면 끝점에는 스프라이트 반 길이와 프레임 간격의 영향이 있다. 초당 50개, 정상 상태에서 평균 약 10개가 살아 있는 계산이다.

### MuzzleSmoke

- Spawn Count = 1. Lifetime = R(0.24,0.42). Particle Spawn → Add Velocity에서 Local 좌표 Random Range Vector (10,-12,18)~(36,12,45) cm/s. 정렬 Unaligned, Uniform Size = R(12,20) × S.
- Color = (0.32,0.30,0.28,1). Scale Color의 Alpha = Clamp(User.SmokeIntensity,0,1) × 곡선 [(0,0),(0.12,0.26),(0.55,0.14),(1,0)]. Scale Sprite Size에서 균일 배율을 1→2.2로 키운다.
- 프로젝트에 호환되는 반투명 연기 재질이 없다면 /Game/Effects/M_RapidFire_SoftSmoke를 새로 만든다. Surface, Translucent, Unlit, Used with Niagara Sprites를 켠다. Particle Color RGB → Emissive Color. TextureCoordinate → Subtract (0.5,0.5) → Length → Multiply 2 → OneMinus → Saturate → Power 2 → Multiply Particle Color A → Opacity. 다른 재질은 수정하지 않는다.

### GunfireSparks

- Spawn Count = RoundToInt(4 × Clamp(User.SparkIntensity,0,1)). 기본 2개. Lifetime = R(0.045,0.11). Add Velocity에서 Local 좌표 Random Range Vector (90,-160,-30)~(380,160,110) cm/s.
- Velocity Aligned, Size = (1.2,R(4,10)) × S. Color = (1.8,0.52,0.035,0.7). 알파 곡선 (0,1), (0.45,0.65), (1,0).

## 3. 저장과 확인

1. 각 Scratch Pad에 Apply 후 시스템의 오류와 미연결 핀을 확인하고 저장한다. 프리뷰에서 위에서 내려다보며 +X 방향 부채꼴, 반복 주기, 섬광과 연기 농도를 확인한다. 기존 플레이어에는 연결하지 않는다.
2. 각 파라미터를 하나씩 바꾼다. 각도 0/60/90, 사거리 400/800, 속도 2000/4000, 간격 0.1/0.2, 발사 수 1/5, 나머지 배율 0/기본값을 비교하고 기본값으로 복구한다. 속도 2000에서 800 cm를 0.4초에 이동해야 한다.
3. 향후 Niagara Component에서 Auto Activate를 끄고 시작할 때 Activate(true), 종료할 때 Deactivate()를 호출한다. Complete는 새 발생을 멈추고 잔여 입자가 사라질 때까지 기다리는 설정이다. DeactivateImmediate 및 Kill은 사용하지 않는다. 짧은 간격에 다시 Activate(true)하면 기존 입자가 초기화될 수 있다. 실제 중지와 재활성화 동작은 미검증이다.

## 부록 · API 조사에 사용한 임시 파일 Saved/RapidFireApiInspect.py

~~~python
import unreal
# 현재 에디터에서 노출된 나이아가라 제작 함수만 조회한다.
for name in dir(unreal):
    if 'NiagaraToolset' in name or 'NiagaraExternalEdit' in name or 'ToolsetRegistry' in name:
        unreal.log('RAPID_API '+name+' '+str([x for x in dir(getattr(unreal,name)) if 'system' in x or 'input' in x or 'emitter' in x or 'call' in x]))
unreal.log('RAPID_API done')
# 구조체와 함수의 실제 접근 가능 여부를 읽기 전용으로 확인한다.
obj = unreal.get_default_object(unreal.NiagaraToolset_System)
for key in ('GetSystemSchema','GetEmitterSchema'):
    try:
        unreal.log('RAPID_API '+key+' '+str(obj.call_method(key, ()))[:130])
    except Exception as error:
        unreal.log('RAPID_API '+str(error))
for key in ('NiagaraExt_StackInputValue','NiagaraExt_StackItemReference','NiagaraExt_UserVariable','NiagaraExt_Variable','NiagaraTypeDefinition','NiagaraExt_StackInputData_HlslExpression'):
    unreal.log('RAPID_API '+key+' '+str(getattr(unreal,key,None)))
# 실 애셋 저장 전에 입력 구조체 직렬화 지원을 확인한다.
for cls, value in [(unreal.NiagaraExt_StackInputValue, '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression(HlslExpression="1.0")'),(unreal.NiagaraExt_VariableValue,'/Script/Niagara.NiagaraFloat(Value=60.0)'),(unreal.NiagaraExt_UserVariable,'(Name="User.ConeAngle",Type=(ClassStructOrEnum=ScriptStruct\'/Script/Niagara.NiagaraFloat\'),DefaultValue=/Script/Niagara.NiagaraFloat(Value=60.0))')]:
    try:
        v=cls()
        v.import_text(value)
        unreal.log('RAPID_STRUCT '+v.export_text())
    except Exception as error:
        unreal.log('RAPID_STRUCT '+str(error))

~~~
