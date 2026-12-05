"""Reads the per-install settings for the kiosk firmware.

Two sources, in order: a `.env` file next to `platformio.ini`, then the `[site]`
section of that file as the fallback. The result is emitted as `-D` flags, so no
credential ever passes through the INI parser, which would mangle a password
containing `#`, `;`, `$` or `%`.

The parsing and formatting live in plain functions so `test/native/test_site_env.py`
can check them without SCons.
"""

import re

# name in .env, key in [site], fallback, how the value is emitted:
#
#   "string"  a C string literal, escaped
#   "number"  an integer
#   "flag"    one of CHOICES, emitted as DEFINE(flag)=1 for the named alternative
#             and 0 for anything else
FIELDS = [
    ("KIOSK_ID", "kiosk_id", "kitchen", "string"),
    ("BROKER_HOST", "broker_host", "192.168.1.10", "string"),
    ("BROKER_PORT", "broker_port", "1883", "number"),
    ("WIFI_SSID", "wifi_ssid", "", "string"),
    ("WIFI_PASSWORD", "wifi_password", "", "string"),
    ("TEMPERATURE_UNITS", "temperature_units", "imperial", "flag"),
]

# DEFINE is the -D name each field feeds.
DEFINES = {
    "KIOSK_ID": "KIOSK_DEFAULT_ID",
    "BROKER_HOST": "KIOSK_DEFAULT_BROKER_HOST",
    "BROKER_PORT": "KIOSK_DEFAULT_BROKER_PORT",
    "WIFI_SSID": "KIOSK_WIFI_SSID",
    "WIFI_PASSWORD": "KIOSK_WIFI_PASSWORD",
    "TEMPERATURE_UNITS": "KIOSK_TEMPERATURE_UNITS_METRIC",
}

# CHOICES lists the values a "flag" field accepts, in lower case. The default is the
# first when the field's own fallback is not one of them.
CHOICES = {
    "TEMPERATURE_UNITS": ("metric",),
}

# ALLOWED is what a "flag" field will accept, default included.
ALLOWED = {
    "TEMPERATURE_UNITS": ("imperial", "metric"),
}

_ASSIGNMENT = re.compile(r"^\s*(?:export\s+)?([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.*)$")


def parse(text):
    """parse turns .env text into a dict. Blank lines and # comments are skipped.

    A value keeps its content verbatim unless it is quoted, in which case the quotes
    are removed and nothing else is interpreted. An unquoted value drops a trailing
    ` #` comment, which is the one convenience worth having.
    """
    values = {}
    for raw in text.splitlines():
        line = raw.rstrip("\r")
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue

        match = _ASSIGNMENT.match(line)
        if not match:
            continue

        key, value = match.group(1), match.group(2).strip()

        if len(value) >= 2 and value[0] == value[-1] and value[0] in "\"'":
            values[key] = value[1:-1]
            continue

        # An unquoted value may carry a trailing comment.
        comment = value.find(" #")
        if comment >= 0:
            value = value[:comment]
        values[key] = value.strip()

    return values


def c_string(value):
    """c_string escapes value for use inside a C string literal.

    Backslash and quote are escaped, and a newline is refused rather than turned
    into an escape, because a credential with a newline in it is a mistake.
    """
    if "\n" in value or "\r" in value:
        raise ValueError("value contains a newline")
    return value.replace("\\", "\\\\").replace('"', '\\"')


def build_flags(env, site, port_override=None):
    """build_flags returns the -D flags for one build.

    env holds the .env values and wins over site, which is the [site] mapping from
    platformio.ini. A key absent from both falls back to FIELDS.
    """
    # KIOSK_SITE_CONFIGURED is the receipt that this script ran at all. Without it
    # the firmware knows it is on the compiled-in fallbacks, which is otherwise
    # indistinguishable from a correct build on the panel.
    flags = ["-DKIOSK_SITE_CONFIGURED=1"]
    chosen = {}

    for name, key, fallback, kind in FIELDS:
        value = env.get(name)
        if value is None or value == "":
            value = site.get(key, fallback)
        chosen[name] = value

        if kind == "number":
            number = str(value).strip()
            if not number.isdigit():
                raise ValueError(f"{name} must be a number, got {value!r}")
            flags.append(f"-D{DEFINES[name]}={int(number)}")
            continue

        if kind == "flag":
            word = str(value).strip().lower()
            if word not in ALLOWED[name]:
                raise ValueError(
                    f"{name} must be one of {', '.join(ALLOWED[name])}, got {value!r}"
                )
            flags.append(f"-D{DEFINES[name]}={1 if word in CHOICES[name] else 0}")
            continue

        flags.append(f'-D{DEFINES[name]}=\\"{c_string(str(value))}\\"')

    return flags, chosen


def summarise(chosen):
    """summarise is the line printed at build time. It never includes the password."""
    ssid = chosen.get("WIFI_SSID", "")
    return (
        f"site: kiosk={chosen.get('KIOSK_ID', '')} "
        f"broker={chosen.get('BROKER_HOST', '')}:{chosen.get('BROKER_PORT', '')} "
        f"wifi={ssid if ssid else '(none, using the saved network)'} "
        f"units={str(chosen.get('TEMPERATURE_UNITS', 'imperial')).lower()}"
    )
