[app]
title = Royal Rescue
package.name = royalrescue
# Change this to a name of your own before publishing. It can never change afterwards.
package.domain = org.example
source.dir = .
source.include_exts = py,png,dat
version = 2.2
# pygame-ce is built by the recipe in p4a-recipes
requirements = python3==3.14.2,hostpython3==3.14.2,pygame-ce
p4a.local_recipes = ./p4a-recipes
p4a.commit = 58d21141f17c889bf8585f5665921d72028f8831
source.exclude_dirs = p4a-recipes
orientation = portrait, landscape, portrait-reverse, landscape-reverse
# draw right up to the edges, around a notch or camera hole
android.display_cutout = shortEdges
fullscreen = 1
icon.filename = %(source.dir)s/icon.png
# show our own icon while the app opens
presplash.filename = %(source.dir)s/icon.png
android.presplash_color = #0C041C
android.api = 36
android.archs = arm64-v8a, armeabi-v7a
p4a.bootstrap = sdl2
# release builds would otherwise make a store bundle (.aab), which a phone cannot install
android.release_artifact = apk
android.accept_sdk_license = True

[buildozer]
# the build container runs as root; do not stop to ask about it
warn_on_root = 0
log_level = 2
