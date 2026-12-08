"""Shared production asset paths and non-persistent PIE helpers."""

import re
import time

import unreal as u


BP = "/Game/Blueprints/"
HUD = BP + "UI/BP_HUD"
RESULT = BP + "UI/BP_GameOver"
CHARACTER = BP + "Player/BP_LostArkCharacter"
CONTROLLER = BP + "Player/BP_LostArkPlayerController"
WAVE = BP + "Level/BP_WaveManager"
CRYSTAL = BP + "Level/BP_Crystal"
NORMAL = BP + "Monster/BP_NormalMonster"
RARE = BP + "Monster/BP_RareMonster"
GAME_MODE = BP + "BP_LostArkGameMode"
CHAOS = BP + "Map/Chaos"
TOP_DOWN = "/Game/TopDown/Maps/TopDownMap"


class Unverified(RuntimeError):
    """시험 전제나 계측 경로가 성립하지 않은 경우."""


def prop(obj, name):
    return obj.get_editor_property(name)


def cls(path):
    asset = u.load_asset(path)
    require(asset is not None, f"자산 없음: {path}")
    generated = asset.generated_class()
    require(generated is not None, f"Generated Class 없음: {path}")
    return generated


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def near(left, right, tolerance=0.001):
    return abs(left - right) < tolerance


def widgets(owner):
    return {
        w.get_name(): w for w in u.ObjectIterator(u.Widget)
        if w.get_outer() and w.get_outer().get_outer() == owner
    }


def visible(widget_class):
    return [w for w in u.ObjectIterator(u.UserWidget)
            if w.get_class() == widget_class and w.is_in_viewport()]


def bar(hud, name):
    return prop(widgets(hud)[name], "percent")


def map_path(world):
    return re.sub(r"UEDPIE_\d+_", "", world.get_path_name()).split(".")[0]


def until(predicate, seconds, reason):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        value = predicate()
        if value:
            return value
        yield 0.03
    raise TimeoutError(reason)


class Session:
    """관리자가 소유한 에디터에서 한 시나리오의 PIE 및 입력을 관리한다."""

    def __init__(self):
        self.editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
        self.level = u.get_editor_subsystem(u.LevelEditorSubsystem)
        self.pressed = {}
        self.evidence = []

    def record(self, label, detail):
        line = f"{label} {detail}"
        self.evidence.append(line)
        u.log("LOSTARK_VERIFY " + line)

    def world(self):
        return self.editor.get_game_world()

    def player(self):
        world = self.world()
        if world:
            pc = u.GameplayStatics.get_player_controller(world, 0)
            pawn = u.GameplayStatics.get_player_pawn(world, 0)
            if pc and pawn:
                hud = prop(pawn, "lost_ark_hud")
                if hud and hud.is_in_viewport():
                    return world, pc, pawn, hud
        return None

    def begin(self, path, startup=0):
        require(not self.world(), "이전 PIE가 종료되지 않음")
        require(self.level.load_level(path), f"레벨 로드 실패: {path}")
        self.level.editor_request_begin_play()
        player = yield from until(self.player, 45, "Pawn/Controller/HUD 초기화 제한 시간 초과")
        if startup:
            yield from until(lambda: u.GameplayStatics.get_time_seconds(player[0]) >= startup,
                             25, "시작 연출 대기 제한 시간 초과")
        return player

    def cleanup(self):
        try:
            for key, pc in list(self.pressed.items()):
                if self.world():
                    self.key(pc, key, False)
        finally:
            if self.world():
                self.level.editor_request_end_play()
                yield from until(lambda: not self.world(), 20, "PIE 정리 제한 시간 초과")

    def key(self, pc, name, down=True):
        command = f"Input.+key {name} 1" if down else f"Input.-key {name}"
        u.SystemLibrary.execute_console_command(self.world(), command, pc)
        if down:
            self.pressed[name] = pc
        else:
            self.pressed.pop(name, None)

    def actors(self, actor_class):
        return u.GameplayStatics.get_all_actors_of_class(self.world(), actor_class)

    def damage(self, actor, amount, pc, pawn):
        return u.GameplayStatics.apply_damage(actor, amount, pc, pawn, u.DamageType)

    def break_crystal(self, pc, pawn):
        crystal, = self.actors(cls(CRYSTAL))
        hp = prop(crystal, "current_hp")
        require(hp > 0, f"Crystal CurrentHP={hp}")
        for _ in range(hp):
            self.damage(crystal, 1, pc, pawn)

    def aim(self, pc, point):
        screen = pc.project_world_location_to_screen(point)
        width, height = pc.get_viewport_size()
        if not screen or not (2 < screen.x < width - 2 and 2 < screen.y < height - 2):
            raise Unverified(f"화면 내 투영 불가: {point}; {width}x{height}")
        pc.set_mouse_location(int(screen.x), int(screen.y))

    def ground(self, pc, pawn, screen=True):
        origin = pawn.get_actor_location()
        for dx, dy in ((460, 0), (-460, 0), (0, 460), (0, -460)):
            point = origin + u.Vector(dx, dy, 0)
            hit = u.SystemLibrary.line_trace_single(
                self.world(), point + u.Vector(0, 0, 200), point - u.Vector(0, 0, 500),
                u.TraceTypeQuery.ECC_VISIBILITY, False, [pawn], u.DrawDebugTrace.NONE)
            if hit:
                target = hit.to_dict()["impact_point"]
                if screen:
                    try:
                        self.aim(pc, target)
                    except Unverified:
                        continue
                return target
        raise Unverified("화면 내 바닥 표적을 찾을 수 없음")

    def summon(self, actor_class, position, pc):
        previous = set(self.actors(actor_class))
        u.SystemLibrary.execute_console_command(self.world(), "Summon " + actor_class.get_path_name(), pc)
        spawned = [actor for actor in self.actors(actor_class) if actor not in previous]
        if len(spawned) != 1:
            raise Unverified(f"격리 표적 생성 실패: {actor_class.get_path_name()}")
        actor = spawned[0]
        actor.set_actor_location(position, False, True)
        return actor
