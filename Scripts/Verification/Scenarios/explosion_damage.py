"""Renderer-dependent explosion damage fixtures from the targeted closure tests."""

import unreal as u
from pie import CHAOS, RARE, Unverified, bar, cls, near, prop, require, until
from skills import start_bomb


def cursor_hit(pc):
    hit = pc.get_hit_result_under_cursor_by_channel(u.TraceTypeQuery.ECC_VISIBILITY, False)
    if isinstance(hit, tuple):
        hit = hit[0]
    if not hit or not hit.to_dict()["blocking_hit"]:
        raise Unverified("커서 아래 폭발 표적이 없음")
    return hit.to_dict()["impact_point"]


def probe(s, pc, pawn, hud, bomb):
    prefix = "bomb" if bomb else "grenade"
    damage = prop(pawn, prefix + "_damage")
    radius = prop(pawn, prefix + "_radius")
    if damage <= 0 or radius <= 70:
        raise Unverified(f"{prefix} 시험 전제 불성립: 피해={damage}, 반경={radius}")
    s.ground(pc, pawn)
    yield .2
    center = cursor_hit(pc)
    targets = []
    # Targets wait beyond trace range until the grenade has accepted its ground point.
    offsets = (u.Vector(radius * .35, radius * .15, 32),
               u.Vector(-20, radius + 120, 32))
    try:
        for offset in offsets:
            actor = s.summon(cls(RARE), center + offset + u.Vector(1000, 0, 0), pc)
            targets.append(actor)
            if actor.get_controller():
                actor.get_controller().stop_movement()
            actor.set_editor_property("attack_range", 0.)
            prop(actor, "character_movement").disable_movement()
        for actor in targets:
            anim = prop(actor, "mesh").get_anim_instance()
            montage = prop(actor, "respawn_montage")
            if montage:
                yield from until(lambda: not anim.montage_is_active(montage), 10, "표적 생성 연출 미종료")
            actor.set_actor_tick_enabled(False)
            prop(actor, "character_movement").disable_movement()
        hp = [prop(actor, "current_hp") for actor in targets]
        if min(hp) <= damage * 2:
            raise Unverified(f"{prefix} 피해 두 번을 구분할 내구도가 필요함: HP={hp}; 피해={damage}")

        if bomb:
            for actor, offset in zip(targets, offsets):
                actor.set_actor_location(center + offset, False, True)
            start_bomb(s, pc, pawn, center)
        else:
            s.aim(pc, center)
            yield .15
            center = cursor_hit(pc)
            s.key(pc, "Two")
            yield from until(lambda: bar(hud, "GrenadeGaugeBar") > 0, 2, "수류탄 조준점 확정 미관측")
            s.key(pc, "Two", False)
            for actor, offset in zip(targets, offsets):
                actor.set_actor_location(center + offset, False, True)

        yield from until(lambda: prop(targets[0], "current_hp") < hp[0], 12,
                         f"{prefix} 내부 표적 피해 미관측")
        yield 0.45
        after = [prop(actor, "current_hp") for actor in targets]
        actual = [before - current for before, current in zip(hp, after)]
        require(near(actual[0], damage, .1) and near(actual[1], 0.),
                f"{prefix} 피해 {actual}; 기대={[damage, 0.]}")
        s.record("EXPLOSION_DAMAGE", f"{prefix} 반경={radius}, 내부/외부 피해={actual}")
    finally:
        for actor in targets:
            if actor in s.actors(cls(RARE)):
                actor.destroy_actor()


def run(s, _):
    _, pc, pawn, hud = yield from s.begin(CHAOS, 3.2)
    yield from probe(s, pc, pawn, hud, True)
    yield from until(lambda: bar(hud, "Skill_1_CoolDownBar") == 0,
                     prop(pawn, "bomb_cool_time") * 3 + 6, "BombGun 쿨다운 미완료")
    yield max(.3, prop(pawn, "bomb_lock_duration"))
    yield from probe(s, pc, pawn, hud, False)
    return "HP 스냅샷 기준 폭발별 내부 피해 한 번 및 외부 피해 0; 네이티브 콜백 자체는 미계측"
