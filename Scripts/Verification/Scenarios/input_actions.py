"""Existing keyboard/mouse gameplay contracts against the production Enhanced Input mapping."""

import unreal as u
from pie import CHAOS, CRYSTAL, Unverified, bar, cls, near, prop, require, until


def planar(left, right):
    delta = left - right
    return (delta.x ** 2 + delta.y ** 2) ** .5


def run(s, _):
    world, pc, pawn, hud = yield from s.begin(CHAOS, 3.2)
    # Keep the fresh Slide case before the action-lock tests.
    s.ground(pc, pawn)
    yield .2
    origin = pawn.get_actor_location()
    if prop(pawn, "slide_distance") <= 0:
        raise Unverified("설정상 Slide 이동 거리가 0")
    s.key(pc, "SpaceBar")
    yield from until(lambda: planar(pawn.get_actor_location(), origin) > 5, 2, "Slide 이동 미관측")
    yield max(.5, prop(pawn, "slide_duration") + .15)
    rest = pawn.get_actor_location()
    yield .25
    require(planar(pawn.get_actor_location(), rest) < 4, "SpaceBar 유지 중 Slide 재실행")
    s.key(pc, "SpaceBar", False)
    s.record("SLIDE", f"{planar(rest, origin):.1f}cm")

    target = s.ground(pc, pawn)
    yield .25
    origin = pawn.get_actor_location()
    s.key(pc, "RightMouseButton")
    yield 1.25
    s.key(pc, "RightMouseButton", False)
    actual = pawn.get_actor_location()
    require(planar(actual, origin) > 25 and planar(actual, target) < planar(origin, target),
            f"우클릭 이동={planar(actual, origin):.1f}; 목적지={target}")
    s.record("MOVE", f"{planar(actual, origin):.1f}cm/1.25초")
    pc.stop_movement()
    yield .25

    crystal, = s.actors(cls(CRYSTAL))
    hp = prop(crystal, "current_hp")
    if hp < 2:
        raise Unverified("1회 피해 전후 비교에 Crystal HP 2 이상 필요")
    original = crystal.get_actor_location()
    try:
        crystal.set_actor_location(s.ground(pc, pawn) + u.Vector(0, 0, 75), False, True)
        s.aim(pc, crystal.get_actor_location())
        yield .2
        s.key(pc, "LeftMouseButton")
        yield .2
        s.key(pc, "LeftMouseButton", False)
        require(crystal in s.actors(cls(CRYSTAL)) and prop(crystal, "current_hp") == hp - 1,
                f"좌클릭의 Crystal 피해 횟수 오류; 시작 HP={hp}")
        s.record("NORMAL_ATTACK", f"Crystal {hp}->{hp-1}")
    finally:
        if crystal in s.actors(cls(CRYSTAL)):
            crystal.set_actor_location(original, False, True)
    yield .65

    arm = pawn.get_component_by_class(u.SpringArmComponent)
    minimum, maximum, step = (prop(pawn, name) for name in
                              ("camera_arm_min_length", "camera_arm_max_length", "camera_arm_zoom_step"))
    if step <= 0 or maximum <= max(minimum, 0):
        raise Unverified(f"설정상 휠 이동을 관찰할 수 없음: {minimum}/{maximum}/{step}")
    minimum = max(0., minimum)
    start = (minimum + maximum) / 2
    arm.set_editor_property("target_arm_length", start)
    s.key(pc, "MouseWheelAxis")
    yield from until(lambda: prop(arm, "target_arm_length") != start, 2, "휠 입력 미반영")
    s.key(pc, "MouseWheelAxis", False)
    actual_length = prop(arm, "target_arm_length")
    require(minimum - .01 <= actual_length < start, f"줌 방향 또는 범위 오류: {actual_length}")
    s.record("ZOOM", f"{start}->{actual_length}cm")

    maximum = prop(pawn, "max_identity_gauge")
    s.ground(pc, pawn)
    pawn.set_identity_gauge(maximum)
    yield .2
    s.key(pc, "Z")
    yield from until(lambda: bar(hud, "ProgressBar_102") < .01, 2, "Z 입력 후 아덴 미소비")
    pawn.set_identity_gauge(maximum)
    yield .4
    require(bar(hud, "ProgressBar_102") > .99, "Z 키 유지 중 재실행")
    s.key(pc, "Z", False)
    yield 1.0

    s.ground(pc, pawn)
    yield .2
    origin = pawn.get_actor_location()
    s.key(pc, "T")
    yield from until(lambda: planar(pawn.get_actor_location(), origin) > 20, 3, "AutoMove 이동 미관측")
    s.key(pc, "T", False)
    moving = pawn.get_actor_location()
    yield from until(lambda: planar(pawn.get_actor_location(), moving) > 80, 3, "키를 놓자 AutoMove가 중단됨")
    capsule = pawn.get_component_by_class(u.CapsuleComponent)
    s.aim(pc, origin - u.Vector(0, 0, capsule.get_scaled_capsule_half_height()))
    previous_distance = planar(pawn.get_actor_location(), origin)
    yield from until(lambda: planar(pawn.get_actor_location(), origin) < previous_distance - 10,
                     3, "AutoMove가 이동한 커서를 따라 방향을 바꾸지 않음")
    s.key(pc, "T")
    yield .14
    s.key(pc, "T", False)
    rest = pawn.get_actor_location()
    s.ground(pc, pawn)
    yield .5
    require(planar(pawn.get_actor_location(), rest) < 5, "두 번째 T 입력 후에도 AutoMove가 계속됨")
    return "Slide·우클릭·좌클릭·휠·Identity·AutoMove"
