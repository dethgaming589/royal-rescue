"""python-for-android only ships old pygame 2.1, so this builds the newer pygame-ce."""
import re
from os.path import join

from pythonforandroid.logger import info, shprint
from pythonforandroid.recipe import CompiledComponentsPythonRecipe
from pythonforandroid.toolchain import current_directory


class PygameCERecipe(CompiledComponentsPythonRecipe):
    version = "2.5.9"
    url = "https://github.com/pygame-community/pygame-ce/archive/refs/tags/{version}.tar.gz"
    site_packages_name = "pygame"
    name = "pygame-ce"

    depends = ["sdl2", "sdl2_image", "sdl2_mixer", "sdl2_ttf", "setuptools", "jpeg", "png"]
    hostpython_prerequisites = ["setuptools", "wheel", "Cython==3.1.4"]
    call_hostpython_via_targetpython = False
    install_in_hostpython = False

    def prebuild_arch(self, arch):
        super().prebuild_arch(arch)
        with current_directory(self.get_build_dir(arch.arch)):
            # pip would build with meson; setup.py is what knows how to build for Android.
            # The file must stay: pygame-ce reads its version number from it.
            with open("pyproject.toml") as file:
                project = file.read()
            project, found = re.subn(
                r"(?ms)^\[build-system\]\n.*?(?=^\[)",
                '[build-system]\nrequires = ["setuptools"]\nbuild-backend = "setuptools.build_meta:__legacy__"\n\n',
                project)
            assert found == 1, "pyproject.toml has changed"
            with open("pyproject.toml", "w") as file:
                file.write(project)

            with open(join("buildconfig", "Setup.Android.SDL2.in")) as file:
                template = file.read()
            png = self.get_recipe("png", self.ctx)
            jpeg = self.get_recipe("jpeg", self.ctx)
            jpeg_dir = jpeg.get_build_dir(arch.arch)

            def includes(name):
                recipe = self.get_recipe(name, self.ctx)
                return "".join(f"-I{folder} " for folder in recipe.get_include_dirs(arch))

            jni = join(self.ctx.bootstrap.build_dir, "jni")
            setup = template.format(
                sdl_includes=(
                    " -I" + join(jni, "SDL", "include")
                    + " -L" + join(self.ctx.bootstrap.build_dir, "libs", str(arch))
                    + " -L" + join(png.get_build_dir(arch.arch), ".libs")
                    + " -L" + jpeg_dir + " -L" + arch.ndk_lib_dir_versioned),
                sdl_ttf_includes="-I" + join(jni, "SDL2_ttf"),
                sdl_image_includes=includes("sdl2_image"),
                sdl_mixer_includes=includes("sdl2_mixer"),
                jpeg_includes="-I" + jpeg_dir,
                png_includes="-I" + png.get_build_dir(arch.arch),
                freetype_includes="",
            )
            # two modules the Android list leaves out; the game needs the controller one
            setup += "\n_sdl2.controller src_c/_sdl2/controller.c $(SDL) $(DEBUG) -Isrc_c\n"
            setup += "system src_c/system.c $(SDL) $(DEBUG)\n"
            with open("Setup", "w") as file:
                file.write(setup)

    def get_recipe_env(self, arch):
        env = super().get_recipe_env(arch)
        env["USE_SDL2"] = "1"
        env["PYGAME_CROSS_COMPILE"] = "TRUE"
        env["PYGAME_ANDROID"] = "TRUE"
        return env

    def install_python_package(self, arch, name=None, env=None, is_dir=True):
        # build with the Cython installed above, not in a fresh isolated environment
        info("Installing pygame-ce into site-packages")
        with current_directory(self.get_build_dir(arch.arch)):
            shprint(self._host_recipe.pip, "install", ".", "--no-build-isolation", "--no-deps",
                    "--compile", "--target", self.ctx.get_python_install_dir(arch.arch),
                    _env=env or self.get_recipe_env(arch))


recipe = PygameCERecipe()
