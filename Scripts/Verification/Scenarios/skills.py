"""A2 BombGun/Grenade cooldown, detached HUD, and reattachment contracts."""

import unreal as u
from hud_lifecycle import initial, ratio
from pie import TOP_DOWN, Unverified, bar, near, prop, require, until


def start_bomb(s, pc, pawn, point):
    require(u.BombNiagaraAuthoringLibrary.test_bomb_at_location(pawn, point), "BombGun 시험 호출 거절")


def grenade_aim(s, pc, pawn):
    # The A2 rendering check projects this nearby point before injecting Two.
    point = pawn.get_actor_location() + u.Vector(175, 0, -75)
    s.aim(pc, point)


def run(s, scenario):
    world, pc, pawn, hud = yield from s.begin(TOP_DOWN, 3.2)
    initial(s, world, pc, pawn, hud)
    bomb = scenario == "bomb-hud"
    cooldown_bar = "Skill_1_CoolDownBar" if bomb else "GrenadeGaugeBar"
    cost = prop(pawn, "bomb_mp_cost" if bomb else "grenade_mp_cost")
    duration = prop(pawn, "bomb_cool_time" if bomb else "grenade_cooldown")
    regen = prop(pawn, "regenerate_mp")
    if not 0 < cost <= prop(pawn, "max_mp") or duration <= 0:
        raise Unverified(f"MP 지출·쿨다운 시나리오 전제 불성립: 비용={cost}, 시간={duration}")
    if bomb and regen <= 0:
        raise Unverified("BombGun MP 회복 시험에 양수 RegenerateMP 필요")

    pawn.set_editor_property("regenerate_mp", 0.)
    before = prop(pawn, "current_mp")
    if bomb:
        start_bomb(s, pc, pawn, s.ground(pc, pawn, screen=False))
        require(not u.BombNiagaraAuthoringLibrary.test_bomb_at_location(
            pawn, pawn.get_actor_location()), "BombGun 즉시 재사용 허용")
    else:
        grenade_aim(s, pc, pawn)
        yield .15
        s.key(pc, "Two")
    yield from until(lambda: bar(hud, cooldown_bar) > 0, 3, "쿨다운 시작 미관측")
    spent = prop(pawn, "current_mp")
    require(near(before - spent, cost, .2) and near(bar(hud, "MPBar"), ratio(pawn, "mp")),
            f"MP 비용 또는 HUD 오류: {before}->{spent}, 기대 비용={cost}")
    if bomb:
        pawn.set_editor_property("regenerate_mp", regen)

    freeze = bar(hud, cooldown_bar)
    mp_freeze = bar(hud, "MPBar")
    hud.remove_from_parent()
    yield min(.22, duration * .18)
    require(not hud.is_in_viewport() and near(bar(hud, cooldown_bar), freeze)
            and near(bar(hud, "MPBar"), mp_freeze), "분리 중 표시가 바뀜")
    if bomb:
        require(prop(pawn, "current_mp") > spent, "HUD 분리 중 MP 재생 없음")
    hud.add_to_viewport()
    yield .04
    active = bar(hud, cooldown_bar)
    require(0 < active < freeze and near(bar(hud, "MPBar"), ratio(pawn, "mp")), "재부착 동기화 실패")
    if bomb:
        hud.remove_from_parent()
        world_time = u.GameplayStatics.get_time_seconds(world)
        yield from until(lambda: u.GameplayStatics.get_time_seconds(world) >= world_time + duration + .15,
                         duration * 3 + 5, "분리 중 쿨다운 시간 경과 실패")
        require(near(bar(hud, cooldown_bar), active), "분리 HUD에 완료가 전달됨")
        hud.add_to_viewport()
        require(bar(hud, cooldown_bar) == 0, "쿨다운 종료 상태 동기화 실패")
    else:
        yield from until(lambda: bar(hud, cooldown_bar) == 0, duration * 3 + 5, "수류탄 쿨다운 미완료")
        yield .35
        require(bar(hud, cooldown_bar) == 0 and near(prop(pawn, "current_mp"), spent, .2),
                "Two 유지 중 수류탄 재실행")
        s.key(pc, "Two", False)
    return f"MP {before}->{spent}, 쿨다운={duration}s, 분리·재부착 전후 {freeze:.3f}->{active:.3f}->0"
