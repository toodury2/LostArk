"""Chaos stability and A2 dungeon progression using effective level configuration."""

import unreal as u
from hud_lifecycle import initial
from hud_results import restart, result_widget
from pie import CHAOS, CRYSTAL, RESULT, WAVE, Unverified, bar, cls, near, prop, require, until, visible


BASE_MONSTER = "/Script/LostArk.BaseMonster"


def probe_attack(s, pc, pawn, target, monsters):
    origin = pawn.get_actor_location()
    for index, actor in enumerate(monsters):
        position = origin + (u.Vector(275, 0, 0) if actor == target else u.Vector(1600, index * 150, 0))
        actor.set_actor_location(position, False, True)
    attack = prop(target, "attack_point")
    if not 0 < attack < prop(pawn, "current_hp"):
        raise Unverified(f"격리 추적·공격 시험에 비치명적 공격력이 필요함: {attack}")
    start = target.get_actor_location()
    hp = prop(pawn, "current_hp")
    moved = False
    played = False
    anim = prop(target, "mesh").get_anim_instance()
    montage = prop(target, "attack_montage")

    def hit():
        nonlocal moved, played
        moved |= (target.get_actor_location() - start).length() > 10
        played |= bool(montage and anim.montage_is_playing(montage))
        return prop(pawn, "current_hp") < hp

    yield from until(hit, 12, f"{target.get_class().get_name()}의 실제 공격 미관측")
    delta = hp - prop(pawn, "current_hp")
    require(moved and played and near(delta, attack, .1),
            f"추적={moved} 공격 몽타주={played} 피해={delta}; 기대={attack}")
    require(s.damage(target, 1, pc, pawn) == 1, "몬스터 비치명적 피해 미적용")
    s.record("MONSTER_ATTACK", f"{target.get_class().get_name()} 추적·몽타주·피해={delta}")


def run(s, _):
    world, pc, pawn, hud = yield from s.begin(CHAOS, 3)
    initial(s, world, pc, pawn, hud)
    wm, = s.actors(cls(WAVE))
    normal = prop(wm, "normal_monster_class")
    named = prop(wm, "named_monster_class")
    waves, count, named_count = (prop(wm, key) for key in
                                 ("final_wave", "max_normal_monster_count", "named_normal_monster_count"))
    planned = waves * count + named_count
    require(waves > 0 and count >= 0 and named_count >= 0, f"웨이브 설정: {waves}/{count}/{named_count}")
    require(prop(hud, "total_monster_count") == planned, "HUD 예정 몬스터 수 불일치")
    monster = u.load_class(None, BASE_MONSTER)
    pawn.set_editor_property("regenerate_hp", 0.)
    kill_count = 0
    probed = set()

    for wave in range(1, waves + 1):
        last = wave == waves
        expected_named = named_count if last else 0
        previous = set(s.actors(monster))
        s.break_crystal(pc, pawn)
        fresh = [a for a in s.actors(monster) if a not in previous]
        if count + expected_named == 0:
            yield from until(lambda: visible(cls(RESULT)), 5, "0마리 웨이브 종료 화면 없음")
            result_widget(pc)
            require(not fresh and prop(wm, "current_kill_count") == kill_count,
                    "0마리 웨이브에서 처치 또는 생성 집계 발생")
            s.record("ZERO_WAVE", f"{wave}차 0마리 종료; 결과 위젯 1개, 처치={kill_count}")
            raise Unverified("0마리 종료는 확인했으나 설정상 이후 몬스터·완료 검증 불가")
        require((count == 0 or normal) and (expected_named == 0 or named),
                f"{wave}차 스폰 클래스 참조 누락")
        if normal == named and count and expected_named:
            raise Unverified("Normal과 Named에 같은 클래스가 지정되어 역할별 생성 수를 구분할 수 없음")
        expected = {kind: amount for kind, amount in ((normal, count), (named, expected_named)) if amount}
        actual = {kind: sum(a.get_class() == kind for a in fresh) for kind in expected}
        require(actual == expected and len(fresh) == sum(expected.values()),
                f"{wave}차 실제 클래스 수={actual}; 기대={expected}")

        for kind in expected:
            if kind not in probed:
                target = next(a for a in fresh if a.get_class() == kind)
                yield from probe_attack(s, pc, pawn, target, fresh)
                probed.add(kind)
        for target in fresh:
            damage = max(1., prop(target, "max_hp")) * 2
            yield from until(lambda: s.damage(target, damage, pc, pawn) > 0, 10,
                             "생성 연출 종료 후에도 치명적 피해 미적용")
            kill_count += 1
            require(prop(wm, "current_kill_count") == kill_count, "동일 몬스터 처치 집계 오류")
            if target in s.actors(monster):
                require(s.damage(target, 1, pc, pawn) == 0
                        and prop(wm, "current_kill_count") == kill_count, "사망 몬스터에 중복 피해 또는 처치")
        progress = bar(hud, "MonsterCount")
        require(near(progress, kill_count / planned), f"웨이브 HUD 진행: {progress} vs {kill_count}/{planned}")
        s.record("WAVE", f"{wave}/{waves}, Normal={count}, Named={expected_named}, 처치={kill_count}/{planned}")
        if not last:
            require(len(s.actors(cls(CRYSTAL))) == 1 and not visible(cls(RESULT)),
                    "후속 Crystal 또는 GameOver 상태 오류")

    require(kill_count == planned and near(bar(hud, "MonsterCount"), 1.), "최종 웨이브 완료 집계 불일치")
    result = result_widget(pc)
    observed = yield from restart(s, pc, pawn, hud, result)
    if not count or not named_count:
        s.record("DUNGEON_RESTART", observed)
        raise Unverified("던전 완료 및 RESTART 확인; Normal 또는 Named가 0마리 설정이라 해당 행동은 미계측")
    return observed
