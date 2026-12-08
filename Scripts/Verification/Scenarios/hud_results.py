"""Result UI and restart contracts from the B2 and A2 PIE sequences."""

import unreal as u
from hud_lifecycle import initial, ratio
from pie import CHAOS, RESULT, TOP_DOWN, bar, cls, map_path, near, prop, require, until, visible, widgets


def result_widget(pc):
    result, = visible(cls(RESULT))
    require(result.get_owning_player() == pc and prop(pc, "bShowMouseCursor"),
            "결과 위젯 소유권 또는 커서 상태 불일치")
    return result


def restart(s, pc, pawn, hud, result):
    expected = ratio(pawn, "identity_gauge")
    widgets(result)["RESTART"].on_clicked.broadcast()
    world, new_pc, new_pawn, new_hud = yield from until(
        lambda: (entry if (entry := s.player()) and entry[2] != pawn else None),
        25, "RESTART 후 새 Pawn 미생성")
    require(map_path(world) == CHAOS and new_pc != pc and new_hud != hud
            and not visible(cls(RESULT)) and not result.is_in_viewport() and not hud.is_in_viewport(),
            "RESTART 후 맵, Pawn·Controller·HUD 교체 또는 위젯 정리 오류")
    initial(s, world, new_pc, new_pawn, new_hud)
    actual = bar(new_hud, "ProgressBar_102")
    require(near(expected, actual), f"아덴 유지 실패: {expected} -> {actual}")
    return f"RESTART -> {map_path(world)} 아덴 {expected:.4f}->{actual:.4f}"


def run(s, scenario):
    world, pc, pawn, hud = yield from s.begin(TOP_DOWN, 3)
    initial(s, world, pc, pawn, hud)
    if scenario == "hud-exit":
        widgets(hud)["Exit"].on_pressed.broadcast()
        yield from until(lambda: not s.world(), 20, "HUD Exit가 PIE를 종료하지 않음")
        return "HUD Exit 이후 PIE 종료"

    pawn.set_identity_gauge(prop(pawn, "max_identity_gauge") * .37)
    s.break_crystal(pc, pawn)
    monsters = s.actors(u.load_class(None, "/Script/LostArk.BaseMonster"))
    require(bool(monsters), "사망 시험용 몬스터가 생성되지 않음")
    target = monsters[0]
    target.set_actor_location(pawn.get_actor_location() + u.Vector(130, 0, 0), False, True)
    target.set_editor_property("attack_range", 180.)
    target.set_editor_property("attack_point", prop(pawn, "max_hp") * 2)
    yield from until(lambda: visible(cls(RESULT)), 20, "몬스터 공격 후 GameOver 미생성")
    result = result_widget(pc)
    anim = prop(pawn, "mesh").get_anim_instance()
    montage = prop(pawn, "fall_down_montage")
    pose = prop(pawn, "death_pose_time")

    def pose_held():
        return not anim.montage_is_playing(montage) and near(anim.montage_get_position(montage), pose)

    yield from until(pose_held, 15, f"사망 포즈 {pose}초 고정 미관측")
    yield 1
    require(pose_held() and prop(pawn, "current_hp") == 0 and bar(hud, "HPBar") == 0,
            "사망 이후 포즈 또는 HP 표시가 변경됨")
    s.record("DEATH_POSE", f"{pose}초; HP=0, GameOver=1")
    if scenario == "gameover-quit":
        widgets(result)["QUIT"].on_clicked.broadcast()
        yield from until(lambda: not s.world(), 20, "GameOver QUIT가 PIE를 종료하지 않음")
        return "사망 결과 화면 QUIT 이후 PIE 종료"
    return (yield from restart(s, pc, pawn, hud, result))
