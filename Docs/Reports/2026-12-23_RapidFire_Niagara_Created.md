# RapidFire Niagara 제작 완료 및 재로드 확인

2026-12-23 · UE 5.8. 앞선 수동 제작 안내 이후 별도 경로로 실제 애셋 저장에 성공했다.

## 신규 애셋

Content/Effects/RadipFire_Effect.uasset (795,785바이트). 콘텐츠 브라우저에서 /Game/Effects/RadipFire_Effect를 연다. 이름은 요청 철자를 유지했다. 기존 NS_GroundSmash, BombCloud, 플레이어와 전투 코드, 플러그인 설정은 수정하지 않았다. 스킬 연결은 하지 않았다.

기본 Python 구조체 입력 대신 이번 명령릿에만 NiagaraToolsets를 로드했다. CreateNiagaraSystem과 AddEmitter, ToolsetRegistry.execute_tool의 JSON 입력으로 작성했다. Vector3f와 Vector2f에 식을 직접 지정했다. /Niagara/DefaultAssets/Templates/Emitters/SimpleSpriteBurst 및 /Niagara/DefaultAssets/DefaultSpriteMaterial을 재사용했다. 모두 CPU 스프라이트로 충돌, 라이트, 발사체 액터가 없다.

## 동작과 설정

- BulletTracer는 Engine.Owner.SystemXAxis를 정면으로 사용한다. Particles.UniqueID 기반 의사난수로 분산하며 방향 정규화 후 속도를 곱한다. 속도 정렬, 폭 2.8 cm, 길이 46~78 cm. User.ConeAngle 60도는 좌우 30도, 상하 약 1도다. User.FireRange 800 cm / User.BulletSpeed 4000 cm/s = 0.2초. 중심 이동 거리 기준이다.
- 각 이미터가 User.FireInterval 0.1초마다 발사한다. 최소 0.02초이며 User.TracerCountPerBurst 기본 5, 제한 0~64다. 평균 예광탄 10개가 남는 계산이다. User.EffectScale 1은 모든 스프라이트의 크기에 적용한다.
- MuzzleFlash는 매회 1개, 0.028~0.048초, 주황~노랑의 크기와 밝기를 변화시킨다. User.MuzzleFlashScale 1을 크기에 곱한다.
- MuzzleSmoke는 매회 1개, 0.26~0.42초. User.SmokeIntensity 0.5를 알파에 곱하고 초반에 나타났다 사라진다. 별도 연기 재질 없이 기본 스프라이트를 쓰므로 실제 연기 질감과 밝기 확인이 필요하다.
- GunfireSparks는 User.SparkIntensity 0.5에서 2개, 0.045~0.11초. 속도 정렬이다.
- 시스템과 네 이미터 모두 Infinite, Complete다. 향후 총구 +X 정렬 후 Activate(true)로 시작하고 Deactivate()로 새 발생을 중지하며 잔여 입자는 수명 종료까지 유지하도록 설정했다. 시간 제한은 없다.

## 검증

저장 명령릿의 기본 캐시 쓰기 오류가 있었으나 패키지 저장은 true였다. 별도 프로세스에서 프로젝트 내부 캐시 경로를 지정해 정상 종료했다. Saved/Logs/RapidFireReload.log 및 Saved/rf_reloaded.json에서 NiagaraSystem 재로드, 사용자 변수 9개와 값, 이미터 4개, 각각 HLSL 식 7개, 정렬, 재질과 시스템 수명 설정을 확인했다. GetSystemCompileState 결과 UpToDate, 오류와 경고 없음. 엔진이 애셋 저장 과정에서 처리한 Niagara 컴파일이다.

프로젝트 빌드, PIE, 패키징, 자동화 테스트는 사용자 요청에 따라 미실행이다. 화면 및 런타임 검증도 미실행이다. Niagara 프리뷰에서 상단 시점으로 밝기와 분산, 각도 0/60, 사거리 400/800, 탄속 2000/4000, 연기와 불꽃 강도 0/0.5를 비교하고 원래 값으로 복구한다. 실제 컴포넌트의 종료 후 잔여 입자 및 재시작은 이후 통합 시 확인한다.

## 임시 도구 전체 코드

Saved 아래의 제작 및 재조회 스크립트와 rf_ 접두사의 명령·응답 JSON은 작업 기록이다. 게임 실행에 필요하지 않다. 제작 스크립트는 세션 중 개별 요청을 받았으므로 단독 실행용 재생성 도구가 아니다.
### Saved/RapidFireAuthor.py
~~~python
import unreal as u,json,time
from pathlib import Path
out=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))
name='RadipFire_Effect'
path='/Game/Effects/'+name
assert not u.EditorAssetLibrary.does_asset_exist(path)
tool=u.get_default_object(u.NiagaraToolset_System)
sys=tool.call_method('CreateNiagaraSystem',(name,'/Game/Effects',None))
assert sys
ref={'refPath':sys.get_path_name()}
template=u.load_asset('/Niagara/DefaultAssets/Templates/Emitters/SimpleSpriteBurst')
top=tool.call_method('AddEmitter',(sys,template,'BulletTracer'))
(out/'rf_top.txt').write_text(top.export_text(),encoding='utf8')
# 현재 세션의 새 시스템에 한해 나이아가라 편집 요청을 처리한다.
def request(key,args):
    assert key in 'GetUserVariables AddUserVariables GetEmitterTopology SetStackInputData GetStackInputData GetEmitterData SetEmitterData GetRendererData SetRendererData AddSetParametersModule AddModule GetSystemCompileState GetStackIssues GetModuleInputValues GetSystemData SetSystemData SetModuleEnabled GetSystemSummary GetEmitterInputValues GetStackInputSchema GetModuleSchema'.split()
    data=json.dumps(args).replace('"@system"',json.dumps(ref))
    assert '/Game/' not in data.replace(ref['refPath'],'')
    result=u.ToolsetRegistry.execute_tool('NiagaraToolsets.NiagaraToolset_System',key,data)
    if result.error: return 'ERROR '+result.error
    raw=result.get_value_as_json_string()
    if not raw:return 'EMPTY'
    obj=json.loads(raw)
    return json.loads(obj) if isinstance(obj,str) and obj else obj
last=-1
end=time.time()+600
while time.time()<end:
    time.sleep(.2)
    f=out/'rf_cmd.json'
    if not f.exists():continue
    try: n,cmds=json.loads(f.read_text(encoding='utf-8-sig'))
    except Exception:continue
    if n<=last:continue
    last=n
    results=[]
    for key,args in cmds:
        try:
            if key=='add' and args in ['MuzzleFlash','GunfireSparks','MuzzleSmoke']:
                tool.call_method('AddEmitter',(sys,template,args))
                value='added'
            elif key=='save' and args==name:
                value=u.EditorAssetLibrary.save_loaded_asset(sys,False)
            elif key=='quit':
                end=0
                value='exit'
            else:value=request(key,args)
            results.append(value)
        except Exception as e:results.append('EXCEPTION '+str(e))
    (out/('rf_reply%d.json'%n)).write_text(json.dumps(results,ensure_ascii=False),encoding='utf8')

~~~

### Saved/RapidFireReload.py
~~~python
import unreal as u,json
from pathlib import Path
out=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))
sys=u.load_asset('/Game/Effects/RadipFire_Effect')
ref={'refPath':sys.get_path_name()}
# 저장된 시스템의 파라미터와 스택만 조회한다.
def read(key,**args):
    result=u.ToolsetRegistry.execute_tool('NiagaraToolsets.NiagaraToolset_System',key,json.dumps(args))
    if result.error:return result.error
    raw=result.get_value_as_json_string()
    if not raw:return 'pending'
    data=json.loads(raw)
    return json.loads(data) if isinstance(data,str) else data
data=[read('GetSystemSummary',system=ref)]
for e in ['BulletTracer','MuzzleFlash','MuzzleSmoke','GunfireSparks']:
    er=dict(system=ref,emitterName=e)
    data.append(read('GetEmitterInputValues',emitterRef=er))
    data.append(read('GetRendererData',rendererRef=dict(er,rendererIndex=0)))
data.append(read('GetScriptStackInputValues',scriptRef=dict(system=ref,scriptName='SystemUpdateScript')))
data.append(read('GetSystemCompileState',system=ref))
(out/'rf_reloaded.json').write_text(json.dumps(data,ensure_ascii=False),encoding='utf8')
u.log('RFRESULT reload '+str(sys)+' '+str(data[-1])[:180])

~~~
