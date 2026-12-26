"""Runs the game inside the Android app's web page, with Pyodide and pygame-ce.

pygame draws into a picture in memory, which the page copies to the screen.
Touches, keys and controller buttons come from the page, and sounds go to it.
The game's own file is used unchanged (see asyncify.py).
"""
import io
import os
import sys
import types
import wave
import weakref

import js
import pygame
from pyodide.ffi import create_proxy

import asyncify

GAME = "/game/game.py"
J = js.app
os.environ["ANDROID_ARGUMENT"] = "1"


def fake(name, **contents):
    """Stand in for part of pygame that needs a real window or sound card."""
    module = types.ModuleType("pygame." + name)
    module.__dict__.update(contents)
    sys.modules["pygame." + name] = module
    parent, _, child = name.rpartition(".")
    setattr(sys.modules["pygame." + parent] if parent else pygame, child, module)
    return module


# ---- the screen ----
surface = [None, None]  # the picture, and the memory it draws into
real_set_mode = pygame.display.set_mode


def screen_size():
    return tuple(int(n) for n in J.screenSize().to_py())


def set_mode(size=(0, 0), flags=0, *args, **kwargs):
    size = (int(size[0]), int(size[1]))
    real_set_mode(size)  # so that convert() knows the pixel format
    memory = bytearray(size[0] * size[1] * 4)
    surface[:] = pygame.image.frombuffer(memory, size, "RGBA"), memory
    surface[0].fill((0, 0, 0))
    J.screen(create_proxy(memory), *size)
    return surface[0]


class Window:
    size = property(lambda self: screen_size())

    @staticmethod
    def from_display_module():
        return Window()


# ---- touches, keys and controller ----
held = set()
pad_connected = [False]
PAD_NAME = ["Controller"]
KEYS = {"ArrowUp": pygame.K_UP, "ArrowDown": pygame.K_DOWN, "ArrowLeft": pygame.K_LEFT,
        "ArrowRight": pygame.K_RIGHT, "Enter": pygame.K_RETURN, "Escape": pygame.K_ESCAPE,
        "Backspace": pygame.K_BACKSPACE, "Tab": pygame.K_TAB, " ": pygame.K_SPACE}
TOUCHES = (pygame.FINGERDOWN, pygame.FINGERMOTION, pygame.FINGERUP)
real_get = pygame.event.get
FROM_PAGE = TOUCHES + (pygame.KEYDOWN, pygame.KEYUP, pygame.TEXTINPUT, pygame.TEXTEDITING, pygame.MOUSEMOTION,
                       pygame.MOUSEBUTTONDOWN, pygame.MOUSEBUTTONUP, pygame.MOUSEWHEEL, pygame.QUIT)


def get_events(*args, **kwargs):
    # SDL also listens to the hidden canvas it was given; the page reports input itself
    events = [event for event in real_get() if event.type not in FROM_PAGE]
    for item in J.takeInput().to_py():
        kind = item[0]
        if kind == "touch":
            _, phase, finger, x, y = item
            events.append(pygame.event.Event(TOUCHES[phase], finger_id=finger, x=x, y=y, touch_id=1))
        elif kind == "key":
            _, name, down, text = item
            key = KEYS.get(name) or (ord(name.lower()) if len(name) == 1 else None)
            if name == "Back":
                key = pygame.K_AC_BACK
            if key is None:
                continue
            (held.add if down else held.discard)(key)
            events.append(pygame.event.Event(pygame.KEYDOWN if down else pygame.KEYUP, key=key, mod=0,
                                             unicode=text, scancode=0))
            if down and text:
                events.append(pygame.event.Event(pygame.TEXTINPUT, text=text))
        else:  # controller: ("button", number, down, name) or ("axis", number, amount, name)
            _, number, value, name = item
            PAD_NAME[0] = name
            if not pad_connected[0]:
                pad_connected[0] = True
                events.append(pygame.event.Event(pygame.JOYDEVICEADDED, device_index=0))
            if kind == "button":
                events.append(pygame.event.Event(pygame.CONTROLLERBUTTONDOWN if value else pygame.CONTROLLERBUTTONUP,
                                                 instance_id=0, button=number))
            else:
                events.append(pygame.event.Event(pygame.CONTROLLERAXISMOTION, instance_id=0, axis=number,
                                                 value=int(value * 32767)))
    return events


class Pressed:
    def __getitem__(self, key):
        return key in held


class Joystick:
    def get_instance_id(self):
        return 0


class Controller:
    def __init__(self, index):
        self.name = PAD_NAME[0]

    def as_joystick(self):
        return Joystick()


# ---- sound ----
FORMAT = (22050, -16, 1)


class Sound:
    def __init__(self, file=None, buffer=None):
        if buffer is None:
            with wave.open(file if hasattr(file, "read") else open(file, "rb")) as sound:
                buffer = sound.readframes(sound.getnframes())
        self.raw = bytes(buffer)
        self.id = J.sound(self.raw, FORMAT[0])
        self.volume = 1.0

    def set_volume(self, volume):
        self.volume = volume

    def get_volume(self):
        return self.volume

    def get_raw(self):
        return self.raw

    def get_length(self):
        return len(self.raw) / 2 / FORMAT[0]

    def play(self, loops=0, *args, **kwargs):
        J.play(self.id, self.volume, loops != 0, -1)

    def stop(self):
        pass


channel_volume = {}


class Channel:
    def __init__(self, number):
        self.number = number

    def play(self, sound, loops=0, *args, **kwargs):
        J.play(sound.id, channel_volume.get(self.number, 1.0) * sound.volume, loops != 0, self.number)

    def stop(self):
        J.stop(self.number)

    def set_volume(self, volume, *args):
        channel_volume[self.number] = volume
        J.volume(self.number, volume)

    def get_busy(self):
        return False


def no_files(*args, **kwargs):
    raise pygame.error("your own music files are not supported in this app")


nothing = lambda *args, **kwargs: None
music = types.SimpleNamespace(load=no_files, play=nothing, stop=nothing, pause=nothing, unpause=nothing,
                              set_volume=nothing, set_endevent=nothing, get_busy=lambda: False)


real_load = pygame.image.load


def load_picture(file, namehint=""):
    """This build of pygame reads pictures from files, not from data in memory."""
    if not hasattr(file, "read"):
        return real_load(file)
    path = "/tmp/picture" + (os.path.splitext(namehint)[1] or ".png")
    with open(path, "wb") as out:
        out.write(file.read())
    return real_load(path)


# ---- speed: see-through pictures are very slow to draw here unless SDL packs their clear parts first ----
Plain = pygame.Surface
used = weakref.WeakKeyDictionary()


class Faster(Plain):
    def blit(self, source, dest, area=None, special_flags=0):
        flags = source.get_flags()
        if flags & pygame.SRCALPHA and not flags & pygame.RLEACCELOK and not special_flags \
                and not self.get_flags() & pygame.SRCALPHA:
            used[source] = seen = used.get(source, 0) + 1
            if seen == 3:  # a picture drawn again and again, not one made for this frame
                source.set_alpha(255, pygame.RLEACCEL)
            elif seen < 3 and area is None and source.get_width() * source.get_height() > 200000:
                area = source.get_bounding_rect()  # a full-screen layer that is mostly clear
                corner = dest.topleft if isinstance(dest, pygame.Rect) else dest
                dest = (corner[0] + area.x, corner[1] + area.y)
        return Plain.blit(self, source, dest, area, special_flags)


def install():
    pygame.Surface = Faster
    pygame.image.load = load_picture
    pygame.display.set_mode = set_mode
    pygame.display.set_icon = pygame.display.set_caption = nothing
    pygame.display.get_surface = lambda: surface[0]
    pygame.display.get_desktop_sizes = lambda: [screen_size()]
    pygame.display.flip = J.present
    pygame.event.get = get_events
    pygame.key.get_pressed = Pressed
    pygame.key.start_text_input = pygame.key.stop_text_input = nothing
    fake("_sdl2.video", Window=Window)
    fake("_sdl2.controller", init=nothing, quit=nothing, is_controller=lambda index: True, Controller=Controller)
    fake("mixer", init=nothing, quit=nothing, pre_init=nothing, get_init=lambda: FORMAT, set_reserved=nothing,
         set_num_channels=nothing, stop=nothing, Sound=Sound, Channel=Channel, music=music)


# ---- saved games: kept by the page, because the app's own files are rebuilt at each start ----
shipped, saved, checked = set(), {}, [0.0]


def restore():
    shipped.update(os.listdir("/game"))
    for name, text in J.stored().to_py().items():
        with open("/game/" + name, "w") as file:
            file.write(text)


def keep_saves():
    for entry in os.scandir("/game"):
        if entry.name in shipped or not entry.is_file() or entry.name.endswith(".new"):
            continue
        stamp = (entry.stat().st_mtime_ns, entry.stat().st_size)
        if saved.get(entry.name) != stamp:
            saved[entry.name] = stamp
            with open(entry.path) as file:
                J.store(entry.name, file.read())


async def tick(fps=0):
    await J.frame(fps)
    now = pygame.time.get_ticks()
    if now - checked[0] > 1000:
        checked[0] = now
        keep_saves()


async def run():
    install()
    restore()
    with open(GAME) as file:
        code = asyncify.convert(file.read(), GAME)
    scope = {"__name__": "__main__", "__file__": GAME, "__tick__": tick}
    sys.argv = [GAME]
    try:
        running = eval(code, scope)
        if running is not None:
            await running
    except SystemExit:
        pass
    finally:
        keep_saves()
    J.quit()
