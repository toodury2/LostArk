"""A2 PIE lifecycle scenario adapted from HUD_A2_VERIFY."""

import unreal as u
from pie import HUD, TOP_DOWN, WAVE, bar, cls, near, prop, require, until, visible, Unverified


BARS = ("HPBar", "MPBar", "MonsterCount", "Skill_1_CoolDownBar",
        "GrenadeGaugeBar", "ProgressBar_102")
MONSTER = "/Script/LostArk.BaseMonster"


def values(hud):
    return tuple(bar(hud, name) for name in BARS)


def ratio(pawn, key):
    return prop(pawn, "current_" + key) / prop(pawn, "max_" + key)


def initial(s, world, pc, pawn, hud):
    require(visible(cls(HUD)) == [hud] and hud.get_owning_player() == pc
            and prop(pawn, "lost_ark_hud") == hud, "초기 HUD 소유권 또는 중복 오류")
    data = values(hud)
    require(all(near(a, b) for a, b in zip(data[:5], (1, 1, 0, 0, 0)))
            and near(ratio(pawn, "hp"), 1) and near(ratio(pawn, "mp"), 1)
            and near(data[-1], ratio(pawn, "identity_gauge")), f"초기 HUD: {data}")
    capture = pawn.get_component_by_class(u.SceneCaptureComponent2D)
    target = prop(capture, "texture_target") if capture else None
    require(target and target.get_path_name() == "/Game/Blueprints/UI/RT_Minimap.RT_Minimap",
            f"미니맵 캡처 참조: {target}")
    s.record("HUD_INIT", f"{world.get_path_name()} {data}")


def sync(pawn, hud, wm):
    count = prop(hud, "total_monster_count")
    expected = (ratio(pawn, "hp"), ratio(pawn, "mp"),
                prop(wm, "current_kill_count") / count, 0, 0, ratio(pawn, "identity_gauge"))
    actual = values(hud)
    require(all(near(a, b) for a, b in zip(actual, expected)), f"HUD 실제={actual}; 기대={expected}")


def repossess(s, pc, pawn, previous, wm):
    unpossess = getattr(pc, "un_possess", None)
    if unpossess:
        unpossess()
    else:
        pc.call_method("UnPossess")
    yield from until(lambda: not visible(cls(HUD)) and prop(pawn, "lost_ark_hud") is None,
                     3, "UnPossess 이후 HUD가 해제되지 않음")
    require(not previous.is_in_viewport(), "이전 HUD가 계속 표시됨")
    pc.possess(pawn)
    current = yield from until(lambda: s.player(), 3, "Possess 이후 HUD 생성되지 않음")
    hud = current[3]
    require(hud != previous and visible(cls(HUD)) == [hud] and hud.get_owning_player() == pc,
            "재빙의 HUD 교체 또는 소유권 오류")
    sync(pawn, hud, wm)
    return hud


def run(s, _):
    world, pc, pawn, hud = yield from s.begin(TOP_DOWN, 3)
    initial(s, world, pc, pawn, hud)
    wm, = s.actors(cls(WAVE))
    s.break_crystal(pc, pawn)
    monsters = s.actors(u.load_class(None, MONSTER))
    if len(monsters) < 5:
        raise Unverified(f"A2 분리·재빙의 시험에 첫 웨이브 표적 5기가 필요함; 실제={len(monsters)}")
    pawn.set_editor_property("regenerate_hp", 0.)
    for target in monsters:
        target.set_editor_property("attack_point", 0.)
        target.set_editor_property("attack_range", 0.)
    victim = monsters[0]
    victim.set_actor_location(pawn.get_actor_location() + u.Vector(120, 0, 0), False, True)
    victim.set_editor_property("attack_range", 180.)
    victim.set_editor_property("attack_point", 10.)
    hp = yield from until(lambda: (value if 0 < (value := ratio(pawn, "hp")) < 1 else None),
                          12, "격리 표적의 실제 공격에서 HP 감소 미관측")
    require(near(bar(hud, "HPBar"), hp), "HP 감소 표시 불일치")
    victim.set_editor_property("attack_point", 0.)
    victim.set_editor_property("attack_range", 0.)
    pawn.set_editor_property("regenerate_hp", 10.)
    yield from until(lambda: ratio(pawn, "hp") > hp, 3, "HP 회복 미관측")
    require(near(bar(hud, "HPBar"), ratio(pawn, "hp")), "HP 회복 표시 불일치")

    maximum = prop(pawn, "max_identity_gauge")
    pawn.set_identity_gauge(maximum * .17)
    require(near(values(hud)[-1], .17), "초기 아덴 표시 불일치")
    hud.remove_from_parent()
    frozen = values(hud)
    require(not visible(cls(HUD)) and prop(pawn, "lost_ark_hud") == hud, "HUD 분리 실패")
    pawn.set_identity_gauge(maximum * .42)
    before = prop(wm, "current_kill_count")
    require(s.damage(monsters[1], 100000, pc, pawn) > 0, "분리 중 몬스터 피해 미적용")
    yield 0.2
    require(prop(wm, "current_kill_count") == before + 1
            and ratio(pawn, "hp") > frozen[0] and near(ratio(pawn, "identity_gauge"), .42)
            and values(hud) == frozen, "HUD 분리 중 상태 진행 또는 표시 동결 오류")
    hud.add_to_viewport()
    yield 0.1
    require(visible(cls(HUD)) == [hud], "동일 HUD 재부착 실패")
    sync(pawn, hud, wm)

    for visibility in (u.SlateVisibility.HIDDEN, u.SlateVisibility.COLLAPSED):
        hud.set_visibility(visibility)
        pawn.set_identity_gauge(maximum * .61)
        require(near(values(hud)[-1], .61), "부착 상태의 가시성 전환에서 갱신 누락")
        hud.set_visibility(u.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
        hud.remove_from_parent()
        hud.remove_from_parent()
        pawn.set_identity_gauge(maximum * .55)
        require(not visible(cls(HUD)) and near(values(hud)[-1], .61), "반복 분리 후 표시 변경")
        hud.add_to_viewport()
        sync(pawn, hud, wm)

    require(s.damage(monsters[2], 100000, pc, pawn) > 0, "재부착 후 피해 미적용")
    sync(pawn, hud, wm)
    retired = [hud]
    hud = yield from repossess(s, pc, pawn, hud, wm)
    frozen = [values(widget) for widget in retired]
    require(s.damage(monsters[3], 100000, pc, pawn) > 0, "재빙의 후 피해 미적용")
    require([values(widget) for widget in retired] == frozen, "이전 HUD가 웨이브 알림을 받음")
    sync(pawn, hud, wm)
    for _ in range(2):
        retired.append(hud)
        hud = yield from repossess(s, pc, pawn, hud, wm)
        require(hud not in retired, "재빙의에서 이전 HUD 재사용")
    frozen = [values(widget) for widget in retired]
    require(s.damage(monsters[4], 100000, pc, pawn) > 0, "반복 재빙의 후 피해 미적용")
    require([values(widget) for widget in retired] == frozen, "반복 재빙의 후 이전 HUD 갱신")
    sync(pawn, hud, wm)
    return f"분리·부착과 구독 해제 확인; 퇴역 HUD={len(retired)}, 현재={values(hud)}"
