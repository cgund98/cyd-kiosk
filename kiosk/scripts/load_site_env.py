"""SCons pre-script: turns the kiosk's settings into -D build flags.

Loaded from `platformio.ini` with

    extra_scripts = pre:scripts/load_site_env.py

It reads `.env` beside `platformio.ini` if there is one, falls back to the `[site]`
section of that file, and appends one `-D` per setting. Reading the `.env` here
rather than with `${sysenv.NAME}` keeps credentials out of the INI parser and works
without any shell setup, so `pio run` behaves the same from an IDE.

Two things about the SCons environment this runs in: `__file__` is not defined,
because PlatformIO executes the script through `exec` with its own globals, so the
paths come from `$PROJECT_DIR` instead; and `Import("env")` is how `env` arrives.
"""

import sys
from pathlib import Path

Import("env")  # noqa: F821 - provided by SCons


def script_dir(env):
    """script_dir is the directory this file is in, without using __file__."""
    project = env.subst("$PROJECT_DIR")
    if not project:
        raise RuntimeError("$PROJECT_DIR is empty; cannot locate kiosk/scripts")
    return Path(project) / "scripts"


sys.path.insert(0, str(script_dir(env)))
import site_env  # noqa: E402


def load_dotenv(path):
    if not path.is_file():
        return {}
    return site_env.parse(path.read_text(encoding="utf-8"))


def load_site(path):
    """load_site reads the [site] section, which is the committed fallback."""
    import configparser

    parser = configparser.ConfigParser()
    parser.read(path, encoding="utf-8")
    if not parser.has_section("site"):
        return {}
    return {key: value.strip() for key, value in parser.items("site")}


project = Path(env.subst("$PROJECT_DIR"))  # noqa: F821
ini = project / "platformio.ini"

env_values = load_dotenv(project / ".env")
site_values = load_site(ini)

flags, chosen = site_env.build_flags(env_values, site_values)
env.Append(BUILD_FLAGS=flags)  # noqa: F821

print(site_env.summarise(chosen))
if not chosen.get("WIFI_SSID"):
    print("site: no wifi_ssid set, the board will join its saved network if it has one")
