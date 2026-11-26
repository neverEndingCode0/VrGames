"""Keyboard controls for ChildlikeFun in the local PICO Emulator."""

import math
import os
import re
import select
import subprocess
import sys
import termios
import tty


APP = "com.childlikefun.workshop"
TRACKING = "/system_ext/bin/pvrtracking_inject"
TRACKING_PROPERTY = "persist.pxr.tracking_inject.enable"
KEYS = {b"e": "grab", b" ": "play", b"g": "alternate", b"x": "reverse", b"r": "reset"}
ARROWS = {b"[A": (0, 2), b"[B": (0, -2), b"[C": (2, 0), b"[D": (-2, 0)}


def read_key(fd):
    key = os.read(fd, 1)
    if key != b"\x1b":
        return key.lower()
    suffix = b""
    while len(suffix) < 2 and select.select([fd], [], [], 0.055)[0]:
        suffix += os.read(fd, 1)
    return suffix if suffix in ARROWS else b""


def head_pose(yaw, pitch):
    heading = math.radians(-yaw) / 2
    incline = math.radians(pitch) / 2
    return [
        math.cos(heading) * math.cos(incline),
        math.cos(heading) * math.sin(incline),
        math.sin(heading) * math.cos(incline),
        -math.sin(heading) * math.sin(incline),
        0, 0, 0.75,
    ]


def play(adb, serial):
    if not sys.stdin.isatty():
        raise RuntimeError("请在终端里运行模拟器键盘模式。")
    if not re.fullmatch(r"emulator-[0-9]+", serial):
        raise RuntimeError("请选择本机 PICO 模拟器，例如 emulator-5554。")

    def shell(*args):
        return subprocess.run(
            [adb, "-s", serial, "shell", *args], stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, check=True, timeout=22,
        ).stdout.strip()

    def command(key):
        shell(f"am broadcast -a android.intent.action.RUN -p {APP} --es cmd 'Childlike.SimKey {key}'")

    def inject(pose):
        result = shell(TRACKING, "inject-hmd", *(str(value) for value in pose))
        if "ret=0" not in result:
            raise RuntimeError(f"PICO 头显姿态注入失败\n{result}")

    if shell("getprop", "ro.kernel.qemu") != "1":
        raise RuntimeError("该设备不是 Android 模拟器。")
    status = shell(TRACKING, "status")
    if "tracking_injection_enabled=0" not in status:
        raise RuntimeError("模拟器已在使用姿态注入，结束该会话后可运行键盘模式。")
    values = shell(TRACKING, "get-hmd")
    original = []
    for field in ("rw", "rx", "ry", "rz", "x", "y", "z"):
        match = re.search(rf"\b{field} ([-+\d.eE]+)", values)
        if not match:
            raise RuntimeError("读取 PICO 模拟器头显姿态失败。")
        original.append(float(match.group(1)))

    fd = sys.stdin.fileno()
    tty_settings = termios.tcgetattr(fd)
    yaw, pitch = 0, -20
    try:
        shell("setprop", TRACKING_PROPERTY, "1")
        shell(TRACKING, "enable")
        inject(head_pose(yaw, pitch))
        launch = shell(f"am start -S -W -n {APP}/com.epicgames.unreal.GameActivity --es cmdline '-ChildlikeSimControls'")
        if "Status: ok" not in launch:
            raise RuntimeError(f"ChildlikeFun 启动失败\n{launch}")
        tty.setcbreak(fd)
        print(
            "已启动键盘试玩。请在这个终端按键，观看 PICO Emulator 画面。\n"
            "方向键瞄准玩具。出现「终端按 E 拿取」时，在终端按 E 拿起，再按 E 松手。\n"
            "模拟器窗口的 Q / E 控制视角高度。终端的空格模拟动作，X 反向拧魔方，R 复位。\n"
            "悠悠球空转时按空格收绳。G 可让悠悠球触地、从车顶慢推或用食指拨魔方。\n"
            "按 Esc 或 Ctrl+C 退出键盘模式。",
            flush=True,
        )
        while True:
            key = read_key(fd)
            if not key:
                break
            if key in ARROWS:
                horizontal, vertical = ARROWS[key]
                yaw = max(-80, min(80, yaw + horizontal))
                pitch = max(-65, min(35, pitch + vertical))
                inject(head_pose(yaw, pitch))
            elif key in KEYS:
                command(KEYS[key])
    finally:
        termios.tcsetattr(fd, termios.TCSADRAIN, tty_settings)
        for cleanup in (
            lambda: command("stop"),
            lambda: inject(original),
            lambda: shell(TRACKING, "disable"),
            lambda: shell("setprop", TRACKING_PROPERTY, "0"),
        ):
            try:
                cleanup()
            except (RuntimeError, subprocess.SubprocessError):
                print("恢复 PICO 模拟器输入时遇到设备连接问题。", file=sys.stderr)


if __name__ == "__main__":
    try:
        play(sys.argv[1], sys.argv[2])
    except KeyboardInterrupt:
        pass
    except (RuntimeError, subprocess.SubprocessError) as error:
        print(error, file=sys.stderr)
        sys.exit(1)
