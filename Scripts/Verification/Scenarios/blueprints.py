"""Read-only Blueprint compilation and established HUD/asset contracts."""

import math

import unreal as u
from hud_lifecycle import BARS
from pie import CHARACTER, CONTROLLER, CRYSTAL, GAME_MODE, HUD, NORMAL, RARE, RESULT, WAVE, cls, prop, require, widgets


def run(s, _):
    assets = {}
    errors = []
    for path in (HUD, RESULT, CHARACTER, CONTROLLER, WAVE, GAME_MODE, CRYSTAL, NORMAL, RARE):
        try:
            asset = u.load_asset(path)
            require(asset, "자산 로드 실패")
            u.BlueprintEditorLibrary.compile_blueprint(asset)
            status = prop(asset, "status")
            generated = asset.generated_class()
            require(bool(generated) and "BS_UP_TO_DATE" in str(status), f"컴파일 상태={status}")
            assets[path] = asset
            s.record("BP_COMPILE", f"{path} {status}")
        except Exception as exc:
            errors.append(f"{path}: {exc}")
    require(not errors, "; ".join(errors))

    for name in BARS:
        require(isinstance(widgets(assets[HUD])[name], u.ProgressBar), f"HUD ProgressBar 타입 오류: {name}")
    count = widgets(assets[HUD])["MonsterCount"]
    generated_count = widgets(assets[HUD].generated_class())["MonsterCount"]
    require(prop(count, "percent") == 0 and prop(generated_count, "percent") == 0
            and "BOTTOM_TO_TOP" in str(prop(count, "bar_fill_type"))
            and "MASK" in str(prop(count, "bar_fill_style")), "MonsterCount 저장 기본값 또는 채움 계약 불일치")
    for path, names in ((HUD, ("Exit",)), (RESULT, ("RESTART", "QUIT"))):
        for name in names:
            require(isinstance(widgets(assets[path])[name], u.Button), f"버튼 바인딩 오류: {path}/{name}")
    require(isinstance(widgets(assets[HUD])["BD_Minimap"], u.Border), "미니맵 Border 참조 누락")
    default = {path: u.get_default_object(asset.generated_class()) for path, asset in assets.items()}
    gm = default[GAME_MODE]
    for field, path in (("default_pawn_class", CHARACTER), ("player_controller_class", CONTROLLER)):
        require(prop(gm, field) == cls(path), f"GameMode.{field} 불일치")
    require(prop(default[CHARACTER], "lost_ark_hud_class") == cls(HUD), "Character HUD 클래스 불일치")
    pc = default[CONTROLLER]
    for field in ("imc_lost_ark", "ia_left_click", "ia_right_click", "ia_mouse_wheel", "ia_bomb",
                  "slide_input_action", "grenade_input_action", "identity_input_action", "auto_move_input_action"):
        require(bool(prop(pc, field)), f"Controller.{field} 입력 참조 누락")
    wm = default[WAVE]
    for field, path in (("normal_monster_class", NORMAL), ("named_monster_class", RARE),
                        ("crystal_factory", CRYSTAL), ("game_over_widget_class", RESULT)):
        require(prop(wm, field) == cls(path), f"WaveManager.{field} 참조 불일치")
    settings = ((CHARACTER, ("camera_arm_min_length", "camera_arm_max_length", "camera_arm_zoom_step",
                             "bomb_damage", "bomb_radius", "grenade_damage", "grenade_radius")),
                (WAVE, ("final_wave", "max_normal_monster_count", "named_normal_monster_count", "monster_spawn_radius")),
                (CRYSTAL, ("hp", "shake_duration")), (NORMAL, ("monster_rotation_yaw_offset",)),
                (RARE, ("monster_rotation_yaw_offset",)))
    for path, fields in settings:
        values = {field: prop(default[path], field) for field in fields}
        require(all(math.isfinite(value) for value in values.values()), f"비유한 Blueprint 설정: {path} {values}")
        s.record("BP_DEFAULTS", f"{path} {values}")
    for path in (NORMAL, RARE):
        require(prop(default[path], "attack_montage"), f"{path} 공격 몽타주 누락")
    pawn = default[CHARACTER]
    require(prop(pawn, "fall_down_montage"), "Character 사망 몽타주 누락")
    cloud = prop(pawn, "bomb_cloud_effect_class")
    cloud_enabled = prop(pawn, "bEnableBombExplosionCloud")
    if cloud_enabled:
        require(cloud, "BombGun 구름이 켜졌지만 구름 클래스 누락")
    if cloud:
        cloud_defaults = u.get_default_object(cloud)
        require(prop(cloud_defaults, "cloud_system") and prop(cloud_defaults, "cloud_material"),
                "공유 폭발 구름의 Niagara/Material 참조 누락")
    grenade_effect = prop(pawn, "grenade_effect")
    s.record("EXPLOSION_ASSETS", f"BombGun 구름 활성={cloud_enabled}; 구름={cloud}; Grenade={grenade_effect}")
    return "Blueprint 9개 메모리 컴파일, 필수 참조·위젯 및 설정 계측"
