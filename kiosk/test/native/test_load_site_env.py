"""Host test for the SCons pre-script, without PlatformIO or a toolchain.

PlatformIO runs extra_scripts through `exec` with its own globals, which is why
`__file__` is not available inside one. This reproduces that environment exactly:
compile the script and exec it with a globals dict that supplies `Import` and
nothing else. A script that reaches for `__file__`, or for any name SCons does not
provide, fails here instead of during a flash.
"""

import sys
import unittest
from pathlib import Path

KIOSK = Path(__file__).resolve().parents[2]
SCRIPT = KIOSK / "scripts" / "load_site_env.py"

# The field list is the one the pre-script produces flags for, so importing it here
# keeps this test from pinning a number that has to be edited every time a setting
# is added.
sys.path.insert(0, str(KIOSK / "scripts"))
import site_env  # noqa: E402


class FakeEnv:
    """FakeEnv is the part of SCons's env these scripts use."""

    def __init__(self, project):
        self.project = str(project)
        self.appended = {}

    def subst(self, value):
        return value.replace("$PROJECT_DIR", self.project)

    def Append(self, **kwargs):
        for key, value in kwargs.items():
            self.appended.setdefault(key, []).extend(value)


def run(project_dir):
    """run executes the pre-script the way SCons does and returns the fake env."""
    fake = FakeEnv(project_dir)
    globals_ = {"__name__": "load_site_env"}

    def _import(name):
        globals_[name] = fake

    globals_["Import"] = _import

    source = SCRIPT.read_text(encoding="utf-8")
    exec(compile(source, str(SCRIPT), "exec"), globals_)
    return fake


class LoadSiteEnvTest(unittest.TestCase):
    def setUp(self):
        import tempfile

        self.tmp = tempfile.TemporaryDirectory()
        self.project = Path(self.tmp.name)
        (self.project / "scripts").symlink_to(KIOSK / "scripts", target_is_directory=True)
        (self.project / "platformio.ini").write_text(
            "[site]\n"
            "kiosk_id = kitchen\n"
            "broker_host = 192.168.1.10\n"
            "broker_port = 1883\n"
            "wifi_ssid =\n"
            "wifi_password =\n",
            encoding="utf-8",
        )

    def tearDown(self):
        self.tmp.cleanup()

    def test_it_runs_without_a_dunder_file(self):
        fake = run(self.project)
        self.assertIn("BUILD_FLAGS", fake.appended)

    def test_it_emits_the_receipt_and_the_site_values(self):
        flags = run(self.project).appended["BUILD_FLAGS"]
        self.assertEqual(flags[0], "-DKIOSK_SITE_CONFIGURED=1")
        self.assertIn('-DKIOSK_DEFAULT_ID=\\"kitchen\\"', flags)

    def test_a_dot_env_overrides_the_site_section(self):
        (self.project / ".env").write_text(
            "KIOSK_ID=hall\nWIFI_SSID=MyNet\nWIFI_PASSWORD=pa#ss;word$X\n",
            encoding="utf-8",
        )
        flags = run(self.project).appended["BUILD_FLAGS"]
        self.assertIn('-DKIOSK_DEFAULT_ID=\\"hall\\"', flags)
        self.assertIn('-DKIOSK_WIFI_SSID=\\"MyNet\\"', flags)
        self.assertIn('-DKIOSK_WIFI_PASSWORD=\\"pa#ss;word$X\\"', flags)

    def test_no_dot_env_still_produces_a_full_flag_set(self):
        flags = run(self.project).appended["BUILD_FLAGS"]
        # One receipt plus one per field in site_env.FIELDS.
        self.assertEqual(len(flags), 1 + len(site_env.FIELDS))


if __name__ == "__main__":
    unittest.main(verbosity=2)
